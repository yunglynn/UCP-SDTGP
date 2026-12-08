// MetaDE CED adaptation: outer parameter DE, paired executor candidates and
// deterministic separated executor RNG substreams. Publication cleanup only; executable
// semantics are checked against the frozen source.

/* MetaDE-CED: disclosed online island adaptation, NOT unmodified MetaDE.
 * MetaDE: Chen/Feng/Cheng, DOI 10.1109/TEVC.2025.3541587.
 * Derived mutation/crossover equations from EMI-Group/metade (GPL-3.0).
 * See docs/MetaDE_LICENSE and docs/ALGORITHMS.md in the release root.
 * Eight islands; one active schedule + eight reference schedules per island.
 * A distributed eight-member SIX-DIMENSIONAL parameter DE competes online.
 * Each parameter comparison costs TWO exact schedule evaluations, with the
 * same reference snapshot and common random seed. No offline training.
 */
#include "../../common/ced/benchmark_config.h"
#ifndef SEARCH_EXACT_EVALUATION_BUDGET
#define SEARCH_EXACT_EVALUATION_BUDGET 400
#endif
static_assert(SEARCH_EXACT_EVALUATION_BUDGET > 0 &&
                  SEARCH_EXACT_EVALUATION_BUDGET <= 400,
              "Search ceiling is 400");
#include "../../common/ced/ced_problem.h"
#include "../../common/mpi/mpi_support.h"
#include <array>
#include <numeric>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
#include <memory>
#include <cstring>

namespace sc = standalone_ced;
namespace {
using Params = std::array<double, 6>;
// Immutable schedule view. Initial references share an MPI window; identical
// later archive entries share owned storage. Slots, values and RNG are unchanged.
struct Schedule {
  std::shared_ptr<const std::vector<double>> owner;
  const double *pointer = nullptr;
  size_t length = 0;
  Schedule() = default;
  Schedule(const double *p, size_t n) : pointer(p), length(n) {}
  // Implement Schedule for this module; retain its input/output contract, iteration
  // order and state updates.
  explicit Schedule(const std::vector<double> &x)
      : owner(std::make_shared<const std::vector<double>>(x)), pointer(owner->data()),
        length(owner->size()) {}
  const double *data() const {
    return pointer;
  }
  // Implement size for this module; retain its input/output contract, iteration order
  // and state updates.
  size_t size() const {
    return length;
  }
  double operator[](size_t i) const {
    return pointer[i];
  }
};
const Params lower{{0, 0, 0, 0, 1, 0}};
const Params upper{{1, 1, 4 - 1e-5, 4 - 1e-5, 5 - 1e-5, 3 - 1e-5}};
// Implement uniform for this module; retain its input/output contract, iteration order
// and state updates.
double uniform(std::mt19937_64 &rng) {
  return std::generate_canonical<double, 53>(rng);
}
// Implement clip for this module; retain its input/output contract, iteration order and
// state updates.
double clip(double x, double lo = 0, double hi = 1) {
  return std::min(hi, std::max(lo, x));
}

// Generate outer DE control parameters with the selected six-dimensional parameter
// representation.
Params outer_trial(const std::array<Params, 8> &population, int rank,
                   std::mt19937_64 &rng) {
  std::array<int, 8> order;
  std::iota(order.begin(), order.end(), 0);
  std::shuffle(order.begin(), order.end(), rng);
  // Literal source DE replacement rule; retains possible duplicate last index.
  for (int &i : order)
    if (i == rank)
      i = 7;
  int forced = std::uniform_int_distribution<int>(0, 5)(rng);
  Params result = population[rank];
  for (int d = 0; d < 6; ++d) {
    bool cross = uniform(rng) < .9;
    if (cross || d == forced)
      result[d] = clip(population[order[0]][d] +
                           .5 * (population[order[1]][d] - population[order[2]][d]),
                       lower[d], upper[d]);
  }
  return result;
}

// Domain-separated deterministic search keys (not JAX/Threefry bit parity).
// Does not draw from the initialization or outer evolver RNG.
// Derive a deterministic domain-separated executor seed without consuming another
// random draw.
uint64_t search_subkey(uint64_t key, uint64_t domain) {
  uint64_t z = key + 0x9e3779b97f4a7c15ULL * (domain + 1);
  z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
  z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
  return z ^ (z >> 31);
}
struct ExecutorStreams {
  std::mt19937_64 donors, pbest, cross_start, cross_length, cross_mask;
  // Implement ExecutorStreams for this module; retain its input/output contract,
  // iteration order and state updates.
  explicit ExecutorStreams(uint64_t key)
      : donors(search_subkey(key, 0)), pbest(search_subkey(key, 1)),
        cross_start(search_subkey(key, 2)), cross_length(search_subkey(key, 3)),
        cross_mask(search_subkey(key, 4)) {}
};

// Generate a paired executor candidate using the selected independent donor, p-best and
// crossover substreams.
void executor_trial(const Params &p, const Schedule &current,
                    const std::array<Schedule, 8> &archive,
                    const std::array<double, 8> &archive_fitness,
                    double current_fitness, uint64_t key, std::vector<double> &result) {
  ExecutorStreams streams(key);
  std::array<const Schedule *, 9> refs;
  refs[0] = &current;
  int best = 0;
  double best_y = current_fitness;
  for (int i = 0; i < 8; ++i) {
    refs[i + 1] = &archive[i];
    if (archive_fitness[i] < best_y) {
      best = i + 1;
      best_y = archive_fitness[i];
    }
  }
  std::array<int, 9> choice;
  std::iota(choice.begin(), choice.end(), 0);
  std::shuffle(choice.begin(), choice.end(), streams.donors);
  // Preserve upstream de_diff_sum: current index 0 is replaced by last index.
  for (int &i : choice)
    if (i == 0)
      i = 8;
  // pbest pool=floor(9*.05), clamped to one: pbest equals best; its separate subkey
  // needs no draw in this singleton pool.
  std::array<int, 4> bases{{choice[0], best, best, 0}};
  int primary = bases[static_cast<int>(std::floor(p[2]))];
  int secondary = bases[static_cast<int>(std::floor(p[3]))];
  int differences = static_cast<int>(std::floor(p[4]));
  int crossover = static_cast<int>(std::floor(p[5]));
  int dimension = static_cast<int>(current.size());
  int start = std::uniform_int_distribution<int>(0, dimension - 1)(streams.cross_start);
  int length = 0;
  if (crossover == 1) {
    // Original JAX exponential rule: min(geometric(CR),D)-1.
    // p=0 is handled by its limiting length D-1; p=1 gives zero.
    if (p[1] <= 0)
      length = dimension - 1;
    else if (p[1] < 1) {
      double failures =
          std::floor(std::log1p(-uniform(streams.cross_length)) / std::log1p(-p[1]));
      length = static_cast<int>(std::min<double>(dimension - 1, failures));
    }
  }
  for (int j = 0; j < dimension; ++j) {
    double difference = 0;
    for (int k = 0; k < differences; ++k)
      difference += (*refs[choice[1 + 2 * k]])[j] - (*refs[choice[2 + 2 * k]])[j];
    double mutation = (*refs[primary])[j] +
                      p[0] * ((*refs[secondary])[j] - (*refs[primary])[j]) +
                      p[0] * difference;
    double value = current[j];
    if (crossover == 0) {
      bool cross = uniform(streams.cross_mask) < p[1];
      if (cross || j == start)
        value = mutation;
    } else if (crossover == 1) {
      if ((j - start + dimension) % dimension < length)
        value = mutation;
    } else
      value = current[j] + p[1] * (mutation - current[j]);
    result[j] = clip(value);
  }
}

// Insert a reference schedule using the original bounded archive ordering and
// acceptance rules.
void insert_reference(const std::vector<double> &x, double y,
                      std::array<Schedule, 8> &archive, std::array<double, 8> &values) {
  int worst =
      static_cast<int>(std::max_element(values.begin(), values.end()) - values.begin());
  if (y < values[worst]) {
    int identical = -1;
    for (int i = 0; i < 8; ++i)
      if (y == values[i] && std::equal(x.begin(), x.end(), archive[i].data())) {
        identical = i;
        break;
      }
    archive[worst] = identical >= 0 ? archive[identical] : Schedule(x);
    values[worst] = y;
  }
}
} // namespace

// Run the selected solver with its original initialization, stopping rules, collective
// order, search timer and final exact verification.
int main(int argc, char **argv) {
  sc::MpiSession mpi(&argc, &argv);
  try {
    sc::require_eight_processes(mpi.size());
    unsigned seed = 20260616;
    if (argc == 3 && std::string(argv[1]) == "--seed")
      seed = static_cast<unsigned>(std::stoul(argv[2]));
    else if (argc != 1)
      throw std::invalid_argument("Usage: executable [--seed 20260616..20260625]");
    if (seed < 20260616 || seed > 20260625)
      throw std::invalid_argument("Only the ten paper-comparison seeds are allowed");
    if (std::getenv("CED_SEED"))
      throw std::invalid_argument("Use explicit --seed, not CED_SEED");
    static_assert(MAXGEN >= 1 && MAXGEN <= 50, "Generation ceiling is 50");
    static_assert(sc::kPopulationSize == 8, "Paper protocol requires population eight");
    const int rank = mpi.rank();
    sc::CedProblem problem(sc::kCloudCount, sc::kEdgeCount, sc::kDeviceCount, TNUM,
                           MOPT_NUM, sc::kDataPath, sc::kPowerPath);
    const int dimension = problem.dimension();
    // Initialize this method's original random stream. Rank multipliers differ between methods and are intentionally preserved.
    std::mt19937_64 rng(static_cast<uint64_t>(seed) +
                        static_cast<uint64_t>(rank) * 130363U);
    std::vector<double> incumbent_trial(dimension), challenger_trial(dimension),
        incoming(dimension);
    for (double &x : incoming)
      x = uniform(rng);
    sc::SharedDoubleBuffer initial_store(static_cast<size_t>(8) * dimension);
    std::memcpy(initial_store.data() + static_cast<size_t>(rank) * dimension,
                incoming.data(), sizeof(double) * dimension);
    initial_store.synchronize();
    std::array<Schedule, 8> archive;
    std::array<double, 8> values;
    // Selected CED adaptation: islands start with eight shared reference schedules,
    // sampled by the ranks. This is not the native nested MetaDE population.
    double local_initial = problem.evaluate(incoming);
    MPI_Allgather(&local_initial, 1, MPI_DOUBLE, values.data(), 1, MPI_DOUBLE,
                  MPI_COMM_WORLD);
    for (int r = 0; r < 8; ++r) {
      archive[r] = Schedule(initial_store.data() + static_cast<size_t>(r) * dimension,
                            dimension);
    }
    int best = static_cast<int>(std::min_element(values.begin(), values.end()) -
                                values.begin());
    Schedule current = archive[best];
    double current_y = values[best];
    Params parameters;
    for (int j = 0; j < 6; ++j)
      parameters[j] = lower[j] + uniform(rng) * (upper[j] - lower[j]);
    std::array<Params, 8> all_parameters;
    std::array<double, MAXGEN + 1> history;
    MPI_Allreduce(&current_y, &history[0], 1, MPI_DOUBLE, MPI_MIN, MPI_COMM_WORLD);
    int parameter_accepts = 0, local_migration_accepts = 0;
    MPI_Barrier(MPI_COMM_WORLD);
    // Start the original search-only timer after loading and initialization; online model and synchronization work remains inside it.
    double start_time = sc::wall_time();
    int search_calls = 0, completed = 0;
    const int generation_limit = std::min(MAXGEN, SEARCH_EXACT_EVALUATION_BUDGET / 16);
    // Execute the original generation loop; preserve proposal order and every method-specific evaluation reservation.
    for (int generation = 1; generation <= generation_limit; ++generation) {
      MPI_Allgather(parameters.data(), 6, MPI_DOUBLE, all_parameters.data(), 6,
                    MPI_DOUBLE, MPI_COMM_WORLD);
      Params challenger = outer_trial(all_parameters, rank, rng);
      uint64_t pair_key = rng();
      // No state changes between these calls: paired parameter fitness
      // sees the same nine reference slots and common random numbers.
      executor_trial(parameters, current, archive, values, current_y, pair_key,
                     incumbent_trial);
      executor_trial(challenger, current, archive, values, current_y, pair_key,
                     challenger_trial);
      double incumbent_y = problem.evaluate(incumbent_trial);
      ++search_calls;
      double challenger_y = problem.evaluate(challenger_trial);
      ++search_calls;
      if (challenger_y < incumbent_y) {
        parameters = challenger;
        ++parameter_accepts;
      }
      insert_reference(incumbent_trial, incumbent_y, archive, values);
      insert_reference(challenger_trial, challenger_y, archive, values);
      best = static_cast<int>(std::min_element(values.begin(), values.end()) -
                              values.begin());
      // ParamDE.tell uses <=; DE.tell for parameters above remains strict <.
      // Accept the paired winner on a tie even when elitist archive insertion
      // rejects it. Archive capacity and migration selection are unchanged.
      const bool challenger_wins = challenger_y < incumbent_y;
      const double winner_y = challenger_wins ? challenger_y : incumbent_y;
      if (winner_y <= current_y) {
        current = Schedule(challenger_wins ? challenger_trial : incumbent_trial);
        current_y = winner_y;
      }
      if (generation % 10 == 0) {
        int right = (rank + 1) % 8, left = (rank + 7) % 8;
        double incoming_y;
        // Exchange the original migrant payload with the same neighbors and tag; do not replace this with solution-vector communication.
        MPI_Sendrecv(current.data(), dimension, MPI_DOUBLE, right, 10, incoming.data(),
                     dimension, MPI_DOUBLE, left, 10, MPI_COMM_WORLD,
                     MPI_STATUS_IGNORE);
        // Exchange the original migrant payload with the same neighbors and tag; do not replace this with solution-vector communication.
        MPI_Sendrecv(&current_y, 1, MPI_DOUBLE, right, 11, &incoming_y, 1, MPI_DOUBLE,
                     left, 11, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
        // Exact objective belongs to the transmitted unmodified vector;
        // no extra re-evaluation is needed for an identical problem.
        insert_reference(incoming, incoming_y, archive, values);
        if (incoming_y < current_y) {
          best = static_cast<int>(std::min_element(values.begin(), values.end()) -
                                  values.begin());
          current = archive[best];
          current_y = incoming_y;
          ++local_migration_accepts;
        }
      }
      MPI_Allreduce(&current_y, &history[generation], 1, MPI_DOUBLE, MPI_MIN,
                    MPI_COMM_WORLD);
      completed = generation;
    }
    double elapsed = sc::wall_time() - start_time, search_time = 0;
    int total_search_calls = 0;
    MPI_Allreduce(&search_calls, &total_search_calls, 1, MPI_INT, MPI_SUM,
                  MPI_COMM_WORLD);
    if (total_search_calls > SEARCH_EXACT_EVALUATION_BUDGET ||
        total_search_calls != 16 * completed)
      throw std::runtime_error("Search budget accounting mismatch");
    MPI_Reduce(&elapsed, &search_time, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    std::copy(current.data(), current.data() + dimension, incoming.begin());
    auto metrics =
        problem.detailed_metrics(incoming); // one final exact verification per island
    if (std::abs(metrics.objective - current_y) >
        1e-10 * std::max(1., std::abs(current_y)))
      throw std::runtime_error("Final exact objective differs from stored objective");
    double global_best = 0;
    MPI_Allreduce(&metrics.objective, &global_best, 1, MPI_DOUBLE, MPI_MIN,
                  MPI_COMM_WORLD);
    int accepts = 0, migration_accepts = 0;
    MPI_Reduce(&parameter_accepts, &accepts, 1, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Reduce(&local_migration_accepts, &migration_accepts, 1, MPI_INT, MPI_SUM, 0,
               MPI_COMM_WORLD);
    std::cout << std::setprecision(17);
    if (rank == 0) {
      std::cout
          << "Algorithm = MetaDE-CED (online island adaptation)\n"
          << "Protocol = fixed-400-ceiling-50-islands-archive8; NOT original MetaDE\n"
          << "Task scale = " << TNUM << "\nSeed = " << seed << '\n'
          << "MPI processes = 8\nActive schedules = 8\nReference archive per island = "
             "8\n"
          << "Initialization exact evaluations = 8\nSearch exact evaluations = "
          << total_search_calls << "\nFinal exact evaluations = 8\n"
          << "Actual exact evaluations = " << total_search_calls + 16
          << "\nActual generations = " << completed << "\n"
          << "Migration rounds = " << completed / 10
          << "\nParameter accepts = " << accepts
          << "\nMigration accepts = " << migration_accepts << '\n'
          << "The best solution = " << global_best << "\nTime = " << search_time
          << " s\n";
      for (int g = 0; g <= completed; ++g)
        std::cout << "CONVERGENCE," << g << ',' << history[g] << '\n';
    }
    sc::print_global_metrics(metrics.objective, metrics);
    return 0;
  } catch (const std::exception &error) {
    std::cerr << "MetaDE-CED error rank " << mpi.rank() << ": " << error.what() << '\n';
    MPI_Abort(MPI_COMM_WORLD, 1);
    return 1;
  }
}
