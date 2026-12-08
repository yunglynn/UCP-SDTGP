// DTGP/DTGP-AM island search: resource scoring and min-max ordering keys, exact
// evaluation, archive retention and periodic tree exchange. Publication cleanup only;
// executable semantics are checked against the frozen source.

// Communication inside the loop includes periodic elite synchronization and ring migration.
#include "search_core.h"
#include "dispatch.h"
#include "../../common/gp/am_reference.h"
#ifndef AM_ENABLED
#define AM_ENABLED 0
#endif
#ifndef TREE_ARCHIVE_CAPACITY
#define TREE_ARCHIVE_CAPACITY 8
#endif
static_assert(TREE_ARCHIVE_CAPACITY == 0 || TREE_ARCHIVE_CAPACITY == 8,
              "Archive ablation is0/8");
static_assert(PROXY_MODE == 0 || PROXY_MODE == 2 || PROXY_MODE == 3 || PROXY_MODE == 4,
              "0off/2learned/3native-rule/4uniform");
constexpr int kSources = TREE_ARCHIVE_CAPACITY + 1;
constexpr int kMigrationPeriod = 10;
struct LocalRuleArchive {
  std::vector<Rule> records;
  // Maintain the original verified record, deduplication and bounded archive retention
  // rules.
  void add(const Rule &r) {
    if (!TREE_ARCHIVE_CAPACITY)
      return;
    if (r.birth < 0 || !std::isfinite(r.fitness) || r.fitness >= 1e299)
      throw std::runtime_error("Unverified archive record");
    bool found = false;
    for (auto &old : records)
      if (old.genes == r.genes) {
        if (r.fitness < old.fitness)
          old = r;
        found = true;
        break;
      }
    if (!found)
      records.push_back(r);
    std::stable_sort(records.begin(), records.end(), [](const Rule &a, const Rule &b) {
      return a.fitness < b.fitness;
    });
    if (records.size() > TREE_ARCHIVE_CAPACITY)
      records.resize(TREE_ARCHIVE_CAPACITY);
  }
};
struct Migrant {
  Genome genes{};
  double fitness = 1e300;
  int birth = -1;
};
// Run the selected solver with its original initialization, stopping rules, collective
// order, search timer and final exact verification.
int main(int argc, char **argv) {
  static_assert(CONTROL_POLICY == 0 && PROXY_MODE == 0, "Exact baselines only");
  sc::MpiSession mpi(&argc, &argv);
  sc::require_eight_processes(mpi.size());
  const int rank = mpi.rank();
  try {
    sc::CedProblem problem(sc::kCloudCount, sc::kEdgeCount, sc::kDeviceCount, TNUM,
                           MOPT_NUM, sc::kDataPath, sc::kPowerPath);
    initialize_input_ranges(problem);
    const size_t D = problem.dimension();
    std::mt19937_64 initial_rng(sc::experiment_seed() + unsigned(rank) * 130363U);
    std::uniform_real_distribution<double> initial_uniform(0., 1.);
    std::vector<double> best_keys(D), active_keys(D), x(D);
    for (double &v : best_keys)
      v = initial_uniform(initial_rng);
    double best = problem.evaluate(best_keys), initial = 0.;
    MPI_Allreduce(&best, &initial, 1, MPI_DOUBLE, MPI_MIN, MPI_COMM_WORLD);
    // Initialize this method's original random stream. Rank multipliers differ between methods and are intentionally preserved.
    std::mt19937_64 rng(sc::experiment_seed() + unsigned(rank) * 130363U);
    std::uniform_real_distribution<double> uniform(0., 1.);
    std::vector<double> vw(kVmTerminals, 1. / kVmTerminals),
        tw(kTaskTerminals, 1. / kTaskTerminals);
    Rule active{};
    active.fitness = 1e300;
    active.birth = -1;
    for (auto &t : active.genes)
      t.fill(kInactive);
    int depth = 2 + int(rng() % 5);
    build_subtree(active.genes[0], 0, 0, depth, kVmTerminals, vw, 0., rng,
                  rank % 2 != 0);
    build_subtree(active.genes[1], 0, 0, depth, kTaskTerminals, tw, 0., rng,
                  rank % 2 != 0);
    Policy source(kSources), vm_policy(kVmTerminals), task_policy(kTaskTerminals),
        vm_ops(kFunctions), task_ops(kFunctions), proxy_policy(2);
    auto proxy_rng = rng;
    LocalRuleArchive archive;
    double alpha = AM_ENABLED ? 5. : 0., am_success = .2;
    std::array<double, 3> am_probability{};
    if (AM_ENABLED)
      am_probability = tree_probabilities(alpha);
    long long am_updates = 0, scope_updates = 0;
    Policy mutation_scope(3);
    long long updates[4] = {}, proposals = 0, known_count = 0, proxy_choices[2] = {},
              materializations = 0, feature_reads = 0, migrations = 0,
              migrant_builds = 0;
    double phases[4] = {};
    std::array<double, MAXGEN> history{};
    std::array<std::array<double, 14 + kSources>, MAXGEN> trace{};
    std::array<std::array<double, 7>, MAXGEN> selection_trace{};
    if (rank == 0)
      std::cout << std::setprecision(17)
                << "BASELINE,direct-resource-high-score_minmax-order_original-CED_no-"
                   "operation-finish-estimate\nINITIAL,"
                << initial << "\nISLANDS,8\nCONTROL_POLICY," << CONTROL_POLICY
                << "\nPROXY_MODE," << PROXY_MODE << "\nAM_ENABLED," << AM_ENABLED
                << "\nTREE_ARCHIVE_CAPACITY," << TREE_ARCHIVE_CAPACITY
                << "\nMIGRATION_PERIOD," << kMigrationPeriod
                << "\nPREWARM,0\nINITIAL_TREE_EVALUATIONS,0\n"
                << std::flush;
    MPI_Barrier(MPI_COMM_WORLD);
    // Start the original search-only timer after loading and initialization; online model and synchronization work remains inside it.
    double start = sc::wall_time();
    long long before = side_exact_decoder_calls;
    // Execute the original generation loop; preserve proposal order and every method-specific evaluation reservation.
    for (int g = 0; g < MAXGEN; ++g) {
      auto get = [&](int slot) -> Rule {
        if (slot == 0)
          return active;
        return slot - 1 < int(archive.records.size()) ? archive.records[slot - 1]
                                                      : active;
      };
      std::array<int, kSources> order{};
      std::iota(order.begin(), order.end(), 0);
      std::stable_sort(order.begin(), order.end(),
                       [&](int a, int b) { return get(a).fitness < get(b).fitness; });
      std::vector<int> eligible;
      for (int k = 0; k < kSources; ++k) {
        auto r = get(order[k]);
        bool duplicate = false;
        for (int e : eligible) {
          auto kept = get(order[e]);
          if (r.birth == kept.birth && r.fitness == kept.fitness &&
              r.genes == kept.genes) {
            duplicate = true;
            break;
          }
        }
        if (!duplicate)
          eligible.push_back(k);
      }
      std::vector<int> pressure_actions(eligible.size());
      std::iota(pressure_actions.begin(), pressure_actions.end(), 0);
      auto pick = [&](int &action) {
        action = source.choose_eligible(pressure_actions, rng);
        if (eligible.size() == 1)
          return eligible.front();
        int winner = eligible[rng() % eligible.size()];
        for (int draw = 1; draw < action + 1; ++draw) {
          int candidate = eligible[rng() % eligible.size()];
          if (get(order[candidate]).fitness < get(order[winner]).fitness)
            winner = candidate;
        }
        return winner;
      };
      int source_action = -1, donor_action = -1;
      int selected = pick(source_action);
      Rule parent = get(order[selected]);
      Genome trial = parent.genes;
      bool mutated = false;
      int region = -1;
      std::vector<int> vm_used, task_used, vm_op_used, task_op_used;
      double op = uniform(rng);
      if (op < .85) {
        Rule donor = get(order[pick(donor_action)]);
        int side = uniform(rng) < .5 ? 0 : 1;
        safe_cross(trial[side], donor.genes[side], rng);
      } else if (op < .95) {
        mutated = true;
        if (AM_ENABLED) {
          double u = uniform(rng);
          region = u < am_probability[0]                       ? 0
                   : u < am_probability[0] + am_probability[1] ? 1
                                                               : 2;
        } else
          region = mutation_scope.choose(rng);
        if (region == 0 || region == 1)
          policy_mutate(trial[0], kVmTerminals, vm_policy, vm_used, rng, vm_ops,
                        vm_op_used);
        if (region == 0 || region == 2)
          policy_mutate(trial[1], kTaskTerminals, task_policy, task_used, rng, task_ops,
                        task_op_used);
      }
      if (!complete(trial[0]) || !complete(trial[1]))
        throw std::runtime_error("Incomplete tree");
      ++proposals;
      double phase = sc::wall_time();
      long long exact_before = side_exact_decoder_calls,
                build_before = materializations;
      auto materialize = [&]() {
        double t = sc::wall_time();
        dispatch_solution(trial[0], trial[1], problem, x, g);
        phases[0] += sc::wall_time() - t;
        ++materializations;
        return x.data();
      };
      if (PROXY_MODE == 0)
        materialize();
      double construction_before_eval = phases[0];
      phase = sc::wall_time();
      double value = 0.;
      // Track whether this candidate has a verified exact value before assigning policy credit or updating retained rules.
      bool known = true;
      int proxy_action = -1;
      value = problem.evaluate(x);
      phases[1] += std::max(0., sc::wall_time() - phase -
                                    (phases[0] - construction_before_eval));
      known_count += known;
      // Compute feedback only against the selected verified parent; keep the original fixed reward normalization.
      double reward = parent.birth >= 0 && known
                          ? configuration_reward(parent.fitness, value, 1.)
                          : 0.;
      auto &row = trace[g];
      row[0] = rank;
      row[1] = g;
      row[2] = selected;
      row[3] = parent.birth;
      row[4] = parent.fitness;
      row[5] = value;
      row[6] = known;
      row[7] = reward;
      row[8] = mutated;
      row[9] = proxy_action;
      row[10] = alpha;
      row[11] = archive.records.size();
      row[12] = materializations - build_before;
      row[13] = side_exact_decoder_calls - exact_before;
      for (int k = 0; k < kSources; ++k)
        row[14 + k] = source.weights[k];
      // Update only executed policy actions after a candidate obtains true feedback and a verified parent is available.
      if (CONTROL_POLICY && parent.birth >= 0 && known) {
        source.update(source_action, reward);
        ++updates[0];
        if (donor_action >= 0 && donor_action != source_action) {
          source.update(donor_action, reward);
          ++updates[0];
        }
        for (auto pair : {std::make_pair(&vm_policy, &vm_used),
                          std::make_pair(&task_policy, &task_used)}) {
          auto &used = *pair.second;
          std::sort(used.begin(), used.end());
          used.erase(std::unique(used.begin(), used.end()), used.end());
          for (int a : used) {
            pair.first->update(a, reward);
            ++updates[1];
          }
        }
        for (auto pair : {std::make_pair(&vm_ops, &vm_op_used),
                          std::make_pair(&task_ops, &task_op_used)}) {
          auto &used = *pair.second;
          std::sort(used.begin(), used.end());
          used.erase(std::unique(used.begin(), used.end()), used.end());
          for (int a : used) {
            pair.first->update(a, reward);
            ++updates[2];
          }
        }
        if (PROXY_MODE == 2) {
          proxy_policy.update(proxy_action, reward);
          ++updates[3];
        }
      }
      if (mutated && parent.birth >= 0 && known) {
        if (AM_ENABLED) {
          am_success += (2. / 11.) * (double(value < parent.fitness) - am_success);
          if (am_success < .2)
            alpha = std::min(23., alpha / .817);
          else if (am_success > .2)
            alpha = std::max(2., alpha * .817);
          am_probability = tree_probabilities(alpha);
          ++am_updates;
        } else if (CONTROL_POLICY) {
          mutation_scope.update(region, reward);
          ++scope_updates;
        }
      }
      selection_trace[g] = {double(rank),
                            double(g),
                            double(source_action + 1),
                            double(donor_action + 1),
                            double(selected),
                            double(eligible.size()),
                            reward};
      phase = sc::wall_time();
      if (known) {
        if (!std::isfinite(value) || value >= 1e299)
          throw std::runtime_error("Invalid true value");
        active = {trial, value, g, -1};
        active_keys = x;
        archive.add(active);
        if (value < best) {
          best = value;
          best_keys = x;
        }
      } else if (active.birth < 0)
        throw std::runtime_error("No verified local active tree");
      phases[2] += sc::wall_time() - phase;
      // At the original ten-generation boundary, retain global elite synchronization and clockwise ring rule exchange in their original order.
      if ((g + 1) % kMigrationPeriod == 0) {
        phase = sc::wall_time();
        const Rule &chosen = archive.records.empty() ? active : archive.records.front();
        Migrant send{}, recv{};
        send.genes = chosen.genes;
        send.fitness = chosen.fitness;
        send.birth = chosen.birth;
        // Exchange the original migrant payload with the same neighbors and tag; do not replace this with solution-vector communication.
        MPI_Sendrecv(&send, sizeof(send), MPI_BYTE, (rank + 1) % 8, 1001, &recv,
                     sizeof(recv), MPI_BYTE, (rank + 7) % 8, 1001, MPI_COMM_WORLD,
                     MPI_STATUS_IGNORE);
        ++migrations;
        Rule incoming{recv.genes, recv.fitness, recv.birth, -1};
        if (incoming.birth < 0 || incoming.birth > g || !complete(incoming.genes[0]) ||
            !complete(incoming.genes[1]) || !std::isfinite(incoming.fitness))
          throw std::runtime_error("Bad migrant");
        archive.add(incoming);
        bool replace_active =
            TREE_ARCHIVE_CAPACITY == 0 && incoming.fitness < active.fitness;
        if (incoming.fitness < best || replace_active) {
          dispatch_solution(incoming.genes[0], incoming.genes[1], problem, x,
                            incoming.birth);
          ++migrant_builds;
          if (incoming.fitness < best) {
            best = incoming.fitness;
            best_keys = x;
          }
          if (replace_active) {
            active = incoming;
            active_keys = x;
          }
        }
        phases[3] += sc::wall_time() - phase;
        if (rank == 0)
          std::cout << "LOCAL_PROGRESS," << g + 1 << ',' << best << std::endl;
      }
      history[g] = best;
    }
    double elapsed = sc::wall_time() - start, max_time = 0.;
    MPI_Allreduce(&elapsed, &max_time, 1, MPI_DOUBLE, MPI_MAX, MPI_COMM_WORLD);
    long long counters[11] = {side_exact_decoder_calls - before,
                              updates[0],
                              updates[1],
                              updates[2],
                              updates[3],
                              proposals,
                              known_count,
                              materializations,
                              feature_reads,
                              migrations,
                              migrant_builds},
              all[11] = {};
    MPI_Reduce(counters, all, 11, MPI_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);
    std::vector<double> all_history(8 * MAXGEN),
        all_trace(8 * MAXGEN * (14 + kSources));
    MPI_Gather(history.data(), MAXGEN, MPI_DOUBLE, all_history.data(), MAXGEN,
               MPI_DOUBLE, 0, MPI_COMM_WORLD);
    MPI_Gather(trace.data(), MAXGEN * (14 + kSources), MPI_DOUBLE, all_trace.data(),
               MAXGEN * (14 + kSources), MPI_DOUBLE, 0, MPI_COMM_WORLD);
    std::vector<double> all_selection(8 * MAXGEN * 7);
    MPI_Gather(selection_trace.data(), MAXGEN * 7, MPI_DOUBLE, all_selection.data(),
               MAXGEN * 7, MPI_DOUBLE, 0, MPI_COMM_WORLD);
    if (rank == 0)
      for (int r = 0; r < 8 * MAXGEN; ++r) {
        std::cout << "SELECTION_TRACE";
        for (int k = 0; k < 7; ++k)
          std::cout << ',' << all_selection[r * 7 + k];
        std::cout << '\n';
      }
    double all_phases[4] = {};
    MPI_Reduce(phases, all_phases, 4, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    if (rank == 0) {
      // Execute the original generation loop; preserve proposal order and every method-specific evaluation reservation.
      for (int g = 0; g < MAXGEN; ++g) {
        double v = 1e300;
        for (int r = 0; r < 8; ++r)
          v = std::min(v, all_history[r * MAXGEN + g]);
        std::cout << "GEN," << g + 1 << ',' << v << '\n';
      }
      for (int r = 0; r < 8 * MAXGEN; ++r) {
        std::cout << "ISLAND_TRACE";
        for (int k = 0; k < 14 + kSources; ++k)
          std::cout << ',' << all_trace[r * (14 + kSources) + k];
        std::cout << '\n';
      }
    }
    if (!CONTROL_POLICY)
      for (auto *p : {&source, &vm_policy, &task_policy, &vm_ops, &task_ops,
                      &proxy_policy, &mutation_scope}) {
        for (double w : p->weights)
          if (w != 1.)
            throw std::runtime_error("Disabled policy learned");
        for (int n : p->trials)
          if (n)
            throw std::runtime_error("Disabled policy updated");
      }
    long long extra[2] = {am_updates, scope_updates}, global_extra[2] = {};
    MPI_Reduce(extra, global_extra, 2, MPI_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);
    if (rank == 0)
      std::cout << "AM_UPDATES," << global_extra[0] << "\nSCOPE_POLICY_UPDATES,"
                << global_extra[1] << '\n';
    if (!AM_ENABLED && alpha != 0.)
      throw std::runtime_error("AM-off state changed");
    if (rank == 0)
      std::cout << "AM_REMOVED," << int(!AM_ENABLED) << "\nINITIAL_EXACT,8\n";
    double error = std::fabs(problem.evaluate(best_keys) - best);
    const auto m = CED_LastDetailedMetrics();
    struct {
      double value;
      int rank;
    } mine{best, rank}, winner{};
    MPI_Allreduce(&mine, &winner, 1, MPI_DOUBLE_INT, MPI_MINLOC, MPI_COMM_WORLD);
    double metrics[] = {m.objective,
                        m.energy,
                        m.makespan,
                        m.average_operation_queue_wait,
                        m.average_task_communication_time,
                        m.total_transportation_time,
                        100. * m.cloud_load.used_count / m.cloud_load.total_count,
                        100. * m.edge_load.used_count / m.edge_load.total_count,
                        100. * m.device_load.used_count / m.device_load.total_count,
                        double(winner.rank)};
    MPI_Bcast(metrics, 10, MPI_DOUBLE, winner.rank, MPI_COMM_WORLD);
    if (rank == 0) {
      std::cout << "FINAL_METRICS";
      for (double v : metrics)
        std::cout << ',' << v;
      std::cout << '\n';
    }

    dispatch_solution(active.genes[0], active.genes[1], problem, x, active.birth);
    if (x != active_keys)
      throw std::runtime_error("Active tree/vector mismatch");
    error = std::max(error, std::fabs(problem.evaluate(x) - active.fitness));
    for (const auto &r : archive.records) {
      dispatch_solution(r.genes[0], r.genes[1], problem, x, r.birth);
      error = std::max(error, std::fabs(problem.evaluate(x) - r.fitness));
    }
    double global_error = 0., global_best = 0.;
    MPI_Allreduce(&error, &global_error, 1, MPI_DOUBLE, MPI_MAX, MPI_COMM_WORLD);
    MPI_Allreduce(&best, &global_best, 1, MPI_DOUBLE, MPI_MIN, MPI_COMM_WORLD);
    if (global_error > 1e-8)
      throw std::runtime_error("Stored true value mismatch");
    if (rank == 0) {
      std::cout << "The best solution = " << global_best << "\nTime = " << max_time
                << " s\nSEARCH_EXACT," << all[0] << "\nPOLICY_UPDATES," << all[1] << ','
                << all[2] << ',' << all[3] << ',' << all[4] << "\nPROPOSALS," << all[5]
                << "\nKNOWN_CHILDREN," << all[6] << "\nMATERIALIZATIONS," << all[7]
                << "\nFEATURE_READS," << all[8] << "\nTREE_MIGRATIONS," << all[9]
                << "\nMIGRANT_REBUILDS," << all[10]
                << "\nPER_GENERATION_COLLECTIVES,0\nMIGRATED_SOLUTION_VALUES,0\nFinal "
                   "population max error = "
                << global_error << "\nPHASE_MAX";
      for (double t : all_phases)
        std::cout << ',' << t;
      std::cout << std::endl;
    }
  } catch (const std::exception &e) {
    std::cerr << "rank " << rank << ": " << e.what() << std::endl;
    MPI_Abort(MPI_COMM_WORLD, 2);
    return 2;
  }
}
