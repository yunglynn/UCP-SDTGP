// UCP-SDTGP island search: dual-tree variation, lazy surrogate screening, verified
// archive updates, periodic elite synchronization and ring migration. Publication
// cleanup only; executable semantics are checked against the frozen source.

// Communication inside the loop includes periodic elite synchronization and ring migration.
#include "search_core.h"
#include "../../common/gp/am_reference.h"
#include <optional>
double CED_PreviewTreeProxy(int, int, int, const std::function<double(int)> &);
double CED_LastTreePrediction();
void CED_SetNextProxyCrossChoice(
    std::function<bool(
        double, const std::function<double(const std::function<double(int)> &)> &)>);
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
void CED_EnableDetailedMetrics(bool);
// Run the selected solver with its original initialization, stopping rules, collective
// order, search timer and final exact verification.
int main(int argc, char **argv) {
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
    std::vector<double> best_keys(D), x(D);
    Rule deferred_best{};
    deferred_best.birth = -1;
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
    Policy operator_policy(3);
    const std::array<double, 3> prior{.85, .10, .05};
    int operator_draws[3] = {};
    auto operator_probs = [&]() {
      const int n = std::accumulate(operator_policy.trials.begin(),
                                    operator_policy.trials.end(), 0);
      const double eps = std::min(1., std::log(3.) / std::max(1, n));
      double z = 0.;
      for (int i = 0; i < 3; ++i)
        z += prior[i] * operator_policy.weights[i];
      std::array<double, 3> p{};
      for (int i = 0; i < 3; ++i)
        p[i] = eps * prior[i] + (1 - eps) * prior[i] * operator_policy.weights[i] / z;
      if (std::abs(p[0] + p[1] + p[2] - 1.) > 1e-12)
        throw std::logic_error("operator probabilities");
      return p;
    };
    long long elite_syncs = 0, elite_replacements = 0;
    double elite_communication = 0., elite_update = 0.;
    long long updates[4] = {}, proposals = 0, known_count = 0, proxy_choices[2] = {},
              materializations = 0, feature_reads = 0, migrations = 0,
              migrant_builds = 0;
    Genome expanded{};
    int expanded_generation = -1;
    long long reused[3] = {};
    long long proxy_side_comparisons = 0, proxy_side_switches = 0;
    double side_gain[2][2]{};
    int side_samples[2][2]{};
    using DeltaFeatures = std::array<double, 5>;
    struct DeltaSample {
      DeltaFeatures features;
      double improvement;
    };
    std::vector<DeltaSample> delta_samples[2];
    double phases[4] = {};
    std::array<double, MAXGEN> history{};
    std::array<std::array<double, 14 + kSources>, MAXGEN> trace{};
    std::array<std::array<double, 7>, MAXGEN> selection_trace{};
    if (rank == 0)
      std::cout << std::setprecision(17) << "INITIAL," << initial
                << "\nISLANDS,8\nCONTROL_POLICY," << CONTROL_POLICY << "\nPROXY_MODE,"
                << PROXY_MODE << "\nAM_ENABLED," << AM_ENABLED
                << "\nTREE_ARCHIVE_CAPACITY," << TREE_ARCHIVE_CAPACITY
                << "\nMIGRATION_PERIOD," << kMigrationPeriod
                << "\nPREWARM,0\nINITIAL_TREE_EVALUATIONS,0\n"
                << std::flush;
    CED_EnableDetailedMetrics(false);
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
      int exact_donor_slot = -1;
      auto pick = [&](int &action, bool choosing_donor = false) {
        action = source.choose_eligible(pressure_actions, rng);
        if (eligible.size() == 1)
          return eligible.front();
        int winner = eligible[rng() % eligible.size()];
        int exact_winner = winner;
        bool used_prediction = false;
        auto has_prediction = [](const Rule &r) {
          return std::isfinite(r.prediction) && r.prediction < 1e299;
        };
        for (int draw = 1; draw < action + 1; ++draw) {
          int candidate = eligible[rng() % eligible.size()];
          const auto a = get(order[candidate]), b = get(order[winner]);
          if (a.fitness < get(order[exact_winner]).fitness)
            exact_winner = candidate;
          if (PROXY_CHOOSE_CROSS_SIDE == 9 && choosing_donor && has_prediction(a) &&
              has_prediction(b)) {
            used_prediction = true;
            auto score = [&](const Rule &r) {
              return r.fitness + std::abs(r.prediction - r.fitness);
            };
            if (score(a) < score(b))
              winner = candidate;
          } else if (a.fitness < b.fitness)
            winner = candidate;
        }
        if (choosing_donor)
          exact_donor_slot = order[exact_winner];
        if (used_prediction) {
          ++proxy_side_comparisons;
          proxy_side_switches += winner != exact_winner;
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
      // Sample variation from the learned operator distribution with the original crossover/mutation/reproduction priors.
      auto p = operator_probs();
      int selected_op = op < p[0] ? 0 : op < p[0] + p[1] ? 1 : 2;
      ++operator_draws[selected_op];
      int cross_side = -1;
      std::optional<std::mt19937_64> cross_rng;
      Rule donor{};
      const int parent_context = selected == 0 ? 0 : 1;
      if (selected_op == 0) {
        donor = get(order[pick(donor_action, true)]);
        const double draw = uniform(rng);
        cross_side = draw < .5 ? 0 : 1;
        if ((PROXY_CHOOSE_CROSS_SIDE == 4 || PROXY_CHOOSE_CROSS_SIDE == 5) &&
            parent.birth >= 0) {
          const auto &n = side_samples[parent_context];
          if (n[0] > 0 && n[1] > 0) {
            const auto &gain = side_gain[parent_context];
            const double a = gain[0] / n[0], b = gain[1] / n[1];
            if (a + b > 0.) {
              const double explore = std::min(1., std::log(2.) / (n[0] + n[1]));
              const int chosen =
                  draw < explore * .5 + (1. - explore) * a / (a + b) ? 0 : 1;
              ++proxy_side_comparisons;
              proxy_side_switches += chosen != cross_side;
              cross_side = chosen;
            }
          }
        }
        if (PROXY_CHOOSE_CROSS_SIDE == 6 || PROXY_CHOOSE_CROSS_SIDE == 7 ||
            PROXY_CHOOSE_CROSS_SIDE == 8)
          cross_rng.emplace(rng);
        safe_cross(trial[cross_side], donor.genes[cross_side], rng);
      } else if (selected_op == 1) {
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
      auto delta_features = [&](const Genome &genes) {
        DeltaFeatures f{};
        const int t = problem.task_count(), o = problem.operation_count();
        auto old = [&](int k) {
          return rule_coordinate(parent.genes[0], parent.genes[1], problem,
                                 parent.birth, k);
        };
        auto now = [&](int k) {
          return rule_coordinate(genes[0], genes[1], problem, g, k);
        };
        auto slot = [](double x, int n) { return n > 1 ? int(x * (n - 1)) : 0; };
        constexpr int samples = 16;
        for (int j = 0; j < samples; ++j) {
          const int i = int((2LL * j + 1) * t / (2 * samples));
          const bool a = old(i) > .5, b = now(i) > .5;
          f[0] += int(b) - int(a);
          f[1] += a != b || slot(old(t + i), a ? problem.task_edge_choice_count(i)
                                               : sc::kCloudCount) !=
                                slot(now(t + i), b ? problem.task_edge_choice_count(i)
                                                   : sc::kCloudCount);
          const int k = int((2LL * j + 1) * o / (2 * samples));
          const int q = int((2LL * ((j + 1) % samples) + 1) * o / (2 * samples));
          const int n = problem.operation_device_choice_count(k);
          f[2] += slot(old(2 * t + o + k), n) != slot(now(2 * t + o + k), n);
          f[3] +=
              (old(2 * t + k) < old(2 * t + q)) != (now(2 * t + k) < now(2 * t + q));
        }
        for (int i = 0; i < 4; ++i)
          f[i] /= samples;
        f[4] = std::min(1., best / std::max(parent.fitness, 1e-12));
        return f;
      };
      auto predicted_gain = [&](const DeltaFeatures &f) {
        double sum = 0., weights = 0.;
        for (const auto &sample : delta_samples[cross_side]) {
          double d = 0.;
          for (size_t i = 0; i < f.size(); ++i) {
            const double x = f[i] - sample.features[i];
            d += x * x;
          }
          const double w = std::exp(-24. * d);
          sum += w * sample.improvement;
          weights += w;
        }
        return sum / std::max(weights, 1e-12);
      };
      int last_ce_index = -1;
      const Genome *last_ce_genes = nullptr;
      double last_ce_score = 0.;
      auto proxy_coordinate = [&](const Genome &genes, int index) {
        auto key = [&](int k) {
          ++feature_reads;
          return rule_coordinate(genes[0], genes[1], problem, g, k);
        };
        const double v = key(index);
        return v;
      };
      ++proposals;
      double phase = sc::wall_time();
      long long exact_before = side_exact_decoder_calls,
                build_before = materializations;
      auto materialize = [&]() {
        double t = sc::wall_time();
        const bool same_vm = expanded_generation >= 0 && expanded[0] == trial[0];
        const bool same_task = expanded_generation >= 0 && expanded[1] == trial[1];
        const bool same_generation = expanded_generation == g;
        const bool ce =
            same_vm && (same_generation ||
                        !uses_progress(trial[0], kVmTerminals, (1u << 3) | (1u << 9)));
        const bool dev =
            same_vm && (same_generation ||
                        !uses_progress(trial[0], kVmTerminals, (1u << 3) | (1u << 4)));
        const bool order =
            same_task && (same_generation || !uses_progress(trial[1], kTaskTerminals,
                                                            (1u << 1) | (1u << 5)));
        build_solution_prepared(trial[0], trial[1], problem, x, g, ce, dev, order);
        expanded = trial;
        expanded_generation = g;
        reused[0] += ce;
        reused[1] += dev;
        reused[2] += order;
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
#ifdef SEARCH_EXACT_CAP_PER_ISLAND
      if (side_exact_decoder_calls - before >= SEARCH_EXACT_CAP_PER_ISLAND) {
        known = false;
        value = 1e300;
      } else
#endif
          if (PROXY_MODE == 0)
        value = problem.evaluate(x);
      else {
        proxy_action = PROXY_MODE == 3 ? 1 : proxy_policy.choose(proxy_rng);
        ++proxy_choices[proxy_action];
        if ((PROXY_CHOOSE_CROSS_SIDE == 2 || PROXY_CHOOSE_CROSS_SIDE == 3 ||
             PROXY_CHOOSE_CROSS_SIDE == 6 || PROXY_CHOOSE_CROSS_SIDE == 8 ||
             (PROXY_CHOOSE_CROSS_SIDE == 7 && parent.birth >= 0 &&
              delta_samples[cross_side < 0 ? 0 : cross_side].size() >= 4)) &&
            proxy_action == 1 && cross_side >= 0) {
          CED_SetNextProxyCrossChoice([&](double first, const auto &preview) {
            Genome alternative = parent.genes;
            auto alternate_rng = cross_rng ? *cross_rng : rng;
            const int other = cross_rng ? cross_side : 1 - cross_side;
            safe_cross(alternative[other], donor.genes[other], alternate_rng,
                       bool(cross_rng));
            if (alternative == trial)
              return false;
            if (PROXY_CHOOSE_CROSS_SIDE == 7) {
              ++proxy_side_comparisons;
              if (predicted_gain(delta_features(alternative)) <=
                  predicted_gain(delta_features(trial)))
                return false;
            }
            const double second = preview(
                [&](int index) { return proxy_coordinate(alternative, index); });
            if (!std::isfinite(second) || second >= 1e299)
              return false;
            if (PROXY_CHOOSE_CROSS_SIDE != 7) {
              ++proxy_side_comparisons;
              if (second >= first)
                return false;
            }
            trial = alternative;
            ++proxy_side_switches;
            return true;
          });
        }
        if (PROXY_CHOOSE_CROSS_SIDE == 1 && proxy_action == 1 && cross_side >= 0) {
          auto preview = [&](const Genome &genes) {
            return CED_PreviewTreeProxy(
                problem.task_count(), problem.operation_count() / MOPT_NUM, MOPT_NUM,
                [&](int index) { return proxy_coordinate(genes, index); });
          };
          const double first = preview(trial);
          if (std::isfinite(first) && first < 1e299) {
            Genome alternative = parent.genes;
            auto alternate_rng = rng;
            const int other = 1 - cross_side;
            safe_cross(alternative[other], donor.genes[other], alternate_rng);
            if (alternative != trial) {
              const double second = preview(alternative);
              if (std::isfinite(second) && second < 1e299) {
                ++proxy_side_comparisons;
                if (second < first) {
                  trial = alternative;
                  ++proxy_side_switches;
                }
              }
            }
          }
        }
        if (proxy_action == 0)
          CED_ForceNextProxyTrueEvaluation();
        CED_SetProxyDisagreementAuditHint(true);
        value = problem.evaluate_proxy_lazy(
            [&](int index) { return proxy_coordinate(trial, index); }, materialize);
        double truth = 0.;
        known = CED_LastCandidateTrueValue(truth);
        if (known)
          value = truth;
      }
      phases[1] += std::max(0., sc::wall_time() - phase -
                                    (phases[0] - construction_before_eval));
      known_count += known;
      // Compute feedback only against the selected verified parent; keep the original fixed reward normalization.
      double reward = parent.birth >= 0 && known
                          ? configuration_reward(parent.fitness, value, 1.)
                          : 0.;
      if (PROXY_CHOOSE_CROSS_SIDE == 7 && cross_side >= 0 && parent.birth >= 0 &&
          known) {
        const double gain = (parent.fitness - value) / std::max(parent.fitness, value);
        if (std::isfinite(gain))
          delta_samples[cross_side].push_back({delta_features(trial), gain});
      }
      if ((PROXY_CHOOSE_CROSS_SIDE == 4 ||
           (PROXY_CHOOSE_CROSS_SIDE == 5 && proxy_action == 0)) &&
          cross_side >= 0 && parent.birth >= 0 && known) {
        side_gain[parent_context][cross_side] += reward * reward;
        ++side_samples[parent_context][cross_side];
      }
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
        operator_policy.update(selected_op, reward);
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
      // Only verified candidates become the active rule and enter the true-fitness archive; proxy-only candidates do not overwrite it.
      if (known) {
        if (!std::isfinite(value) || value >= 1e299)
          throw std::runtime_error("Invalid true value");
        active = {trial, value, g, -1};
        if (PROXY_CHOOSE_CROSS_SIDE == 9)
          active.prediction = CED_LastTreePrediction();
        archive.add(active);
        if (value < best) {
          best = value;
          best_keys = x;
          deferred_best.birth = -1;
        }
      } else if (active.birth < 0)
        throw std::runtime_error("No verified local active tree");
      phases[2] += sc::wall_time() - phase;
      // At the original ten-generation boundary, retain global elite synchronization and clockwise ring rule exchange in their original order.
      if ((g + 1) % kMigrationPeriod == 0) {
        Rule local_best = active;
        if (!archive.records.empty() &&
            archive.records.front().fitness < local_best.fitness)
          local_best = archive.records.front();
        struct {
          double value;
          int rank;
        } local_elite{local_best.fitness, rank}, global_elite{},
            local_worst{active.fitness, rank}, global_worst{};
        const double elite_start = sc::wall_time();
        const double local_values[2] = {local_elite.value, local_worst.value};
        double values[16]{};
        MPI_Allgather(local_values, 2, MPI_DOUBLE, values, 2, MPI_DOUBLE,
                      MPI_COMM_WORLD);
        global_elite = {values[0], 0};
        global_worst = {values[1], 0};
        for (int i = 1; i < 8; ++i) {
          if (values[2 * i] < global_elite.value)
            global_elite = {values[2 * i], i};
          if (values[2 * i + 1] > global_worst.value)
            global_worst = {values[2 * i + 1], i};
        }
        Migrant elite{};
        if (rank == global_elite.rank) {
          elite.genes = local_best.genes;
          elite.fitness = local_best.fitness;
          elite.birth = local_best.birth;
        }
        if (global_elite.value < global_worst.value &&
            global_elite.rank != global_worst.rank) {
          if (rank == global_elite.rank)
            MPI_Send(&elite, sizeof(elite), MPI_BYTE, global_worst.rank, 1002,
                     MPI_COMM_WORLD);
          if (rank == global_worst.rank)
            MPI_Recv(&elite, sizeof(elite), MPI_BYTE, global_elite.rank, 1002,
                     MPI_COMM_WORLD, MPI_STATUS_IGNORE);
        }
        const double elite_update_start = sc::wall_time();
        elite_communication += elite_update_start - elite_start;
        ++elite_syncs;
        if (rank == global_worst.rank && elite.fitness < active.fitness) {
          if (elite.birth < 0 || !complete(elite.genes[0]) || !complete(elite.genes[1]))
            throw std::runtime_error("Invalid periodic elite");
          active = {elite.genes, elite.fitness, elite.birth, -1};
          archive.add(active);
          ++elite_replacements;
          if (active.fitness < best) {
            best = active.fitness;
            deferred_best = active;
          }
        }
        phase = sc::wall_time();
        elite_update += phase - elite_update_start;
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
        if (incoming.fitness < best) {
          best = incoming.fitness;
          deferred_best = incoming;
        }
        if (replace_active)
          active = incoming;
        phases[3] += sc::wall_time() - phase;
        if (rank == 0)
          std::cout << "LOCAL_PROGRESS," << g + 1 << ',' << best << std::endl;
      }
      history[g] = best;
    }
    CED_EnableDetailedMetrics(true);
    double elapsed = sc::wall_time() - start, max_time = 0.;
    MPI_Allreduce(&elapsed, &max_time, 1, MPI_DOUBLE, MPI_MAX, MPI_COMM_WORLD);
    long long total_reused[3] = {};
    MPI_Reduce(reused, total_reused, 3, MPI_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);
    if (rank == 0)
      std::cout << "REUSED_BLOCKS," << total_reused[0] << ',' << total_reused[1] << ','
                << total_reused[2] << '\n';
    double profile[8] = {elapsed,
                         phases[0],
                         phases[1],
                         phases[2],
                         phases[3],
                         double(side_exact_decoder_calls - before),
                         elite_communication,
                         elite_update};
    double profiles[64]{};
    MPI_Gather(profile, 8, MPI_DOUBLE, profiles, 8, MPI_DOUBLE, 0, MPI_COMM_WORLD);
    if (rank == 0)
      for (int i = 0; i < 8; ++i) {
        std::cout << "RANK_PHASE," << i;
        for (int j = 0; j < 8; ++j)
          std::cout << ',' << profiles[8 * i + j];
        std::cout << '\n';
      }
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
    int error_counts[4] = {CED_ProxyPredictionErrorObservations(),
                           CED_ProxyForcedPredictionCalls(),
                           int(proxy_side_comparisons), int(proxy_side_switches)},
        all_error_counts[4] = {};
    MPI_Reduce(error_counts, all_error_counts, 4, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);
    if (rank == 0)
      std::cout << "PROXY_SIDE_COMPARISONS," << all_error_counts[2]
                << "\nPROXY_SIDE_SWITCHES," << all_error_counts[3] << '\n';
    if (rank == 0)
      std::cout << "PREDICTION_ERROR_OBSERVATIONS," << all_error_counts[0]
                << "\nFORCED_PREDICTION_CALLS," << all_error_counts[1] << '\n';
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
    int counts[6] = {}, sum_counts[6] = {};
    auto final_p = operator_probs();
    double sum_p[3] = {};
    for (int i = 0; i < 3; ++i) {
      counts[i] = operator_draws[i];
      counts[3 + i] = operator_policy.trials[i];
    }
    MPI_Reduce(counts, sum_counts, 6, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Reduce(final_p.data(), sum_p, 3, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
    if (rank == 0) {
      std::cout << "OP_POLICY";
      for (int v : sum_counts)
        std::cout << ',' << v;
      for (double v : sum_p)
        std::cout << ',' << v / 8;
      std::cout << '\n';
    }
    MPI_Reduce(extra, global_extra, 2, MPI_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);
    if (rank == 0)
      std::cout << "AM_UPDATES," << global_extra[0] << "\nSCOPE_POLICY_UPDATES,"
                << global_extra[1] << '\n';
    if (!AM_ENABLED && alpha != 0.)
      throw std::runtime_error("AM-off state changed");
    if (elite_syncs != 5)
      throw std::runtime_error("Periodic elite count mismatch");
    long long total_replacements = 0;
    MPI_Reduce(&elite_replacements, &total_replacements, 1, MPI_LONG_LONG, MPI_SUM, 0,
               MPI_COMM_WORLD);
    if (rank == 0)
      std::cout << "ELITE_SYNC_CYCLES," << elite_syncs
                << "\nELITE_SYNC_PERIOD,10\nGLOBAL_ELITE_REPLACEMENTS,"
                << total_replacements << "\nAM_REMOVED," << int(!AM_ENABLED)
                << "\nINITIAL_EXACT,8\n";
    if (deferred_best.birth >= 0)
      build_solution(deferred_best.genes[0], deferred_best.genes[1], problem, best_keys,
                     deferred_best.birth);
    double error = std::fabs(problem.evaluate(best_keys) - best);
    build_solution(active.genes[0], active.genes[1], problem, x, active.birth);
    error = std::max(error, std::fabs(problem.evaluate(x) - active.fitness));
    for (const auto &r : archive.records) {
      build_solution(r.genes[0], r.genes[1], problem, x, r.birth);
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
