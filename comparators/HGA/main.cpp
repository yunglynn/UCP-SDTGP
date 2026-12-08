// HGA: manufacturing queue variation/repair, compute-key variation, rank mating,
// survivor replacement and budgeted restart. Publication cleanup only; executable
// semantics are checked against the frozen source.

#ifndef SEARCH_EXACT_EVALUATION_BUDGET
#define SEARCH_EXACT_EVALUATION_BUDGET 400
#endif
/* HGA CED adapter: genetic reproduction, hybrid local improvement, bounded
 * random-key decoding, exact evaluation, and survivor update. */
#include "../../common/ced/benchmark_config.h"
#include "ced_problem.h"
#include "../../common/mpi/mpi_support.h"
#include "hga_ced_queue_view.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iostream>
#include <numeric>
#include <limits>
#include <iomanip>
#include <random>
namespace sc = standalone_ced;
namespace {
constexpr int kStagnationLimit = 20;
constexpr double kRankPressure = 1.8;

// Implement observe_entering_population for this module; retain its input/output
// contract, iteration order and state updates.
void observe_entering_population(const std::vector<double> &fitness,
                                 double &global_best, int &stagnant) {
  const double current_best = *std::min_element(fitness.begin(), fitness.end());
  stagnant = current_best < global_best ? 0 : stagnant + 1;
  global_best = std::min(global_best, current_best);
}
// Implement block_begin for this module; retain its input/output contract, iteration
// order and state updates.
std::array<int, 4> block_begin(const sc::CedProblem &p) {
  const int t = p.task_count(), o = p.operation_count();
  return {0, t, 2 * t, 2 * t + o};
}
// Implement block_end for this module; retain its input/output contract, iteration
// order and state updates.
std::array<int, 4> block_end(const sc::CedProblem &p) {
  const int t = p.task_count(), o = p.operation_count();
  return {t, 2 * t, 2 * t + o, 2 * t + 2 * o};
}
// Implement rank_select for this module; retain its input/output contract, iteration
// order and state updates.
int rank_select(const std::vector<double> &fitness, std::mt19937_64 &rng) {
  std::array<int, sc::kPopulationSize> order{};
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(), order.end(),
                   [&](int a, int b) { return fitness[a] < fitness[b]; });
  std::array<double, sc::kPopulationSize> weights{};
  for (int i = 0; i < sc::kPopulationSize; ++i)
    weights[i] = (2.0 - kRankPressure) +
                 2.0 * (kRankPressure - 1.0) * i / (sc::kPopulationSize - 1.0);
  std::discrete_distribution<int> distribution(weights.begin(), weights.end());
  return order[distribution(rng)];
}
// Implement edd_initialization for this module; retain its input/output contract,
// iteration order and state updates.
void edd_initialization(std::vector<double> &x, const sc::CedProblem &p,
                        std::mt19937_64 &rng) {
  std::uniform_real_distribution<double> uniform(0.0, 1.0);
  for (double &value : x)
    value = uniform(rng);
  const int task_priority = p.task_count();
  std::vector<int> tasks(p.task_count());
  std::iota(tasks.begin(), tasks.end(), 0);
  std::stable_sort(tasks.begin(), tasks.end(), [&](int a, int b) {
    return p.task_computation(a) + p.task_communication(a) <
           p.task_computation(b) + p.task_communication(b);
  });
  for (int position = 0; position < p.task_count(); ++position)
    x[task_priority + tasks[position]] = (position + uniform(rng)) / p.task_count();
  const int operation_priority = 2 * p.task_count() + p.operation_count();
  std::vector<int> operations(p.operation_count());
  std::iota(operations.begin(), operations.end(), 0);
  std::stable_sort(operations.begin(), operations.end(), [&](int a, int b) {
    return p.operation_time(a) < p.operation_time(b);
  });
  for (int position = 0; position < p.operation_count(); ++position)
    x[operation_priority + operations[position]] =
        (position + uniform(rng)) / p.operation_count();
}
// Implement mutate_compute for this module; retain its input/output contract, iteration
// order and state updates.
void mutate_compute(std::vector<double> &child, const sc::CedProblem &p,
                    std::mt19937_64 &rng) {
  const auto begin = block_begin(p), end = block_end(p);
  std::array<int, 4> blocks{0, 1, 2, 3};
  std::shuffle(blocks.begin(), blocks.end(), rng);
  const int block_count = 1 + static_cast<int>(rng() % 4);
  for (int q = 0; q < block_count; ++q) {
    if (blocks[q] >= 2)
      continue; // Manufacturing is handled by queue operators.
    const int lo = begin[blocks[q]], hi = end[blocks[q]];
    if (hi - lo < 2)
      continue;
    int a = lo + static_cast<int>(rng() % (hi - lo));
    int b = lo + static_cast<int>(rng() % (hi - lo - 1));
    if (b >= a)
      ++b;
    if (a > b)
      std::swap(a, b);
    if (a == b)
      b = std::min(hi - 1, a + 1);
    switch (rng() % 4) {
    case 0:
      std::shuffle(child.begin() + lo, child.begin() + hi, rng);
      break;
    case 1:
      std::swap(child[a], child[b]);
      break;
    case 2:
      std::reverse(child.begin() + a, child.begin() + b + 1);
      break;
    default:
      std::shuffle(child.begin() + a, child.begin() + b + 1, rng);
      break;
    }
  }
}
} // namespace
// Run the selected solver with its original initialization, stopping rules, collective
// order, search timer and final exact verification.
int main(int argc, char **argv) {
  try {
    sc::MpiSession mpi(&argc, &argv);
    sc::require_eight_processes(mpi.size());
    const int rank = mpi.rank();
    std::cout << std::unitbuf; // Report-only progress, identical in both controls.
    sc::CedProblem problem(sc::kCloudCount, sc::kEdgeCount, sc::kDeviceCount, TNUM,
                           MOPT_NUM, sc::kDataPath, sc::kPowerPath);
    const int dimension = problem.dimension();
    // Initialize this method's original random stream. Rank multipliers differ between methods and are intentionally preserved.
    std::mt19937_64 rng(sc::experiment_seed() +
                        static_cast<unsigned>(rank) * 32452843U);
    std::uniform_real_distribution<double> uniform(0.0, 1.0);
    std::vector<double> local(dimension), child(dimension);
    for (double &value : local)
      value = uniform(rng);
    // Initial vector hashes are collected before the search timer.
    unsigned long long initial_hash = 1469598103934665603ULL;
    for (double value : local) {
      unsigned long long bits;
      std::memcpy(&bits, &value, sizeof(bits));
      initial_hash ^= bits;
      initial_hash *= 1099511628211ULL;
    }
    std::array<unsigned long long, 8> initial_hashes{};
#ifdef USE_MPI
    MPI_Gather(&initial_hash, 1, MPI_UNSIGNED_LONG_LONG, initial_hashes.data(), 1,
               MPI_UNSIGNED_LONG_LONG, 0, MPI_COMM_WORLD);
#endif
    double local_fitness = problem.evaluate(local);
    std::vector<double> fitness;
    sc::gather_scalar(local_fitness, fitness);
    sc::trace_convergence(rank, 0, fitness);
    // Expose the eight original population slots; synchronize snapshots before donor reads and after disjoint writes.
    sc::SharedDoubleBuffer population(static_cast<size_t>(8) * dimension);
    sc::SharedDoubleBuffer offspring(static_cast<size_t>(8) * dimension);
    std::memcpy(population.data() + static_cast<size_t>(rank) * dimension, local.data(),
                sizeof(double) * dimension);
    population.synchronize();
    double global_best = std::numeric_limits<double>::infinity();
    int stagnant = 0;
    long long local_offspring_calls = 0, local_restart_calls = 0;
    int restart_events = 0;
    // Start the original search-only timer after loading and initialization; online model and synchronization work remains inside it.
    const double start = sc::wall_time();
    const auto queue_model = hga_queue::model(problem);
    hga_queue::Counts queue_counts;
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
      const int generation = completed_generations;
#else
    // Stop according to this method's original generation and/or exact-search budget; initialization and final audits remain separate.
    while (completed_generations < MAXGEN) {
      const int generation = completed_generations;
#endif
      // Author main.py updates historical best/stagnation from the entering
      // population, then reproduces and applies the already-decided restart.
      observe_entering_population(fitness, global_best, stagnant);
      std::array<int, 4> pool{};
      int mutation_rank = 0;
      if (rank == 0) {
        for (int &index : pool)
          index = rank_select(fitness, rng);
        mutation_rank = static_cast<int>(rng() % 8);
      }
#ifdef USE_MPI
      MPI_Bcast(pool.data(), 4, MPI_INT, 0, MPI_COMM_WORLD);
      MPI_Bcast(&mutation_rank, 1, MPI_INT, 0, MPI_COMM_WORLD);
#endif
      const int slot1 = static_cast<int>(rng() % 4);
      int slot2 = static_cast<int>(rng() % 3);
      if (slot2 >= slot1)
        ++slot2;
      // Sample distinct pool positions; duplicate selected individuals are legal.
      const int parent1 = pool[slot1], parent2 = pool[slot2];
      const double *p1 = population.data() + static_cast<size_t>(parent1) * dimension;
      const double *p2 = population.data() + static_cast<size_t>(parent2) * dimension;
      std::memcpy(child.data(), p1, sizeof(double) * dimension);
      const auto begin = block_begin(problem), end = block_end(problem);
      std::array<int, 4> blocks{0, 1, 2, 3};
      std::shuffle(blocks.begin(), blocks.end(), rng);
      const int chosen = 1 + static_cast<int>(rng() % 3);
      for (int q = 0; q < chosen; ++q) {
        const int lo = begin[blocks[q]], hi = end[blocks[q]];
        if (blocks[q] >= 2)
          continue; // Preserve compute-block operator, replace manufacturing operator.
        if (hi - lo < 2)
          continue;
        const int cut = lo + 1 + static_cast<int>(rng() % (hi - lo - 1));
        std::memcpy(child.data() + cut, p2 + cut, sizeof(double) * (hi - cut));
      }
      if (rank == mutation_rank)
        mutate_compute(child, problem, rng);
      const auto parent_queue1 = hga_queue::view(p1, problem.task_count(), queue_model);
      const auto parent_queue2 = hga_queue::view(p2, problem.task_count(), queue_model);
      auto child_queues = hga_queue::crossover(parent_queue1, parent_queue2,
                                               queue_model, rng, queue_counts);
      if (rank == mutation_rank)
        hga_queue::mutate(child_queues, rng, queue_counts);
      // A no-op queue operator must not introduce a representation-only edit.
      if (child_queues != parent_queue1)
        hga_queue::write(child, problem.task_count(), queue_model, child_queues,
                         &queue_counts);
      const long long remaining = SEARCH_EXACT_EVALUATION_BUDGET -
                                  (sc::global_sum(problem.search_evaluation_count()) -
                                   initial_exact_evaluations);
      if (rank < remaining)
        ++local_offspring_calls;
      const double child_fitness = rank < remaining
                                       ? problem.evaluate(child)
                                       : std::numeric_limits<double>::infinity();
      std::memcpy(offspring.data() + static_cast<size_t>(rank) * dimension,
                  child.data(), sizeof(double) * dimension);
      offspring.synchronize();
      std::vector<double> offspring_fitness;
      sc::gather_scalar(child_fitness, offspring_fitness);
      std::array<int, sc::kPopulationSize> selected{};
      if (rank == 0) {
        std::array<int, sc::kPopulationSize> parents{}, children{};
        std::iota(parents.begin(), parents.end(), 0);
        std::iota(children.begin(), children.end(), 0);
        std::stable_sort(parents.begin(), parents.end(),
                         [&](int a, int b) { return fitness[a] < fitness[b]; });
        std::stable_sort(children.begin(), children.end(), [&](int a, int b) {
          return offspring_fitness[a] < offspring_fitness[b];
        });
        for (int i = 0; i < 4; ++i)
          selected[i] = parents[i];
        for (int i = 0; i < 4; ++i)
          selected[4 + i] = std::isfinite(offspring_fitness[children[i]])
                                ? 8 + children[i]
                                : parents[4 + i];
      }
#ifdef USE_MPI
      MPI_Bcast(selected.data(), 8, MPI_INT, 0, MPI_COMM_WORLD);
#endif
      const int source = selected[rank];
      if (source < 8) {
        std::memcpy(local.data(),
                    population.data() + static_cast<size_t>(source) * dimension,
                    sizeof(double) * dimension);
        local_fitness = fitness[source];
      } else {
        const int index = source - 8;
        std::memcpy(local.data(),
                    offspring.data() + static_cast<size_t>(index) * dimension,
                    sizeof(double) * dimension);
        local_fitness = offspring_fitness[index];
      }
      sc::gather_scalar(local_fitness, fitness);
      const long long restart_remaining =
          SEARCH_EXACT_EVALUATION_BUDGET -
          (sc::global_sum(problem.search_evaluation_count()) -
           initial_exact_evaluations);
      std::array<int, 8> restart_order{};
      std::iota(restart_order.begin(), restart_order.end(), 0);
      std::stable_sort(restart_order.begin(), restart_order.end(),
                       [&](int a, int b) { return fitness[a] < fitness[b]; });
      int restart_slot = -1;
      for (int i = 4; i < 8; ++i)
        if (restart_order[i] == rank)
          restart_slot = i - 4;
      if (stagnant >= kStagnationLimit && restart_slot >= 0 &&
          restart_slot < restart_remaining) {
        edd_initialization(local, problem, rng);
        ++local_restart_calls;
        local_fitness = problem.evaluate(local);
      }
      if (stagnant >= kStagnationLimit) {
        stagnant = 0;
        ++restart_events;
      }
      std::memcpy(population.data() + static_cast<size_t>(rank) * dimension,
                  local.data(), sizeof(double) * dimension);
      population.synchronize();
      sc::gather_scalar(local_fitness, fitness);
      ++completed_generations;
      sc::trace_convergence(rank, completed_generations, fitness);
    }
    const double elapsed = sc::wall_time() - start;
#ifdef SEARCH_EXACT_EVALUATION_BUDGET
    const long long search_exact_evaluations =
        sc::global_sum(problem.search_evaluation_count()) - initial_exact_evaluations;
#endif
    const double stored_best = *std::min_element(fitness.begin(), fitness.end());
    const CEDDetailedMetrics detailed = problem.detailed_metrics(local);
    const long long slot_mismatches =
        sc::global_sum(std::abs(detailed.objective - local_fitness) >
                               1e-10 * std::max(1.0, std::abs(detailed.objective))
                           ? 1LL
                           : 0LL);
    const long long offspring_calls = sc::global_sum(local_offspring_calls);
    const long long restart_calls = sc::global_sum(local_restart_calls);
    std::vector<double> final_fitness;
    sc::gather_scalar(detailed.objective, final_fitness);
    const double best = *std::min_element(final_fitness.begin(), final_fitness.end());
    const long long actual_calls = sc::global_sum(problem.search_evaluation_count());
    if (slot_mismatches != 0 ||
        offspring_calls + restart_calls != search_exact_evaluations ||
        search_exact_evaluations > 400 ||
        actual_calls != search_exact_evaluations + 16 ||
        std::abs(best - stored_best) > 1e-10 * std::max(1.0, std::abs(best)))
      throw std::runtime_error("HGA budget/final objective audit failed");
    long long counts_local[] = {queue_counts.splices,
                                queue_counts.removed,
                                queue_counts.inserted,
                                queue_counts.mutated,
                                queue_counts.order_pairs,
                                queue_counts.order_violations},
              counts_global[6] = {};
    MPI_Reduce(counts_local, counts_global, 6, MPI_LONG_LONG, MPI_SUM, 0,
               MPI_COMM_WORLD);
    if (rank == 0) {
      std::cout << "Manufacturing queue splices = " << counts_global[0] << '\n'
                << "Manufacturing duplicate removals = " << counts_global[1] << '\n'
                << "Manufacturing missing-token insertions = " << counts_global[2]
                << '\n'
                << "Manufacturing adjacent constraints = " << counts_global[4] << '\n'
                << "Manufacturing adjacent violations = " << counts_global[5] << '\n'
                << "Manufacturing mutated queues = " << counts_global[3] << '\n';
      std::cout << "Initial vector hashes =";
      for (auto hash : initial_hashes)
        std::cout << ' ' << hash;
      std::cout << '\n';
      std::cout << "Offspring exact evaluations = " << offspring_calls << '\n'
                << "Restart exact evaluations = " << restart_calls << '\n'
                << "Restart events = " << restart_events << '\n'
                << "Final slot mismatches = " << slot_mismatches << '\n';
    }
    if (rank == 0)
      std::cout << std::setprecision(17)
                << "Actual exact evaluations = " << actual_calls << '\n'
                << "Initial exact evaluations = 8\nFinal exact evaluations = 8\n"
                << "Algorithm = HGA (standalone CED mapping, NP=8)\n"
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
