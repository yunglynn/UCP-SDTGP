// BP-CDE: four-block grouping, common context refresh, local/global DE roles and
// budgeted restart; no CMA stage. Publication cleanup only; executable semantics are
// checked against the frozen source.

/* Original-paper non-CMA mechanisms with fixed four CED blocks under fixed CED
 * comparison conditions. Initialization, MPI8/shared8, decoder and scalar objective are
 * retained. No native constraint violation output exists in this frozen CED interface:
 * feasibility/epsilon comparisons project to the existing scalar objective.
 */
#include "../../common/ced/benchmark_config.h"
#include "../../common/ced/ced_problem.h"
#include "../../common/mpi/mpi_support.h"
#include "strict_search_budget.h"
#include "bpcde_mechanisms.h"
#include <iomanip>
#include <memory>
#if !defined(SEARCH_EXACT_EVALUATION_BUDGET) || SEARCH_EXACT_EVALUATION_BUDGET != 400
#error "Compile all translation units with -DSEARCH_EXACT_EVALUATION_BUDGET=400"
#endif
namespace sc = standalone_ced;
namespace bp = bpcde;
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
    // Byte-for-byte same distribution/seed formula and initialization order.
    // Initialize this method's original random stream. Rank multipliers differ between methods and are intentionally preserved.
    std::mt19937_64 rng(sc::experiment_seed() +
                        static_cast<unsigned>(rank) * 49979687U);
    std::uniform_real_distribution<double> uniform(0.0, 1.0);
    std::vector<double> local(dimension), trial(dimension);
    for (double &value : local)
      value = uniform(rng);
    double local_fitness = problem.evaluate(local);
    std::vector<double> fitness;
    sc::gather_scalar(local_fitness, fitness);
    std::cout << std::setprecision(17);
    sc::trace_convergence(rank, 0, fitness);
    // Expose the eight original population slots; synchronize snapshots before donor reads and after disjoint writes.
    sc::SharedDoubleBuffer population(static_cast<size_t>(8) * dimension);
    std::memcpy(population.data() + static_cast<size_t>(rank) * dimension, local.data(),
                sizeof(double) * dimension);
    population.synchronize();
    int initial_best =
        int(std::min_element(fitness.begin(), fitness.end()) - fitness.begin());
    bp::Vec context(dimension);
    std::memcpy(context.data(),
                population.data() + static_cast<size_t>(initial_best) * dimension,
                sizeof(double) * dimension);
    double best_f = fitness[initial_best];
    bp::SearchBudget budget;
    int phase_calls[4] = {};
    int kinds[4] = {};
    int generations = 0, subproblems = 0, restarts = 0;
    std::mt19937_64 control(sc::experiment_seed() + 87654321U);
    // Start the original search-only timer after loading and initialization; online model and synchronization work remains inside it.
    const double start = sc::wall_time();
    std::unique_ptr<bp::Groups> groups;
    if (rank == 0)
      groups =
          std::make_unique<bp::Groups>(problem.task_count(), problem.operation_count());
    // Stop according to this method's original generation and/or exact-search budget; initialization and final audits remain separate.
    while (budget.remaining() >= 8) {
      int id = 0;
      std::vector<int> active;
      if (rank == 0) {
        id = groups->choose(control);
        active = groups->indices(id);
      }
      MPI_Bcast(&id, 1, MPI_INT, 0, MPI_COMM_WORLD);
      int n = int(active.size());
      MPI_Bcast(&n, 1, MPI_INT, 0, MPI_COMM_WORLD);
      active.resize(n);
      MPI_Bcast(active.data(), n, MPI_INT, 0, MPI_COMM_WORLD);
      ++subproblems;
      const double before_f = best_f;
      // Freeze best collaborator for the whole subproblem (Algorithm1).
      const bp::Vec collaborator = context;
      bp::Pop p;
      for (int i = 0; i < 8; ++i) {
        p[i].x.resize(n);
        for (int j = 0; j < n; ++j)
          p[i].x[j] = population.data()[static_cast<size_t>(i) * dimension + active[j]];
        p[i].f = INFINITY;
      }
      auto evaluate = [&](bp::Pop &batch, const std::vector<int> &requested,
                          int phase) {
        int count = budget.reserve(int(requested.size()));
        std::array<bool, 8> valid{};
        for (int i = 0; i < count; ++i)
          valid[requested[i]] = true;
        double f = INFINITY;
        if (valid[rank]) {
          bp::compose(trial, collaborator, active, batch[rank].x);
          f = problem.evaluate(trial);
          ++phase_calls[phase];
        }
        double scores[8];
        std::vector<double> keys(8 * n);
        MPI_Allgather(&f, 1, MPI_DOUBLE, scores, 1, MPI_DOUBLE, MPI_COMM_WORLD);
        MPI_Allgather(batch[rank].x.data(), n, MPI_DOUBLE, keys.data(), n, MPI_DOUBLE,
                      MPI_COMM_WORLD);
        for (int i = 0; i < 8; ++i) {
          batch[i].x.assign(keys.begin() + i * n, keys.begin() + (i + 1) * n);
          batch[i].f = scores[i];
        }
        return valid;
      };
      evaluate(p, {0, 1, 2, 3, 4, 5, 6, 7},
               0); // Context changed: all parent re-evaluations count.
      if (rank == 0)
        std::cout << "SUBPROBLEM," << subproblems << ",group=" << id
                  << ",dimension=" << n << ",used=" << budget.used() << '\n'
                  << std::flush;
      // Perform the original one-time local/global split with stable tie ordering.
      std::stable_sort(p.begin(), p.end(), bp::less); // Split ONCE per subproblem.
      bp::Individual subbest = *std::min_element(p.begin(), p.end(), bp::less);
      if (bp::needs_restart(p) && budget.remaining()) {
        bp::Pop restart = p;
        if (rank >= 4)
          for (double &v : restart[rank].x)
            v = uniform(rng);
        // Reserve and evaluate only requested population slots; unrequested survivors retain the original state.
        auto valid = evaluate(restart, {4, 5, 6, 7}, 1);
        for (int i = 4; i < 8; ++i)
          if (valid[i])
            p[i] = restart[i];
        ++restarts;
        for (const auto &i : p)
          if (bp::less(i, subbest))
            subbest = i;
      }
      auto record_best = [&]() {
        for (const auto &i : p)
          if (bp::less(i, subbest))
            subbest = i;
        if (subbest.f < best_f) {
          best_f = subbest.f;
          context = collaborator;
          for (int j = 0; j < n; ++j)
            context[active[j]] = subbest.x[j];
        }
        if (rank == 0)
          std::cout << "CONVERGENCE," << generations << ',' << best_f << '\n';
      };
      for (int g = 0; g < MAXGEN && budget.remaining(); ++g) {
        if (bp::converged(p, 0, 8))
          break;
        bool lc = bp::converged(p, 0, 4), gc = bp::converged(p, 4, 8);
        if (lc && gc)
          break;
        bp::Pop children = p;
        std::vector<int> requests = {4, 5, 6, 7};
        if (!lc)
          requests.insert(requests.end(), {0, 1, 2, 3});
        if (rank >= 4 || !lc) {
          int k = 0;
          children[rank].x = bp::mutate(p, rank, rng, k);
          ++kinds[k];
        }
        // Reserve and evaluate only requested population slots; unrequested survivors retain the original state.
        auto valid = evaluate(children, requests, 2);
        // Selection reads immutable old parents AND offspring, never partly updated
        // slots.
        p = bp::select(p, children, valid);
        std::array<int, 8> order{};
        std::iota(order.begin(), order.end(), 0);
        if (rank == 0) {
          std::shuffle(order.begin(), order.begin() + 4, control);
          std::shuffle(order.begin() + 4, order.end(), control);
        }
        MPI_Bcast(order.data(), 8, MPI_INT, 0, MPI_COMM_WORLD);
        auto saved = p;
        for (int i = 0; i < 8; ++i)
          p[i] = saved[order[i]];
        ++generations;
        record_best();
        if (rank == 0)
          std::cout << "PHASE,DE," << subproblems << ',' << g + 1 << ','
                    << budget.used() << ',' << best_f << '\n'
                    << std::flush;
      }
      subbest = *std::min_element(p.begin(), p.end(), bp::less);
      // User-selected No-CMA variant: no sampling, covariance work or CMA calls.
      if (subbest.f < best_f) {
        best_f = subbest.f;
        context = collaborator;
        for (int j = 0; j < n; ++j)
          context[active[j]] = subbest.x[j];
      }
      // Independent shared writes of disjoint slots; collective before next reads.
      bp::commit(population.data() + static_cast<size_t>(rank) * dimension, active,
                 p[rank].x);
      population.synchronize();
      if (rank == 0)
        groups->update(id, std::max(0., before_f - best_f));
    }
    const double elapsed = sc::wall_time() - start;
    if (rank == 0)
      std::cout << "FINAL_TRACE," << generations << ',' << best_f << '\n';
    // Eight final audits, all against the tracked exact best complete solution.
    local = context;
    local_fitness = best_f;
    // Recompute the retained complete solution with the same exact evaluator after search; this audit is outside the search budget/timer.
    const auto detailed = problem.detailed_metrics(local);
    if (std::abs(detailed.objective - best_f) > 1e-10 * std::max(1., std::abs(best_f)))
      // Recompute the retained complete solution with the same exact evaluator after search; this audit is outside the search budget/timer.
      throw std::runtime_error("Final best audit mismatch");
    int count = std::accumulate(std::begin(phase_calls), std::end(phase_calls), 0);
    if (problem.search_evaluation_count() != count + 2)
      throw std::runtime_error("Uncounted exact evaluator entry");
    int counts[4], operators[4];
    MPI_Reduce(phase_calls, counts, 4, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Reduce(kinds, operators, 4, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);
    const auto total = sc::global_sum(count);
    const auto actual = sc::global_sum(problem.search_evaluation_count());
    if (total != budget.used() || total > 400)
      throw std::runtime_error("400 global budget exceeded");
    if (rank == 0) {
      std::cout << "Protocol = BP-CDE No-CMA, paper mechanisms with four-block "
                   "CED/scalar adaptations\n"
                << "Seed = " << sc::experiment_seed() << '\n'
                << "Initialization exact evaluations = 8\nFinal exact evaluations = 8\n"
                << "Search exact evaluations = " << total << '\n'
                << "Total exact decoder calls = " << actual << '\n'
                << "Context refresh search evaluations = " << counts[0] << '\n'
                << "Regeneration search evaluations = " << counts[1] << '\n'
                << "DE search evaluations = " << counts[2] << '\n'
                << "CMA search evaluations = " << counts[3] << '\n'
                << "Mutation operator proposal counts = " << operators[0] << ','
                << operators[1] << ',' << operators[2] << ',' << operators[3] << '\n'
                << "Subproblems optimized = " << subproblems << '\n'
                << "Global restarts = " << restarts << '\n'
                << "CMA generations = " << 0 << '\n'
                << "Algorithm = BP-CDE No-CMA four-block CED adaptation (NP8, "
                   "local4/global4)\nGeneration = "
                << generations << '\n'
                << "The best solution = " << best_f << '\n'
                << "Time = " << elapsed << " s\n";
    }
    sc::print_global_metrics(local_fitness, detailed);
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
