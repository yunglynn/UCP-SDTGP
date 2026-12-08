// FCA-G: four CED blocks, continuous SaNSDE iterations, common best context and full
// best-vector maintenance. Publication cleanup only; executable semantics are checked
// against the frozen source.

/* Selected FCA-G: fixed four CED blocks, continuous SaNSDE, common context,
 * full best-vector maintenance, original contribution policy and modulo repair. */
#include "../../common/ced/benchmark_config.h"
#include "../../common/ced/ced_problem.h"
#include "../../common/mpi/mpi_support.h"
#include "fca_vector_pipeline.h"
#include "fca_context.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iostream>
#include <random>
#include <iomanip>
#include <cstdint>
namespace sc = standalone_ced;
namespace {
// Implement distinct for this module; retain its input/output contract, iteration order
// and state updates.
int distinct(std::mt19937_64 &rng, int a, int b = -1, int c = -1, int d = -1) {
  int value;
  do
    value = static_cast<int>(rng() % sc::kPopulationSize);
  while (value == a || value == b || value == c || value == d);
  return value;
}
// Implement signed_nonzero for this module; retain its input/output contract, iteration
// order and state updates.
double signed_nonzero(double value) {
  return std::fabs(value) < 1e-12 ? std::copysign(1e-12, value) : value;
}
// Author sansde.m: apply upper/lower modulo repairs on unit bounds.
// Implement reflect for this module; retain its input/output contract, iteration order
// and state updates.
double reflect(double value) {
  if (!std::isfinite(value))
    return 0.5;
  if (value > 1.0)
    value = 1.0 - std::fmod(value - 1.0, 1.0);
  if (value < 0.0)
    value = std::fmod(-value, 1.0);
  return value;
}
} // namespace
// Run the selected solver with its original initialization, stopping rules, collective
// order, search timer and final exact verification.
int main(int argc, char **argv) {
  try {
    sc::MpiSession mpi(&argc, &argv);
    sc::require_eight_processes(mpi.size());
    const int rank = mpi.rank();
    sc::CedProblem problem(sc::kCloudCount, sc::kEdgeCount, sc::kDeviceCount, TNUM,
                           MOPT_NUM, sc::kDataPath, sc::kPowerPath);
    const int dimension = problem.dimension();
    // Initialize this method's original random stream. Rank multipliers differ between methods and are intentionally preserved.
    std::mt19937_64 rng(sc::experiment_seed() + static_cast<unsigned>(rank) * 130363U);
    std::uniform_real_distribution<double> uniform(0.0, 1.0);
    std::normal_distribution<double> normal01(0.0, 1.0);
    std::vector<double> parent(dimension), child(dimension);
    for (double &value : parent)
      value = uniform(rng);
    std::uint64_t initial_hash = 1469598103934665603ULL;
    for (double value : parent) {
      std::uint64_t bits;
      std::memcpy(&bits, &value, sizeof(bits));
      initial_hash = (initial_hash ^ bits) * 1099511628211ULL;
    }
    std::cout << std::setprecision(17);
    std::cout << "INITIAL_HASH," << rank << ',' << initial_hash << '\n';
    double local_fitness = problem.evaluate(parent);
    std::vector<double> fitness;
    sc::gather_scalar(local_fitness, fitness);
    sc::trace_convergence(rank, 0, fitness);
    // Expose the eight original population slots; synchronize snapshots before donor reads and after disjoint writes.
    sc::SharedDoubleBuffer population(static_cast<size_t>(sc::kPopulationSize) *
                                      dimension);
    std::memcpy(population.data() + static_cast<size_t>(rank) * dimension,
                parent.data(), sizeof(double) * parent.size());
    population.synchronize();
    std::array<std::pair<int, int>, 4> groups{
        {{0, TNUM},
         {TNUM, 2 * TNUM},
         {2 * TNUM, 2 * TNUM + TNUM * MOPT_NUM},
         {2 * TNUM + TNUM * MOPT_NUM, dimension}}};
    std::array<double, 4> contribution{{0.0, 0.0, 0.0, 0.0}};
    // Call-local SaNSDE state; a native call requests 100 inner rounds.
    // MAXGEN and the global 400-call ledger still cap all search rounds.
    double crossover_mean = 0.5;
    double crossover = 0.0;
    double strategy_probability = 0.5, f_probability = 0.5;
    std::array<double, 10> records{};
    int inner = 0, visits = 0, cr_updates = 0, probability_updates = 0;
    double previous_best = 0.0;
    int active_group = 0;
    int scan_next = 0;
    long long intermediate_calls = 0;
    // Start the original search-only timer after loading and initialization; online model and synchronization work remains inside it.
    const double start = sc::wall_time();
    int completed_generations = 0;
    long long context_calls = 0, offspring_calls = 0;
    int bestmem_updates = 0;
    const int initial_best = static_cast<int>(
        std::min_element(fitness.begin(), fitness.end()) - fitness.begin());
    std::vector<double> bestmem(dimension), context_parent;
    std::copy_n(population.data() + static_cast<size_t>(initial_best) * dimension,
                dimension, bestmem.begin());
    double bestval = fitness[initial_best];
    FcaVectorPipeline pipeline; // allocations/copies remain inside search time
    // Reserve a complete eight-rank batch before making any exact calls.
    // Initial and final verification calls do not consume this budget.
    constexpr long long intermediate_limit = 400;
    // Stop according to this method's original generation and/or exact-search budget; initialization and final audits remain separate.
    while (completed_generations < MAXGEN &&
           intermediate_calls + sc::kPopulationSize <= intermediate_limit) {
      if (inner == 0 &&
          intermediate_calls + 2 * sc::kPopulationSize > intermediate_limit)
        break;
      int group = active_group;
      if (inner == 0) {
        if (rank == 0) {
          if (scan_next < 4) {
            group = scan_next++;
          } else {
            // Original decc: after a scan, exploit the uniquely top delta;
            // when tied, outer cycles continue until the 5% full scan occurs.
            for (;;) {
              std::array<double, 4> sorted = contribution;
              std::sort(sorted.begin(), sorted.end(), std::greater<double>());
              if (sorted[0] > sorted[1]) {
                group = static_cast<int>(
                    std::max_element(contribution.begin(), contribution.end()) -
                    contribution.begin());
                break;
              }
              if (uniform(rng) < 0.05) {
                group = 0;
                scan_next = 1;
                break;
              }
            }
          }
          // 5% exploration is tested at a NEW outer cycle only, not during
          // continued exploitation of a uniquely best contribution.
        }
#ifdef USE_MPI
        MPI_Bcast(&group, 1, MPI_INT, 0, MPI_COMM_WORLD);
#endif
        active_group = group;
        previous_best = *std::min_element(fitness.begin(), fitness.end());
        strategy_probability = f_probability = 0.5;
        records.fill(0.0);
        ++visits;
        const int cb = groups[group].first, ce = groups[group].second;
        compose_context(bestmem, parent, cb, ce, context_parent);
        local_fitness = problem.evaluate(context_parent);
        context_calls += sc::kPopulationSize;
        intermediate_calls += sc::kPopulationSize;
        sc::gather_scalar(local_fitness, fitness);
        const int winner = static_cast<int>(
            std::min_element(fitness.begin(), fitness.end()) - fitness.begin());
        if (fitness[winner] < bestval) {
          update_bestmem(context_parent,
                         population.data() + static_cast<size_t>(winner) * dimension,
                         cb, ce, bestmem);
          bestval = fitness[winner];
          ++bestmem_updates;
        }
      }

      // Author updates CR BEFORE iteration 24/48 using strict gains.
      if (inner % 24 == 0) {
        double local[2] = {records[8], records[9]}, total[2];
#ifdef USE_MPI
        MPI_Allreduce(local, total, 2, MPI_DOUBLE, MPI_SUM, MPI_COMM_WORLD);
#else
        std::copy(local, local + 2, total);
#endif
        if (inner != 0 && total[1] > 0.0) {
          crossover_mean = total[0] / total[1];
          ++cr_updates;
        }
        records[8] = records[9] = 0.0;
      }
      const int begin = groups[group].first, end = groups[group].second;
      const int best = static_cast<int>(
          std::min_element(fitness.begin(), fitness.end()) - fitness.begin());
      const int r1 = distinct(rng, rank);
      const int r2 = distinct(rng, rank, r1);
      const int r3 = distinct(rng, rank, r1, r2);
      const int r4 = distinct(rng, rank, r1, r2, r3);
      const bool strategy1 = uniform(rng) <= strategy_probability;
      const bool normal_f = uniform(rng) <= f_probability;
      double scale = normal_f ? 0.5 + 0.3 * normal01(rng)
                              : normal01(rng) / signed_nonzero(normal01(rng));
      scale = std::fabs(scale);
      if (inner % 5 == 0) {
        do
          crossover = crossover_mean + 0.1 * normal01(rng);
        while (crossover <= 0.0 || crossover >= 1.0);
      }
      std::memcpy(child.data(), context_parent.data(),
                  sizeof(double) * context_parent.size());
      std::vector<unsigned char> crossover_mask(end - begin);
      bool any_crossed = false;
      for (auto &crossed : crossover_mask) {
        crossed = uniform(rng) < crossover;
        any_crossed = any_crossed || crossed;
      }
      if (!any_crossed)
        crossover_mask[static_cast<int>(rng() % (end - begin))] = 1;
      pipeline.snapshot(population.data(), dimension, begin, end, rank, best, r1, r2,
                        r3, r4, strategy1);
      // All ranks finish reading generation-t parents before publishing t+1.
      population.synchronize();
      pipeline.mutate(scale, strategy1);
      for (int coordinate = begin; coordinate < end; ++coordinate) {
        const int offset = coordinate - begin;
        const double value =
            crossover_mask[offset] ? pipeline.mutant[offset] : pipeline.old[offset];
        child[coordinate] = reflect(value);
      }
      const double child_fitness = problem.evaluate(child);
      intermediate_calls += sc::kPopulationSize;
      offspring_calls += sc::kPopulationSize;
      const bool accepted = child_fitness <= local_fitness;
      const int strategy_offset = strategy1 ? 0 : 2;
      const int f_offset = normal_f ? 4 : 6;
      records[strategy_offset + (accepted ? 0 : 1)] += 1.0;
      records[f_offset + (accepted ? 0 : 1)] += 1.0;
      if (child_fitness < local_fitness) {
        const double gain = local_fitness - child_fitness;
        records[8] += gain * crossover;
        records[9] += gain;
      }
      if (accepted) {
        context_parent.swap(child);
        commit_group(context_parent, begin, end, parent);
        local_fitness = child_fitness;
      }
      std::memcpy(population.data() + static_cast<size_t>(rank) * dimension,
                  parent.data(), sizeof(double) * parent.size());
      population.synchronize();
      sc::gather_scalar(local_fitness, fitness);
      const int winner = static_cast<int>(
          std::min_element(fitness.begin(), fitness.end()) - fitness.begin());
      if (fitness[winner] < bestval) {
        update_bestmem(context_parent,
                       population.data() + static_cast<size_t>(winner) * dimension,
                       begin, end, bestmem);
        bestval = fitness[winner];
        ++bestmem_updates;
      }
      // Author updates probabilities AFTER selection at indices 24/48.
      if (inner != 0 && inner % 24 == 0) {
        double total[8];
#ifdef USE_MPI
        MPI_Allreduce(records.data(), total, 8, MPI_DOUBLE, MPI_SUM, MPI_COMM_WORLD);
#else
        std::copy(records.begin(), records.begin() + 8, total);
#endif
        for (double &value : total)
          value += 1.0; // one global pseudocount
        const double p1 = total[0] / (total[0] + total[1]);
        const double p2 = total[2] / (total[2] + total[3]);
        strategy_probability = p1 / (p1 + p2);
        f_probability =
            (total[4] * (total[6] + total[7])) /
            (total[6] * (total[4] + total[5]) + total[4] * (total[6] + total[7]));
        std::fill(records.begin(), records.begin() + 8, 0.0);
        ++probability_updates;
        if (rank == 0)
          std::cout << "ADAPT," << inner << ',' << crossover_mean << ','
                    << strategy_probability << ',' << f_probability << '\n';
      }
      ++inner;
      if (inner == 100 || completed_generations + 1 == MAXGEN ||
          intermediate_calls + sc::kPopulationSize > intermediate_limit) {
        const double decrease =
            previous_best - *std::min_element(fitness.begin(), fitness.end());
        if (decrease != 0.0)
          contribution[group] = decrease;
        inner = 0;
      }
      ++completed_generations;
      sc::trace_convergence(rank, completed_generations, fitness);
    }
    const double elapsed = sc::wall_time() - start;
    if (rank == 0)
      std::cout << "Group visits = " << visits << '\n'
                << "CR updates = " << cr_updates << '\n'
                << "Probability updates = " << probability_updates << '\n';
    const double best = *std::min_element(fitness.begin(), fitness.end());
    if (std::fabs(bestval - best) > 1e-10 * std::max(1.0, std::fabs(best)))
      throw std::runtime_error("bestmem objective ledger mismatch");
    const CEDDetailedMetrics detailed = problem.detailed_metrics(context_parent);
#ifdef SEARCH_EXACT_EVALUATION_BUDGET
    const long long actual_calls = sc::global_sum(problem.search_evaluation_count());
    if (actual_calls != intermediate_calls + 16)
      throw std::runtime_error("unexpected exact evaluator count");
    if (actual_calls - 16 > 400)
      throw std::runtime_error("intermediate evaluator budget exceeded");
    if (std::fabs(detailed.objective - local_fitness) >
        1e-10 * std::max(1.0, std::fabs(local_fitness)))
      throw std::runtime_error("final objective verification failed");
    if (rank == 0)
      std::cout << "Actual exact evaluations = " << actual_calls << '\n';
#endif
    if (rank == 0)
      std::cout << "Context exact evaluations = " << context_calls << '\n'
                << "Offspring exact evaluations = " << offspring_calls << '\n'
                << "Bestmem updates = " << bestmem_updates << '\n';
    if (rank == 0)
      std::cout << "Algorithm = FCA-G (standalone CED mapping, NP=8)\n"
                << "Generation = " << completed_generations << '\n'
                << "Search exact evaluations = " << intermediate_calls << '\n'
                << "The best solution = " << best << '\n'
                << "Time = " << elapsed << " s\n";
    sc::print_global_metrics(local_fitness, detailed);
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
