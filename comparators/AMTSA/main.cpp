// AMTSA CED adaptation: decoded bottleneck observation, eligible whole-operation moves
// and exact-evaluated acceptance. Publication cleanup only; executable semantics are
// checked against the frozen source.

/* AMTSA paper-guided CED mapping: alternate structural search and
 * bottleneck-guided spatial/temporal splitting under a scalar exact objective. */
#include "../../common/ced/benchmark_config.h"
#include "ced_problem.h"
#include "../../common/mpi/mpi_support.h"
#include "search_budget.h"
#include "amtsa_operators.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <numeric>
#include <random>
namespace sc = standalone_ced;
namespace {
// Clamp an encoding coordinate to the unit interval using the original bound
// comparisons.
double clamp01(double x) {
  return std::max(0.0, std::min(1.0, x));
}
// Implement tournament for this module; retain its input/output contract, iteration
// order and state updates.
int tournament(const std::vector<double> &fitness, std::mt19937_64 &rng) {
  int a = static_cast<int>(rng() % 8), b = static_cast<int>(rng() % 8);
  while (b == a)
    b = static_cast<int>(rng() % 8);
  return fitness[a] < fitness[b] ? a : b;
}
// Implement route_structure_search for this module; retain its input/output contract,
// iteration order and state updates.
void route_structure_search(std::vector<double> &child, const double *peer,
                            const double *elite, const sc::CedProblem &p,
                            std::mt19937_64 &rng) {
  const int t = p.task_count(), o = p.operation_count();
  const int mode = static_cast<int>(rng() % 3);
  if (mode == 0) {
    const int count = 1 + static_cast<int>(rng() % 16);
    for (int q = 0; q < count; ++q) {
      const int task = static_cast<int>(rng() % t);
      child[task] = peer[task];
      child[t + task] = peer[t + task];
    }
  } else if (mode == 1) {
    const int job = static_cast<int>(rng() % (o / p.operations_per_job()));
    const int first = 2 * t + job * p.operations_per_job();
    for (int q = 0; q < p.operations_per_job(); ++q) {
      child[first + q] = peer[first + q];
      child[2 * t + o + job * p.operations_per_job() + q] =
          peer[2 * t + o + job * p.operations_per_job() + q];
    }
  } else {
    const int start = static_cast<int>(rng() % o);
    const int length = std::min(o - start, 1 + static_cast<int>(rng() % 16));
    for (int q = 0; q < length; ++q) {
      const int j = 2 * t + start + q;
      child[j] = clamp01(0.5 * child[j] + 0.5 * elite[j]);
    }
    std::reverse(child.begin() + 2 * t + start, child.begin() + 2 * t + start + length);
  }
}
// Implement task_splitting_search for this module; retain its input/output contract,
// iteration order and state updates.
void task_splitting_search(std::vector<double> &child, const sc::CedProblem &p,
                           std::mt19937_64 &rng,
                           const amtsa_ced::Observation &observation,
                           long long &spatial_trials, long long &temporal_trials,
                           long long &spatial_moves, long long &temporal_moves) {
  if ((rng() & 1U) == 0) {
    ++spatial_trials;
    spatial_moves += amtsa_ced::spatial(child, p, observation);
  } else {
    ++temporal_trials;
    temporal_moves += amtsa_ced::temporal(child, p, observation);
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
    static_assert(MAXGEN == 50 && sc::kPopulationSize == 8,
                  "Requires canonical budget");
    SearchBudget evaluation_budget(mpi.size());
    std::cout.precision(17);
    sc::CedProblem problem(sc::kCloudCount, sc::kEdgeCount, sc::kDeviceCount, TNUM,
                           MOPT_NUM, sc::kDataPath, sc::kPowerPath);
    const int dimension = problem.dimension();
    // Initialize this method's original random stream. Rank multipliers differ between methods and are intentionally preserved.
    std::mt19937_64 rng(sc::experiment_seed() +
                        static_cast<unsigned>(rank) * 67867967U);
    std::uniform_real_distribution<double> uniform(0.0, 1.0);
    std::vector<double> local(dimension), child(dimension);
    for (double &value : local)
      value = uniform(rng);
    double local_fitness =
        evaluation_budget.initial([&] { return problem.evaluate(local); });
    std::vector<double> fitness;
    sc::gather_scalar(local_fitness, fitness);
    sc::trace_convergence(rank, 0, fitness);
    // Expose the eight original population slots; synchronize snapshots before donor reads and after disjoint writes.
    sc::SharedDoubleBuffer population(static_cast<size_t>(8) * dimension);
    std::memcpy(population.data() + static_cast<size_t>(rank) * dimension, local.data(),
                sizeof(double) * dimension);
    population.synchronize();
    // Start the original search-only timer after loading and initialization; online model and synchronization work remains inside it.
    const double start = sc::wall_time();
    auto observation = amtsa_ced::observe(problem, local, local_fitness);
    long long diagnostic_builds = 1, spatial_trials = 0, temporal_trials = 0;
    long long spatial_moves = 0, temporal_moves = 0, structure_trials = 0;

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
      const int elite_index = static_cast<int>(
          std::min_element(fitness.begin(), fitness.end()) - fitness.begin());
      const int peer_index = tournament(fitness, rng);
      const double *elite =
          population.data() + static_cast<size_t>(elite_index) * dimension;
      const double *peer =
          population.data() + static_cast<size_t>(peer_index) * dimension;
      std::memcpy(child.data(), local.data(), sizeof(double) * dimension);
      const double progress = static_cast<double>(generation) / std::max(1, MAXGEN - 1);
      if (observation.anchor_objective != local_fitness)
        throw std::runtime_error("Stale bottleneck observation");
      if (uniform(rng) < 1.0 - progress) {
        ++structure_trials;
        route_structure_search(child, peer, elite, problem, rng);
      } else
        task_splitting_search(child, problem, rng, observation, spatial_trials,
                              temporal_trials, spatial_moves, temporal_moves);
      auto trial = evaluation_budget.search([&] { return problem.evaluate(child); });
      if (!trial)
        throw std::runtime_error("Search budget exhausted");
      const double child_fitness = *trial;
      if (child_fitness <= local_fitness) {
        local.swap(child);
        local_fitness = child_fitness;
        observation = amtsa_ced::observe(problem, local, local_fitness);
        ++diagnostic_builds;
      }
      std::memcpy(population.data() + static_cast<size_t>(rank) * dimension,
                  local.data(), sizeof(double) * dimension);
      population.synchronize();
      sc::gather_scalar(local_fitness, fitness);
      ++completed_generations;
      sc::trace_convergence(rank, completed_generations, fitness);
    }
    const double elapsed = sc::wall_time() - start;
    const CEDDetailedMetrics detailed =
        evaluation_budget.final([&] { return problem.detailed_metrics(local); });
    if (std::fabs(detailed.objective - local_fitness) >
        1e-10 * std::max(1., std::fabs(local_fitness)))
      throw std::runtime_error("Final exact verification mismatch");
    const long long actual_decoder_calls = problem.search_evaluation_count();
    if (actual_decoder_calls != evaluation_budget.initial_calls() +
                                    evaluation_budget.used() +
                                    evaluation_budget.final_calls())
      throw std::runtime_error("Unbudgeted decoder evaluation detected");
    long long local_counts[] = {evaluation_budget.initial_calls(),
                                evaluation_budget.used(),
                                evaluation_budget.final_calls(),
                                structure_trials,
                                spatial_trials,
                                temporal_trials,
                                spatial_moves,
                                temporal_moves,
                                diagnostic_builds};
    long long global_counts[9] = {};
    MPI_Reduce(local_counts, global_counts, 9, MPI_LONG_LONG, MPI_SUM, 0,
               MPI_COMM_WORLD);
    if (rank == 0) {
      if (global_counts[1] > 400)
        throw std::runtime_error("Global400 search cap exceeded");
      std::cout
          << "Protocol = CED bottleneck/resource-partition/queue-order adaptation\n"
          << "Seed = " << sc::experiment_seed() << '\n'
          << "Initialization exact evaluations = " << global_counts[0] << '\n'
          << "Search exact evaluations = " << global_counts[1] << '\n'
          << "Final exact evaluations = " << global_counts[2] << '\n'
          << "Total exact decoder calls = "
          << global_counts[0] + global_counts[1] + global_counts[2] << '\n'
          << "Structure trials = " << global_counts[3] << '\n'
          << "Spatial trials = " << global_counts[4] << '\n'
          << "Temporal trials = " << global_counts[5] << '\n'
          << "Spatial gene moves = " << global_counts[6] << '\n'
          << "Temporal effective bucket moves = " << global_counts[7] << '\n'
          << "Decoded context builds = " << global_counts[8] << '\n';
    }
#ifdef SEARCH_EXACT_EVALUATION_BUDGET
    const long long search_exact_evaluations =
        sc::global_sum(problem.search_evaluation_count()) - initial_exact_evaluations;
#endif
    if (rank == 0)
      std::cout << "Algorithm = AMTSA (CED bottleneck adaptation, not task-volume "
                   "splitting, NP=8)\n"
                << "Generation = " << completed_generations << '\n'
#ifdef SEARCH_EXACT_EVALUATION_BUDGET
                << "Search exact evaluations = " << search_exact_evaluations << '\n'
#endif
                << "The best solution = "
                << *std::min_element(fitness.begin(), fitness.end()) << '\n'
                << "Time = " << elapsed << " s\n";
    sc::print_global_metrics(local_fitness, detailed);
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
