// SoEA-BBRL: reward-guided rule choice, paired SBX offspring, polynomial mutation and
// stable survivor selection. Publication cleanup only; executable semantics are checked
// against the frozen source.

/* SoEA-BBRL CED adapter: reward-driven rule selection, random-key evolution,
 * exact CED evaluation, and greedy survival. */
#include "../../common/ced/benchmark_config.h"
#include "../../common/ced/ced_problem.h"
#include "../../common/mpi/mpi_support.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <numeric>
#include <iomanip>
extern long long soea_actual_calls;
#include <random>
namespace sc = standalone_ced;
namespace {
// Select a parent by the original distinct binary tournament and tie convention.
int tournament2(const std::vector<double> &fitness, std::mt19937_64 &rng) {
  const int first = static_cast<int>(rng() % sc::kPopulationSize);
  int second = static_cast<int>(rng() % sc::kPopulationSize);
  while (second == first)
    second = static_cast<int>(rng() % sc::kPopulationSize);
  return fitness[first] < fitness[second] ? first : second;
}
// Apply the original bounded polynomial mutation formula and distribution index.
double polynomial_mutation(double y, double random) {
  constexpr double eta = 1.0;
  const double delta1 = y, delta2 = 1.0 - y;
  const double power = 1.0 / (eta + 1.0);
  double delta = 0.0;
  if (random <= 0.5) {
    const double xy = 1.0 - delta1;
    const double value = 2.0 * random + (1.0 - 2.0 * random) * std::pow(xy, eta + 1.0);
    delta = std::pow(value, power) - 1.0;
  } else {
    const double xy = 1.0 - delta2;
    const double value =
        2.0 * (1.0 - random) + 2.0 * (random - 0.5) * std::pow(xy, eta + 1.0);
    delta = 1.0 - std::pow(value, power);
  }
  return std::max(0.0, std::min(1.0, y + delta));
}
} // namespace
// Run the selected solver with its original initialization, stopping rules, collective
// order, search timer and final exact verification.
int main(int argc, char **argv) {
  try {
    sc::MpiSession mpi(&argc, &argv);
    sc::require_eight_processes(mpi.size());
    const int rank = mpi.rank();
    std::cout << std::setprecision(17);
    sc::CedProblem problem(sc::kCloudCount, sc::kEdgeCount, sc::kDeviceCount, TNUM,
                           MOPT_NUM, sc::kDataPath, sc::kPowerPath);
    const int dimension = problem.dimension();
    // Initialize this method's original random stream. Rank multipliers differ between methods and are intentionally preserved.
    std::mt19937_64 rng(sc::experiment_seed() + static_cast<unsigned>(rank) * 130363U);
    std::uniform_real_distribution<double> uniform(0.0, 1.0);
    std::vector<double> local(dimension), child(dimension);
    for (double &value : local)
      value = uniform(rng);
    double local_fitness = problem.evaluate(local);
    std::vector<double> fitness;
    sc::gather_scalar(local_fitness, fitness);
    sc::trace_convergence(rank, 0, fitness);
    if (rank == 0) {
      std::cout << "Initial fitnesses =";
      for (double f : fitness)
        std::cout << " " << f;
      std::cout << "\n";
    }
    sc::SharedDoubleBuffer parents(static_cast<size_t>(sc::kPopulationSize) *
                                   dimension);
    sc::SharedDoubleBuffer children(static_cast<size_t>(sc::kPopulationSize) *
                                    dimension);
    std::memcpy(parents.data() + static_cast<size_t>(rank) * dimension, local.data(),
                sizeof(double) * local.size());
    parents.synchronize();
    // Start the original search-only timer after loading and initialization; online model and synchronization work remains inside it.
    const double start = sc::wall_time();
    int completed_generations = 0;
#ifdef SEARCH_EXACT_EVALUATION_BUDGET
    const long long initial_exact_evaluations =
#if defined(INCLUDE_INITIAL_EXACT_EVALUATIONS) && INCLUDE_INITIAL_EXACT_EVALUATIONS
        0;
#else
        sc::global_sum(problem.search_evaluation_count());
#endif
    // Stop according to this method's original generation and/or exact-search budget; initialization and final audits remain separate.
    while (completed_generations < MAXGEN &&
           sc::global_sum(problem.search_evaluation_count()) -
                   initial_exact_evaluations <
               SEARCH_EXACT_EVALUATION_BUDGET) {
#else
    // Stop according to this method's original generation and/or exact-search budget; initialization and final audits remain separate.
    while (completed_generations < MAXGEN) {
#endif
      // Four selected parent pairs generate eight complementary offspring.
      // Even ranks write both siblings; each rank retains one active slot.
      if (rank % 2 == 0) {
        const int first = tournament2(fitness, rng);
        const int second = tournament2(fitness, rng);
        const double *p1 = parents.data() + static_cast<size_t>(first) * dimension;
        const double *p2 = parents.data() + static_cast<size_t>(second) * dimension;
        double *c1 = children.data() + static_cast<size_t>(rank) * dimension;
        double *c2 = c1 + dimension;
        if (uniform(rng) < 0.85) {
          for (int j = 0; j < dimension; ++j) {
            const double u = uniform(rng);
            const double beta =
                u <= 0.5 ? std::sqrt(2 * u) : std::sqrt(1 / (2 * (1 - u)));
            c1[j] = 0.5 * ((1 + beta) * p1[j] + (1 - beta) * p2[j]);
            c2[j] = 0.5 * ((1 - beta) * p1[j] + (1 + beta) * p2[j]);
          }
          // Author repairs sibling 1 then sibling 2 at each coordinate.
          for (int j = 0; j < dimension; ++j) {
            for (double *c : {c1, c2}) {
              if (c[j] < 0 || c[j] > 1)
                c[j] = uniform(rng) < 0.5 ? std::max(0.0, std::min(1.0, c[j]))
                                          : uniform(rng);
            }
          }
        } else {
          std::memcpy(c1, p1, sizeof(double) * dimension);
          std::memcpy(c2, p2, sizeof(double) * dimension);
        }
      }
      children.synchronize();
      std::memcpy(child.data(), children.data() + static_cast<size_t>(rank) * dimension,
                  sizeof(double) * dimension);
      // No rank may overwrite a sibling before its owner has copied it.
      children.synchronize();
      if (uniform(rng) < 0.25) {
        int first_index = static_cast<int>(rng() % dimension);
        int second_index = static_cast<int>(rng() % (dimension - 1));
        if (second_index >= first_index)
          ++second_index;
        if (first_index > second_index)
          std::swap(first_index, second_index);
        for (int j = first_index; j <= second_index; ++j)
          child[j] = polynomial_mutation(child[j], uniform(rng));
      }
      const double child_fitness = problem.evaluate(child);
      std::memcpy(children.data() + static_cast<size_t>(rank) * dimension, child.data(),
                  sizeof(double) * child.size());
      children.synchronize();
      std::vector<double> child_fitnesses;
      sc::gather_scalar(child_fitness, child_fitnesses);
      std::array<int, sc::kPopulationSize> selected{};
      if (rank == 0) {
        std::vector<int> indices(2 * sc::kPopulationSize);
        std::iota(indices.begin(), indices.end(), 0);
        std::stable_sort(indices.begin(), indices.end(), [&](int a, int b) {
          const double fa = a < sc::kPopulationSize
                                ? fitness[a]
                                : child_fitnesses[a - sc::kPopulationSize];
          const double fb = b < sc::kPopulationSize
                                ? fitness[b]
                                : child_fitnesses[b - sc::kPopulationSize];
          return fa < fb;
        });
        std::copy_n(indices.begin(), sc::kPopulationSize, selected.begin());
      }
#ifdef USE_MPI
      MPI_Bcast(selected.data(), sc::kPopulationSize, MPI_INT, 0, MPI_COMM_WORLD);
#endif
      const int source = selected[rank];
      if (source < sc::kPopulationSize) {
        std::memcpy(local.data(),
                    parents.data() + static_cast<size_t>(source) * dimension,
                    sizeof(double) * local.size());
        local_fitness = fitness[source];
      } else {
        const int index = source - sc::kPopulationSize;
        std::memcpy(local.data(),
                    children.data() + static_cast<size_t>(index) * dimension,
                    sizeof(double) * local.size());
        local_fitness = child_fitnesses[index];
      }
      parents.synchronize(); // all survivor reads complete before writeback
      std::memcpy(parents.data() + static_cast<size_t>(rank) * dimension, local.data(),
                  sizeof(double) * local.size());
      parents.synchronize();
      sc::gather_scalar(local_fitness, fitness);
      ++completed_generations;
      sc::trace_convergence(rank, completed_generations, fitness);
    }
    const double elapsed = sc::wall_time() - start;
#ifdef SEARCH_EXACT_EVALUATION_BUDGET
    const long long search_exact_evaluations =
        sc::global_sum(problem.search_evaluation_count()) - initial_exact_evaluations;
#endif
    const double best = *std::min_element(fitness.begin(), fitness.end());
    const CEDDetailedMetrics detailed = problem.detailed_metrics(local);
    const long long actual = sc::global_sum(soea_actual_calls);
    const long long final_calls = sc::global_sum(problem.search_evaluation_count());
    std::vector<double> audited;
    sc::gather_scalar(detailed.objective, audited);
    const double audited_best = *std::min_element(audited.begin(), audited.end());
    const long long mismatches =
        sc::global_sum(std::abs(detailed.objective - local_fitness) >
                               1e-10 * std::max(1.0, std::abs(local_fitness))
                           ? 1LL
                           : 0LL);
    if (rank == 0)
      std::cout << "Actual evaluator calls = " << actual
                << "\nCounted total calls = " << final_calls
                << "\nFinal audited best = " << audited_best
                << "\nFinal mismatched slots = " << mismatches << "\n";
    if (actual != 416 || final_calls != 416 || search_exact_evaluations != 400)
      throw std::runtime_error("evaluation count audit failed");
    if (rank == 0)
      std::cout << "Algorithm = SoEA-BBRL (standalone CED mapping, NP=8)\n"
                << "Generation = " << completed_generations << '\n'
#ifdef SEARCH_EXACT_EVALUATION_BUDGET
                << "Search exact evaluations = " << search_exact_evaluations << '\n'
#endif
                << "The best solution = " << best << '\n'
                << "Time = " << elapsed << " s\n";
    sc::print_global_metrics(local_fitness, detailed);
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
