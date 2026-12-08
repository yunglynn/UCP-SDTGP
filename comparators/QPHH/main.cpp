// QPHH: discrete sequence actions, insertion probes, candidate-level Q feedback and the
// shared exact-evaluation budget. Publication cleanup only; executable semantics are
// checked against the frozen source.

/* QPHH CED adapter: state construction, Q-selected low-level scheduling
 * action, exact evaluation, reward/Q update, and greedy retention. */
#include "../../common/ced/benchmark_config.h"
#include "../../common/ced/ced_problem.h"
#include "../../common/mpi/mpi_support.h"
#include "qphh_sequence.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iostream>
#include <random>
namespace sc = standalone_ced;
namespace {
constexpr int kStates = 13;
constexpr int kActions = 3; // Effective value in the authors' QPHH.h.
constexpr double kEpsilon = 0.3;
constexpr double kDiscount = 0.5;
constexpr int kBestInsertionTrials = 15;
#ifdef SEARCH_EXACT_EVALUATION_BUDGET
constexpr int kSearchBudget = SEARCH_EXACT_EVALUATION_BUDGET;
#else
constexpr int kSearchBudget = 400;
#endif
// Implement state_from_change for this module; retain its input/output contract,
// iteration order and state updates.
int state_from_change(double old_value, double new_value) {
  const double improvement = std::log(old_value) - std::log(new_value);
  if (improvement < 0.0)
    return 0;
  if (improvement == 0.0)
    return 1;
  if (improvement > 1.0)
    return 11;
  if (improvement > 1e-1)
    return 2;
  if (improvement > 1e-2)
    return 3;
  if (improvement > 1e-3)
    return 4;
  if (improvement > 1e-4)
    return 5;
  if (improvement > 1e-5)
    return 6;
  if (improvement > 1e-6)
    return 7;
  if (improvement > 1e-7)
    return 8;
  if (improvement > 1e-8)
    return 9;
  if (improvement > 1e-9)
    return 10;
  return 12;
}
// Implement reward_from_change for this module; retain its input/output contract,
// iteration order and state updates.
double reward_from_change(double old_value, double new_value) {
  const double improvement = std::log(old_value) - std::log(new_value);
  if (improvement < 0.0)
    return -10.0;
  if (improvement >= 1e-1)
    return 10.0;
  if (improvement >= 1e-2)
    return 9.0;
  if (improvement >= 1e-3)
    return 8.0;
  if (improvement >= 1e-4)
    return 7.0;
  if (improvement >= 1e-5)
    return 6.0;
  if (improvement >= 1e-6)
    return 5.0;
  return 0.0;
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
    const int sequence_begin = 2 * TNUM;
    const int sequence_count = TNUM * MOPT_NUM;
    // Initialize this method's original random stream. Rank multipliers differ between methods and are intentionally preserved.
    std::mt19937_64 rng(sc::experiment_seed() + static_cast<unsigned>(rank) * 130363U);
    std::uniform_real_distribution<double> uniform(0.0, 1.0);
    std::vector<double> parent(dimension), child;
    for (double &value : parent)
      value = uniform(rng);
    double parent_fitness = problem.evaluate(parent);
    std::vector<double> initial_fitness;
    sc::gather_scalar(parent_fitness, initial_fitness);
    sc::trace_convergence(rank, 0, initial_fitness);
    double global_best =
        *std::min_element(initial_fitness.begin(), initial_fitness.end());
    std::array<std::array<double, kActions>, kStates> q{};
    for (auto &row : q)
      row.fill(1.0);
    int state = rank == 0 ? static_cast<int>(rng() % kStates) : 0;
    // Start the original search-only timer after loading and initialization; online model and synchronization work remains inside it.
    const double start = sc::wall_time();
    int completed_generations = 0;
    double previous_candidate_best = global_best;
    long long applied = 0, unchanged = 0, unrepresentable = 0;
    int negative_rewards = 0;
    int remaining_batches = kSearchBudget / 8;
#ifdef SEARCH_EXACT_EVALUATION_BUDGET
    const long long initial_exact_evaluations =
#if defined(INCLUDE_INITIAL_EXACT_EVALUATIONS) && INCLUDE_INITIAL_EXACT_EVALUATIONS
        0;
#else
        sc::global_sum(problem.search_evaluation_count());
#endif
#endif
    // Stop according to this method's original generation and/or exact-search budget; initialization and final audits remain separate.
    while (completed_generations < MAXGEN && remaining_batches > 0) {
      const int generation = completed_generations;
      int action = 0;
      if (rank == 0) {
        if (uniform(rng) < kEpsilon)
          action = static_cast<int>(rng() % kActions);
        else
          action = static_cast<int>(std::max_element(q[state].begin(), q[state].end()) -
                                    q[state].begin());
      }
#ifdef USE_MPI
      MPI_Bcast(&action, 1, MPI_INT, 0, MPI_COMM_WORLD);
#endif
      child = parent;
      const auto original =
          qphh_sequence::decode(parent.data() + sequence_begin, sequence_count);
      std::uniform_int_distribution<int> pick(0, sequence_count - 1);
      auto write_order = [&](const std::vector<int> &order, std::vector<double> &keys) {
        if (order == original)
          ++unchanged;
        else if (qphh_sequence::encode(order, keys.data() + sequence_begin))
          ++applied;
        else
          ++unrepresentable;
      };
      if (action < 2) {
        auto order = original;
        for (int repeat = 0; repeat < 3; ++repeat) {
          int from = pick(rng);
          if (action == 0) {
            int to = pick(rng);
            while (to == from)
              to = pick(rng);
            std::swap(order[from], order[to]);
          } else {
            int gap = repeat == 0 ? pick(rng) : repeat == 1 ? 0 : sequence_count;
            qphh_sequence::insert(order, from, gap);
          }
        }
        write_order(order, child);
      } else {
        const int chosen = pick(rng);
        double best_value = parent_fitness;
        // Each probe uses eight evaluations. Reserve one batch for the child.
        const int trials = std::min(kBestInsertionTrials, remaining_batches - 1);
        remaining_batches -= trials;
        for (int attempt = 0; attempt < trials; ++attempt) {
          auto order = original;
          int target = pick(rng);
          qphh_sequence::insert(order, chosen, target + (uniform(rng) >= 0.5));
          auto candidate = parent;
          write_order(order, candidate);
          const double value = problem.evaluate(candidate);
          if (value < best_value) {
            best_value = value;
            child.swap(candidate);
          }
        }
      }
      --remaining_batches;
      const double child_fitness = problem.evaluate(child);
      if (child_fitness < parent_fitness) {
        parent.swap(child);
        parent_fitness = child_fitness;
      }
      std::vector<double> generation_fitness;
      sc::gather_scalar(parent_fitness, generation_fitness);
      std::vector<double> candidates;
      sc::gather_scalar(child_fitness, candidates);
      const double new_best = *std::min_element(candidates.begin(), candidates.end());
      if (rank == 0) {
        const int next_state = state_from_change(previous_candidate_best, new_best);
        const double reward = reward_from_change(previous_candidate_best, new_best);
        previous_candidate_best = new_best;
        negative_rewards += reward < 0;
        const double alpha = 1.0 - 0.9 * static_cast<double>(generation + 1) / MAXGEN;
        const double max_next =
            *std::max_element(q[next_state].begin(), q[next_state].end());
        q[state][action] += alpha * (reward + kDiscount * max_next - q[state][action]);
        state = next_state;
        global_best = std::min(global_best, new_best);
      }
#ifdef USE_MPI
      MPI_Bcast(&global_best, 1, MPI_DOUBLE, 0, MPI_COMM_WORLD);
      MPI_Bcast(&state, 1, MPI_INT, 0, MPI_COMM_WORLD);
#endif
      ++completed_generations;
      sc::trace_convergence(rank, completed_generations, generation_fitness);
    }
    const double elapsed = sc::wall_time() - start;
#ifdef SEARCH_EXACT_EVALUATION_BUDGET
    const long long search_exact_evaluations =
        sc::global_sum(problem.search_evaluation_count()) - initial_exact_evaluations;
#endif
    const CEDDetailedMetrics detailed = problem.detailed_metrics(parent);
#ifdef USE_MPI
    long long counts[] = {applied, unchanged, unrepresentable};
    MPI_Allreduce(MPI_IN_PLACE, counts, 3, MPI_LONG_LONG_INT, MPI_SUM, MPI_COMM_WORLD);
    applied = counts[0];
    unchanged = counts[1];
    unrepresentable = counts[2];
#endif
    if (rank == 0) {
      std::cout << "Sequence changes / unchanged / unrepresentable = " << applied
                << " / " << unchanged << " / " << unrepresentable << '\n'
                << "Negative Q rewards = " << negative_rewards << '\n'
                << "Algorithm = QPHH (standalone CED mapping, NP=8)\n"
                << "Generation = " << completed_generations << '\n'
#ifdef SEARCH_EXACT_EVALUATION_BUDGET
                << "Search exact evaluations = " << search_exact_evaluations << '\n'
#endif
                << "The best solution = " << global_best << '\n'
                << "Time = " << elapsed << " s\n";
    }
    sc::print_global_metrics(parent_fitness, detailed);
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
  return 0;
}
