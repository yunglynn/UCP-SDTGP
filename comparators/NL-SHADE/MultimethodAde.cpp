// Retained DE support linked by the selected driver; no operator, random draw or
// configuration is changed. Publication cleanup only; executable semantics are checked
// against the frozen source.

#ifndef CED_SCHEDULE_MULTIMETHOD_H
#include "Multimethod.h"
#endif
#include <cmath>
#include <cstring>
#ifndef ADE_SUBSPACE_DIM
#define ADE_SUBSPACE_DIM 48
#endif
#ifndef ADE_PATH_UPDATE_DIM
#define ADE_PATH_UPDATE_DIM 64
#endif
#ifndef ADE_LARGE_CROSSOVER_DIM
#define ADE_LARGE_CROSSOVER_DIM 3072
#endif
#ifndef ADE_HUGE_CROSSOVER_DIM
#define ADE_HUGE_CROSSOVER_DIM 236
#endif
#ifndef ADE_RANDOM_IMMIGRANTS
#define ADE_RANDOM_IMMIGRANTS 3
#endif
#ifndef ADE_BIPOP_BLOCK_CYCLING
#define ADE_BIPOP_BLOCK_CYCLING 0
#endif
#ifndef ADE_PROXY_ALIGNED_DIMENSIONS
#define ADE_PROXY_ALIGNED_DIMENSIONS 0
#endif
#ifndef ADE_FACTORY_STRATIFIED_BLOCK
#define ADE_FACTORY_STRATIFIED_BLOCK 0
#endif
#ifndef ADE_SPARSE_SUCCESS_ARCHIVE
#define ADE_SPARSE_SUCCESS_ARCHIVE 0
#endif
#ifndef ADE_SPARSE_ARCHIVE_SIZE
#define ADE_SPARSE_ARCHIVE_SIZE 8
#endif
#ifndef ADE_SPARSE_COMMIT
#define ADE_SPARSE_COMMIT 0
#endif
namespace {
// Implement clamp_value for this module; retain its input/output contract, iteration
// order and state updates.
double clamp_value(double value, double low, double high) {
  if (value < low)
    return low;
  if (value > high)
    return high;
  return value;
}
// Implement normal_step for this module; retain its input/output contract, iteration
// order and state updates.
double normal_step(double mean, double sigma) {
  if (sigma <= 0.0)
    return mean;
  const double u1 = (rand() + 1.0) / (RAND_MAX + 2.0);
  const double u2 = (rand() + 1.0) / (RAND_MAX + 2.0);
  return mean + sigma * sqrt(-2.0 * log(u1)) * cos(2.0 * kPi * u2);
}
// Implement copy_candidate for this module; retain its input/output contract, iteration
// order and state updates.
void copy_candidate(double *target, const double *source, int nvar) {
  std::memcpy(target, source, sizeof(double) * nvar);
}
// Implement normalize_population_range for this module; retain its input/output
// contract, iteration order and state updates.
bool normalize_population_range(int popsize, int &p_start, int &p_end) {
  if (p_start < 0)
    p_start = 0;
  if (p_end > popsize)
    p_end = popsize;
  return p_start < p_end;
}
// Implement ade_dim_index for this module; retain its input/output contract, iteration
// order and state updates.
int ade_dim_index(int nvar, int particle, int step, int salt) {
  return (step * 9973 + particle * 101 + salt * 4099) % nvar;
}
} // namespace
// Implement seri_diff_left_index for this module; retain its input/output contract,
// iteration order and state updates.
int MultiMet::seri_diff_left_index(int term) {
  return AdeDiffStart + term * 3;
}
// Implement seri_diff_right_index for this module; retain its input/output contract,
// iteration order and state updates.
int MultiMet::seri_diff_right_index(int term) {
  return AdeDiffStart + term * 3 + 1;
}
// Implement seri_diff_weight_index for this module; retain its input/output contract,
// iteration order and state updates.
int MultiMet::seri_diff_weight_index(int term) {
  return AdeDiffStart + term * 3 + 2;
}
MultiMet::AdeTrialStats::AdeTrialStats() {
  reset();
}
// Implement reset for this module; retain its input/output contract, iteration order
// and state updates.
void MultiMet::AdeTrialStats::reset() {
  success_count = 0;
  total_improvement = 0.0;
  memory_f1_num = 0.0;
  memory_f1_den = 0.0;
  memory_f2_num = 0.0;
  memory_f2_den = 0.0;
  memory_cr_sum = 0.0;
  fill(trial_base_count, trial_base_count + AdeBaseModeCount, 0);
  fill(trial_mutation_count, trial_mutation_count + AdeMutationTypeCount, 0);
  fill(trial_diff_count, trial_diff_count + AdeMaxDiffTerms, 0);
  fill(trial_diff_mode_count, trial_diff_mode_count + AdeDiffModeCount, 0);
  fill(&trial_base_diff_count[0][0],
       &trial_base_diff_count[0][0] + AdeBaseModeCount * AdeDiffModeCount, 0);
  fill(&trial_path_count[0][0][0],
       &trial_path_count[0][0][0] +
           AdeBaseModeCount * AdeDiffModeCount * AdeMutationTypeCount,
       0);
  fill(policy_base_hits, policy_base_hits + AdeBaseModeCount, 0);
  fill(policy_mutation_hits, policy_mutation_hits + AdeMutationTypeCount, 0);
  fill(policy_diff_hits, policy_diff_hits + AdeMaxDiffTerms, 0);
  fill(policy_diff_mode_hits, policy_diff_mode_hits + AdeDiffModeCount, 0);
  fill(&policy_base_diff_hits[0][0],
       &policy_base_diff_hits[0][0] + AdeBaseModeCount * AdeDiffModeCount, 0);
  fill(&policy_path_hits[0][0][0],
       &policy_path_hits[0][0][0] +
           AdeBaseModeCount * AdeDiffModeCount * AdeMutationTypeCount,
       0);
  fill(policy_base_reward_sqrt, policy_base_reward_sqrt + AdeBaseModeCount, 0.0);
  fill(policy_mutation_reward_sqrt, policy_mutation_reward_sqrt + AdeMutationTypeCount,
       0.0);
  fill(policy_diff_reward_sqrt, policy_diff_reward_sqrt + AdeMaxDiffTerms, 0.0);
  fill(policy_diff_mode_reward_sqrt, policy_diff_mode_reward_sqrt + AdeDiffModeCount,
       0.0);
  fill(&policy_base_diff_reward_sqrt[0][0],
       &policy_base_diff_reward_sqrt[0][0] + AdeBaseModeCount * AdeDiffModeCount, 0.0);
  fill(&policy_path_reward_sqrt[0][0][0],
       &policy_path_reward_sqrt[0][0][0] +
           AdeBaseModeCount * AdeDiffModeCount * AdeMutationTypeCount,
       0.0);
}
// Implement default_seri_policy for this module; retain its input/output contract,
// iteration order and state updates.
MultiMet::AdePolicyTables MultiMet::default_seri_policy() {
  AdePolicyTables tables = {};
  for (int state = 0; state < HyperStateCount; state++) {
    for (int i = 0; i < AdeBaseModeCount; i++)
      tables.base[state][i] = 1.0;
    for (int i = 0; i < AdeMutationTypeCount; i++)
      tables.mutation[state][i] = 1.0;
    for (int i = 0; i < AdeMaxDiffTerms; i++)
      tables.diff[state][i] = 1.0;
    for (int i = 0; i < AdeDiffModeCount; i++)
      tables.diff_mode[state][i] = 1.0;
    for (int base = 0; base < AdeBaseModeCount; base++) {
      for (int mode = 0; mode < AdeDiffModeCount; mode++) {
        tables.base_diff[state][base][mode] = 1.0;
        for (int mutation = 0; mutation < AdeMutationTypeCount; mutation++)
          tables.path[state][base][mode][mutation] = 1.0;
      }
    }
  }
  return tables;
}
// Implement share_seri_policy for this module; retain its input/output contract,
// iteration order and state updates.
void MultiMet::share_seri_policy(AdePolicyTables &tables, int source_state,
                                 double rate) {
  if (source_state < 0 || source_state >= HyperStateCount)
    return;
  for (int state = 0; state < HyperStateCount; state++) {
    if (state == source_state)
      continue;
    for (int i = 0; i < AdeBaseModeCount; i++)
      tables.base[state][i] +=
          rate * (tables.base[source_state][i] - tables.base[state][i]);
    for (int i = 0; i < AdeMutationTypeCount; i++)
      tables.mutation[state][i] +=
          rate * (tables.mutation[source_state][i] - tables.mutation[state][i]);
    for (int i = 0; i < AdeMaxDiffTerms; i++)
      tables.diff[state][i] +=
          rate * (tables.diff[source_state][i] - tables.diff[state][i]);
    for (int i = 0; i < AdeDiffModeCount; i++)
      tables.diff_mode[state][i] +=
          rate * (tables.diff_mode[source_state][i] - tables.diff_mode[state][i]);
    for (int base = 0; base < AdeBaseModeCount; base++) {
      for (int mode = 0; mode < AdeDiffModeCount; mode++) {
        tables.base_diff[state][base][mode] +=
            rate * (tables.base_diff[source_state][base][mode] -
                    tables.base_diff[state][base][mode]);
        for (int mutation = 0; mutation < AdeMutationTypeCount; mutation++) {
          tables.path[state][base][mode][mutation] +=
              rate * (tables.path[source_state][base][mode][mutation] -
                      tables.path[state][base][mode][mutation]);
        }
      }
    }
  }
}
// Implement normalize_seri for this module; retain its input/output contract, iteration
// order and state updates.
void MultiMet::normalize_seri(double *seri, double progress) {
  const double fmax = 0.55 - 0.25 * progress;
  const int active_limit = max(1, ade_active_size);
  seri[AdeBaseMode] = clamp_value((int)seri[AdeBaseMode], 0, AdeBaseModeCount - 1);
  seri[AdeBaseIndex] = clamp_value((int)seri[AdeBaseIndex], 0, active_limit - 1);
  seri[AdeDiffCount] = clamp_value((int)seri[AdeDiffCount], 1, AdeMaxDiffTerms);
  seri[AdeDiffModeIndex] =
      clamp_value((int)seri[AdeDiffModeIndex], 0, AdeDiffModeCount - 1);
  seri[AdeCr] = clamp_value(seri[AdeCr], 0.05, 1.0);
  seri[AdeMutationType] =
      clamp_value((int)seri[AdeMutationType], 0, AdeMutationTypeCount - 1);
  seri[AdeMutationRate] = clamp_value(seri[AdeMutationRate], 0.0, 0.16);
  seri[AdeMutationScale] = clamp_value(seri[AdeMutationScale], 1e-6,
                                       max(0.0015, 0.05 * (1.0 - progress) + 0.0015));
  seri[AdeMutationMix] = clamp_value(seri[AdeMutationMix], 0.0, 0.38);
  seri[AdePathBlend] = clamp_value(seri[AdePathBlend], 0.0, 0.65);
  seri[AdePathSource] = clamp_value((int)seri[AdePathSource], 0, 3);
  seri[AdePathScale] =
      clamp_value(seri[AdePathScale], 1e-6, max(0.04, 0.45 * (1.0 - progress) + 0.08));
  seri[AdePathRecentMix] = clamp_value(seri[AdePathRecentMix], 0.0, 0.45);
  for (int term = 0; term < AdeMaxDiffTerms; term++) {
    const int left = seri_diff_left_index(term);
    const int right = seri_diff_right_index(term);
    const int weight = seri_diff_weight_index(term);
    seri[left] = clamp_value((int)seri[left], 0, Popsize + 2);
    seri[right] = clamp_value((int)seri[right], 0, Popsize + 2);
    if ((int)seri[left] == (int)seri[right])
      seri[right] = ((int)seri[right] + 1) % active_limit;
    seri[weight] = clamp_value(seri[weight], 0.03, max(0.08, fmax));
  }
}
// Implement sample_left_source for this module; retain its input/output contract,
// iteration order and state updates.
int MultiMet::sample_left_source(int active_limit) {
  const double r = randval(0, 1);
  if (r < 0.45)
    return Popsize;
  if (r < 0.65)
    return Popsize + 2;
  if (r < 0.82)
    return rand() % active_limit;
  if (r < 0.92)
    return Popsize + 1;
  return rand() % active_limit;
}
// Implement sample_right_source for this module; retain its input/output contract,
// iteration order and state updates.
int MultiMet::sample_right_source(int active_limit) {
  const double r = randval(0, 1);
  if (r < 0.62)
    return rand() % active_limit;
  if (r < 0.78)
    return Popsize + 2;
  if (r < 0.90)
    return Popsize + 1;
  return Popsize;
}
namespace {
// Implement high_error_search for this module; retain its input/output contract,
// iteration order and state updates.
bool high_error_search(double best_fit, double progress, double threshold) {
  return best_fit > threshold && progress > 0.25;
}
// Implement high_error_epsilon for this module; retain its input/output contract,
// iteration order and state updates.
double high_error_epsilon(double progress, double base_rate, double floor_rate,
                          bool high_error) {
  const double epsilon = base_rate * (1.0 - progress);
  return high_error ? max(epsilon, floor_rate) : epsilon;
}
// Implement assign_path_seri for this module; retain its input/output contract,
// iteration order and state updates.
void assign_path_seri(MultiMet &solver, double *seri, double progress,
                      int hyper_state) {
  const int base =
      clamp_value((int)seri[MultiMet::AdeBaseMode], 0, MultiMet::AdeBaseModeCount - 1);
  const int mode = clamp_value((int)seri[MultiMet::AdeDiffModeIndex], 0,
                               MultiMet::AdeDiffModeCount - 1);
  const int mutation = clamp_value((int)seri[MultiMet::AdeMutationType], 0,
                                   MultiMet::AdeMutationTypeCount - 1);
  const double explore = 1.0 - progress;
  const double path_policy = solver.ade_policy.path[hyper_state][base][mode][mutation];
  const double path_activation = clamp_value((progress - 0.03) / 0.12, 0.0, 1.0);
  seri[MultiMet::AdePathBlend] =
      path_activation * (0.035 + 0.260 * explore * clamp_value(path_policy, 0.25, 2.5));
  if (solver.gbest_fit > 100.0 && solver.randval(0.0, 1.0) < 0.72)
    seri[MultiMet::AdePathSource] = solver.randval(0.0, 1.0) < 0.55 ? 1 : 3;
  else
    seri[MultiMet::AdePathSource] =
        (path_policy > 1.15 && solver.randval(0.0, 1.0) < 0.65) ? 0 : rand() % 4;
  seri[MultiMet::AdePathScale] = 0.04 + solver.randval(0.0, 0.34 * explore + 0.08);
  if (solver.gbest_fit < 0.0)
    seri[MultiMet::AdePathRecentMix] = 0.0;
  else if (solver.gbest_fit < 1.0)
    seri[MultiMet::AdePathRecentMix] = 0.05;
  else if (solver.gbest_fit > 100.0)
    seri[MultiMet::AdePathRecentMix] = 0.34;
  else
    seri[MultiMet::AdePathRecentMix] = 0.12;
}
} // namespace
// Implement sample_diff_terms for this module; retain its input/output contract,
// iteration order and state updates.
void MultiMet::sample_diff_terms(double *seri, const double *mf1, const double *mf2,
                                 double progress, const double *diff_policy) {
  int diff_count = 1;
  if (randval(0.0, 1.0) < 0.82) {
    const bool high_error = high_error_search(gbest_fit, progress, 1e4);
    diff_count = choose_policy_action(diff_policy, AdeMaxDiffTerms,
                                      0.10 * (1.0 - progress), !high_error) +
                 1;
  } else {
    const double r = randval(0, 1);
    if (r > 0.90 && r <= 0.985)
      diff_count = 2;
    else if (r > 0.985 && r <= 0.997)
      diff_count = 3;
    else if (r > 0.997)
      diff_count = 4;
  }
  seri[AdeDiffCount] = diff_count;
  const int active_limit = max(1, ade_active_size);
  for (int term = 0; term < AdeMaxDiffTerms; term++) {
    seri[seri_diff_left_index(term)] = sample_left_source(active_limit);
    seri[seri_diff_right_index(term)] = sample_right_source(active_limit);
    if ((int)seri[seri_diff_left_index(term)] == (int)seri[seri_diff_right_index(term)])
      seri[seri_diff_right_index(term)] = rand() % active_limit;
    const double base_f =
        (term == 0) ? mf1[rand() % AdeMemorySize] : mf2[rand() % AdeMemorySize];
    seri[seri_diff_weight_index(term)] =
        base_f + normal_step(0.0, 0.16 * (1.0 - progress) + 0.025);
  }
}
namespace {
// Implement pair_policy_mix for this module; retain its input/output contract,
// iteration order and state updates.
double pair_policy_mix(const double *base_diff_policy, int count, int base_mode,
                       double progress) {
  double min_weight = base_diff_policy[0];
  double max_weight = base_diff_policy[0];
  for (int i = 1; i < count; i++) {
    min_weight = min(min_weight, base_diff_policy[i]);
    max_weight = max(max_weight, base_diff_policy[i]);
  }
  const double confidence =
      clamp_value((max_weight - min_weight - 0.08) / 0.45, 0.0, 1.0);
  double mix_scale = 1.0;
  const double late_scale = clamp_value((progress - 0.35) / 0.45, 0.0, 1.0);
  if (base_mode == MultiMet::AdeBaseGlobalBest ||
      base_mode == MultiMet::AdeBaseCurrentToBest ||
      base_mode == MultiMet::AdeBaseCurrentToPBest)
    mix_scale = 1.0 - 0.45 * late_scale;
  else if (base_mode == MultiMet::AdeBasePersonalBest)
    mix_scale = 1.0 - 0.25 * late_scale;
  return mix_scale * (0.06 + 0.04 * confidence);
}
} // namespace
// Implement choose_diff_mode for this module; retain its input/output contract,
// iteration order and state updates.
void MultiMet::choose_diff_mode(double *seri, double progress, int base_mode,
                                const double *diff_mode_policy,
                                const double *base_diff_policy) {
  if (randval(0.0, 1.0) < 0.84) {
    double combined_policy[AdeDiffModeCount];
    const double mix =
        pair_policy_mix(base_diff_policy, AdeDiffModeCount, base_mode, progress);
    for (int mode = 0; mode < AdeDiffModeCount; mode++)
      combined_policy[mode] =
          diff_mode_policy[mode] * (1.0 - mix + mix * base_diff_policy[mode]);
    seri[AdeDiffModeIndex] = choose_policy_action(combined_policy, AdeDiffModeCount,
                                                  0.12 * (1.0 - progress), true);
  } else {
    const double r = randval(0, 1);
    if (r < 0.20)
      seri[AdeDiffModeIndex] = AdeDiffAdaptivePairs;
    else if (r < 0.30)
      seri[AdeDiffModeIndex] = AdeDiffRand1;
    else if (r < 0.43)
      seri[AdeDiffModeIndex] = AdeDiffBest1;
    else if (r < 0.61)
      seri[AdeDiffModeIndex] = AdeDiffCurrentToBest1;
    else if (r < 0.80)
      seri[AdeDiffModeIndex] = AdeDiffCurrentToPBest1;
    else if (r < 0.87)
      seri[AdeDiffModeIndex] = AdeDiffBeeNeighbor;
    else if (r < 0.93)
      seri[AdeDiffModeIndex] = AdeDiffRand2;
    else if (r < 0.98)
      seri[AdeDiffModeIndex] = AdeDiffElite;
    else
      seri[AdeDiffModeIndex] = AdeDiffOpposition;
  }
}
// Implement choose_base_strategy for this module; retain its input/output contract,
// iteration order and state updates.
void MultiMet::choose_base_strategy(double *seri, double progress,
                                    const double *base_policy) {
  if (randval(0.0, 1.0) < 0.82) {
    const bool high_error = high_error_search(gbest_fit, progress, 5e3);
    const double epsilon = high_error_epsilon(progress, 0.12, 0.02, high_error);
    seri[AdeBaseMode] = choose_policy_action(base_policy, AdeBaseModeCount, epsilon,
                                             progress > 0.55 && !high_error);
  } else {
    const double r = randval(0, 1);
    if (r < 0.24 + 0.18 * progress)
      seri[AdeBaseMode] = AdeBaseCurrentToBest;
    else if (r < 0.38 + 0.18 * progress)
      seri[AdeBaseMode] = AdeBaseGlobalBest;
    else if (r < 0.50 + 0.10 * progress)
      seri[AdeBaseMode] = AdeBasePersonalBest;
    else if (r < 0.62)
      seri[AdeBaseMode] = AdeBaseCurrentToPBest;
    else if (r < 0.72)
      seri[AdeBaseMode] = AdeBaseEliteMean;
    else if (r < 0.84)
      seri[AdeBaseMode] = AdeBaseIndexedBest;
    else if (r < 0.94)
      seri[AdeBaseMode] = AdeBaseRandomBest;
    else
      seri[AdeBaseMode] = AdeBaseCurrent;
  }
  seri[AdeBaseIndex] = rand() % max(1, ade_active_size);
}
// Implement choose_mutation_strategy for this module; retain its input/output contract,
// iteration order and state updates.
void MultiMet::choose_mutation_strategy(double *seri, double progress,
                                        const double *mutation_policy) {
  if (randval(0.0, 1.0) < 0.82) {
    const bool high_error = high_error_search(gbest_fit, progress, 5e3);
    const double epsilon = high_error_epsilon(progress, 0.12, 0.02, high_error);
    seri[AdeMutationType] = choose_policy_action(mutation_policy, AdeMutationTypeCount,
                                                 epsilon, !high_error);
  } else {
    const double r = randval(0, 1);
    if (r < 0.35 + 0.35 * progress)
      seri[AdeMutationType] = 0;
    else if (r < 0.55)
      seri[AdeMutationType] = 1;
    else if (r < 0.76)
      seri[AdeMutationType] = 3;
    else if (r < 0.86)
      seri[AdeMutationType] = 2;
    else if (r < 0.90)
      seri[AdeMutationType] = 6;
    else if (r < 0.96)
      seri[AdeMutationType] = 4;
    else
      seri[AdeMutationType] = 5;
  }
  const double explore = 1.0 - progress;
  seri[AdeMutationRate] = 0.003 + randval(0.0, 0.04 + 0.08 * explore);
  seri[AdeMutationScale] = 0.001 + randval(0.0, 0.035 * explore + 0.012);
  seri[AdeMutationMix] = randval(0.02, 0.25 + 0.12 * explore);
}
// Implement sample_seri for this module; retain its input/output contract, iteration
// order and state updates.
void MultiMet::sample_seri(double *seri, const double *mf1, const double *mf2,
                           const double *mcr, double progress,
                           const double *base_policy, const double *mutation_policy,
                           const double *diff_policy, const double *diff_mode_policy,
                           const double base_diff_policy[][AdeDiffModeCount]) {
  const int m = rand() % AdeMemorySize;
  choose_base_strategy(seri, progress, base_policy);
  sample_diff_terms(seri, mf1, mf2, progress, diff_policy);
  const int base = clamp_value((int)seri[AdeBaseMode], 0, AdeBaseModeCount - 1);
  choose_diff_mode(seri, progress, base, diff_mode_policy, base_diff_policy[base]);
  choose_mutation_strategy(seri, progress, mutation_policy);
  const double explore = 1.0 - progress;
  const int policy_state =
      (int)clamp_value(search_state(progress, 0), 0, HyperStateCount - 1);
  seri[seri_diff_weight_index(0)] = mf1[m] + normal_step(0.0, 0.18 * explore + 0.03);
  seri[seri_diff_weight_index(1)] = mf2[m] + normal_step(0.0, 0.18 * explore + 0.03);
  seri[AdeCr] = mcr[m] + normal_step(0.0, 0.22 * explore + 0.03);
  assign_path_seri(*this, seri, progress, policy_state);
  normalize_seri(seri, progress);
}
namespace {
// Implement limit_diff_count_by_state for this module; retain its input/output
// contract, iteration order and state updates.
void limit_diff_count_by_state(double *seri, double progress, int hyper_state,
                               double best_fit) {
  int max_diff_count = 2;
  if (hyper_state == MultiMet::HyperStagnation)
    max_diff_count = progress < 0.80 ? 4 : 3;
  else if (hyper_state == MultiMet::HyperEarly && progress < 0.20)
    max_diff_count = 3;
  else if (best_fit > 1e3 && progress > 0.25)
    max_diff_count = 3;
  else if (best_fit < 0.0)
    max_diff_count = 3;
  if ((int)seri[MultiMet::AdeDiffCount] > max_diff_count)
    seri[MultiMet::AdeDiffCount] = max_diff_count;
}
} // namespace
// Implement sample_seri for this module; retain its input/output contract, iteration
// order and state updates.
void MultiMet::sample_seri(double *seri, const double *mf1, const double *mf2,
                           const double *mcr, double progress, int hyper_state) {
  if (hyper_state < 0)
    hyper_state = 0;
  else if (hyper_state >= HyperStateCount)
    hyper_state = HyperStateCount - 1;
  sample_seri(seri, mf1, mf2, mcr, progress, ade_policy.base[hyper_state],
              ade_policy.mutation[hyper_state], ade_policy.diff[hyper_state],
              ade_policy.diff_mode[hyper_state], ade_policy.base_diff[hyper_state]);
  assign_path_seri(*this, seri, progress, hyper_state);
  limit_diff_count_by_state(seri, progress, hyper_state, gbest_fit);
  normalize_seri(seri, progress);
}
// Implement reset_seri_pool for this module; retain its input/output contract,
// iteration order and state updates.
void MultiMet::reset_seri_pool(double Seri[][AdeSeriSize], const double *mf1,
                               const double *mf2, const double *mcr, double progress,
                               int hyper_state) {
  if (hyper_state < 0)
    hyper_state = 0;
  else if (hyper_state >= HyperStateCount)
    hyper_state = HyperStateCount - 1;
  for (int i = 0; i < Popsize; i++)
    sample_seri(Seri[i], mf1, mf2, mcr, progress, hyper_state);
}
// Implement update_ade_memory for this module; retain its input/output contract,
// iteration order and state updates.
void MultiMet::update_ade_memory(double *mf1, double *mf2, double *mcr, int &memory_pos,
                                 const AdeTrialStats &stats) {
  if (stats.total_improvement <= 0.0)
    return;
  if (stats.memory_f1_den > 0.0)
    mf1[memory_pos] = stats.memory_f1_num / stats.memory_f1_den;
  if (stats.memory_f2_den > 0.0)
    mf2[memory_pos] = stats.memory_f2_num / stats.memory_f2_den;
  mcr[memory_pos] = stats.memory_cr_sum / stats.total_improvement;
  memory_pos = (memory_pos + 1) % AdeMemorySize;
}
namespace {
// Implement normalize_policy for this module; retain its input/output contract,
// iteration order and state updates.
void normalize_policy(double *policy, int count, double floor_value,
                      double ceiling_value) {
  double mean = 0.0;
  for (int action = 0; action < count; action++)
    mean += policy[action];
  mean /= max(1, count);
  if (mean <= 1e-12)
    mean = 1.0;
  for (int action = 0; action < count; action++)
    policy[action] = clamp_value(policy[action] / mean, floor_value, ceiling_value);
}
// Implement update_action_policy for this module; retain its input/output contract,
// iteration order and state updates.
void update_action_policy(double *policy, int count, const int *trial_count,
                          const int *hits, const double *reward_sqrt_sum,
                          double reward_scale, double alpha, double reward_weight,
                          double floor_value, double ceiling_value) {
  static vector<double> quality_by_action;
  quality_by_action.assign(count, 0.0);
  double total_trials = 0.0;
  double baseline_quality = 0.0;
  int total_hits = 0;
  for (int action = 0; action < count; action++) {
    if (trial_count[action] <= 0)
      continue;
    const double trials = trial_count[action] + 1e-12;
    const double success_rate = hits[action] / trials;
    const double mean_reward = reward_sqrt_sum[action] * reward_scale / trials;
    const double quality = 0.30 * success_rate + reward_weight * mean_reward;
    quality_by_action[action] = quality;
    total_trials += trial_count[action];
    total_hits += hits[action];
    baseline_quality += trial_count[action] * quality;
  }
  if (total_trials > 0.0)
    baseline_quality /= total_trials;
  if (total_trials > 0.0 && total_hits == 0) {
    for (int action = 0; action < count; action++) {
      const double tried_share =
          trial_count[action] > 0 ? trial_count[action] / total_trials : 0.0;
      policy[action] *= exp(-0.020 * tried_share);
    }
  } else {
    for (int action = 0; action < count; action++) {
      if (trial_count[action] <= 0)
        continue;
      const double trials = trial_count[action] + 1e-12;
      const double failure_rate = (trial_count[action] - hits[action]) / trials;
      const double advantage = quality_by_action[action] - baseline_quality;
      const double confidence = sqrt(trials / (trials + 2.0));
      const double penalty = advantage < 0.0 ? 0.025 * confidence * failure_rate : 0.0;
      policy[action] *= exp(alpha * advantage - penalty);
    }
  }
  normalize_policy(policy, count, floor_value, ceiling_value);
}
// Implement accumulate_policy_success for this module; retain its input/output
// contract, iteration order and state updates.
void accumulate_policy_success(int action, int count, double reward_sqrt, int *hits,
                               double *reward_sqrt_sum) {
  if (action < 0 || action >= count)
    return;
  hits[action]++;
  reward_sqrt_sum[action] += reward_sqrt;
}
// Implement update_pair_policy for this module; retain its input/output contract,
// iteration order and state updates.
void update_pair_policy(double policy[][MultiMet::AdeDiffModeCount],
                        const int trial_count[][MultiMet::AdeDiffModeCount],
                        const int hits[][MultiMet::AdeDiffModeCount],
                        const double reward_sqrt_sum[][MultiMet::AdeDiffModeCount],
                        double reward_scale) {
  const int action_count = MultiMet::AdeBaseModeCount * MultiMet::AdeDiffModeCount;
  update_action_policy(&policy[0][0], action_count, &trial_count[0][0], &hits[0][0],
                       &reward_sqrt_sum[0][0], reward_scale, 0.08, 0.35, 0.65, 1.45);
  for (int base = 0; base < MultiMet::AdeBaseModeCount; base++)
    for (int mode = 0; mode < MultiMet::AdeDiffModeCount; mode++)
      policy[base][mode] = clamp_value(policy[base][mode], 0.65, 1.45);
}
// Implement update_path_policy for this module; retain its input/output contract,
// iteration order and state updates.
void update_path_policy(
    double policy[][MultiMet::AdeDiffModeCount][MultiMet::AdeMutationTypeCount],
    const int trial_count[][MultiMet::AdeDiffModeCount][MultiMet::AdeMutationTypeCount],
    const int hits[][MultiMet::AdeDiffModeCount][MultiMet::AdeMutationTypeCount],
    const double reward_sqrt_sum[][MultiMet::AdeDiffModeCount]
                                [MultiMet::AdeMutationTypeCount],
    double reward_scale) {
  const int action_count = MultiMet::AdeBaseModeCount * MultiMet::AdeDiffModeCount *
                           MultiMet::AdeMutationTypeCount;
  update_action_policy(&policy[0][0][0], action_count, &trial_count[0][0][0],
                       &hits[0][0][0], &reward_sqrt_sum[0][0][0], reward_scale, 0.10,
                       0.45, 0.55, 1.65);
}
} // namespace
// Implement update_seri_policy for this module; retain its input/output contract,
// iteration order and state updates.
void MultiMet::update_seri_policy(int hyper_state, const AdeTrialStats &stats) {
  if (hyper_state < 0)
    hyper_state = 0;
  else if (hyper_state >= HyperStateCount)
    hyper_state = HyperStateCount - 1;
  const double reward_scale = 1.0 / sqrt(stats.total_improvement + 1e-12);
  update_action_policy(ade_policy.base[hyper_state], AdeBaseModeCount,
                       stats.trial_base_count, stats.policy_base_hits,
                       stats.policy_base_reward_sqrt, reward_scale, 0.18, 0.95, 0.04,
                       3.5);
  update_action_policy(ade_policy.mutation[hyper_state], AdeMutationTypeCount,
                       stats.trial_mutation_count, stats.policy_mutation_hits,
                       stats.policy_mutation_reward_sqrt, reward_scale, 0.16, 0.75,
                       0.04, 3.5);
  update_action_policy(ade_policy.diff[hyper_state], AdeMaxDiffTerms,
                       stats.trial_diff_count, stats.policy_diff_hits,
                       stats.policy_diff_reward_sqrt, reward_scale, 0.14, 0.65, 0.04,
                       3.5);
  update_action_policy(ade_policy.diff_mode[hyper_state], AdeDiffModeCount,
                       stats.trial_diff_mode_count, stats.policy_diff_mode_hits,
                       stats.policy_diff_mode_reward_sqrt, reward_scale, 0.16, 0.80,
                       0.04, 3.5);
  if (Nvar > 500000)
    return;
  update_pair_policy(ade_policy.base_diff[hyper_state], stats.trial_base_diff_count,
                     stats.policy_base_diff_hits, stats.policy_base_diff_reward_sqrt,
                     reward_scale);
  update_path_policy(ade_policy.path[hyper_state], stats.trial_path_count,
                     stats.policy_path_hits, stats.policy_path_reward_sqrt,
                     reward_scale);
}
// Implement collect_ade_trial_stats for this module; retain its input/output contract,
// iteration order and state updates.
void MultiMet::collect_ade_trial_stats(double Seri[][AdeSeriSize], unsigned char *Sflag,
                                       AdeTrialStats &stats, int p_start, int p_end) {
  stats.reset();
  if (!normalize_population_range(Popsize, p_start, p_end))
    return;
  const bool collect_high_order_stats = Nvar <= 500000;
  for (int i = p_start; i < p_end; i++) {
    const int trial_base = (int)Seri[i][AdeBaseMode];
    const int trial_mutation = (int)Seri[i][AdeMutationType];
    const int trial_diff = (int)Seri[i][AdeDiffCount];
    const int trial_diff_mode = (int)Seri[i][AdeDiffModeIndex];
    if (trial_base >= 0 && trial_base < AdeBaseModeCount)
      stats.trial_base_count[trial_base]++;
    if (trial_mutation >= 0 && trial_mutation < AdeMutationTypeCount)
      stats.trial_mutation_count[trial_mutation]++;
    if (trial_diff >= 1 && trial_diff <= AdeMaxDiffTerms)
      stats.trial_diff_count[trial_diff - 1]++;
    if (trial_diff_mode >= 0 && trial_diff_mode < AdeDiffModeCount)
      stats.trial_diff_mode_count[trial_diff_mode]++;
    if (collect_high_order_stats && trial_base >= 0 && trial_base < AdeBaseModeCount &&
        trial_diff_mode >= 0 && trial_diff_mode < AdeDiffModeCount)
      stats.trial_base_diff_count[trial_base][trial_diff_mode]++;
    if (collect_high_order_stats && trial_base >= 0 && trial_base < AdeBaseModeCount &&
        trial_diff_mode >= 0 && trial_diff_mode < AdeDiffModeCount &&
        trial_mutation >= 0 && trial_mutation < AdeMutationTypeCount)
      stats.trial_path_count[trial_base][trial_diff_mode][trial_mutation]++;
    if (newpop_fit[i] < pop_fit[i]) {
      Sflag[i] = false;
      const double success_f1 = Seri[i][seri_diff_weight_index(0)];
      const double success_f2 = Seri[i][seri_diff_weight_index(1)];
      const double success_cr = Seri[i][AdeCr];
      const double improvement = pop_fit[i] - newpop_fit[i];
      const double weight = improvement;
      const double reward_sqrt = sqrt(improvement);
      stats.success_count++;
      stats.total_improvement += weight;
      accumulate_policy_success(trial_base, AdeBaseModeCount, reward_sqrt,
                                stats.policy_base_hits, stats.policy_base_reward_sqrt);
      accumulate_policy_success(trial_mutation, AdeMutationTypeCount, reward_sqrt,
                                stats.policy_mutation_hits,
                                stats.policy_mutation_reward_sqrt);
      accumulate_policy_success(trial_diff - 1, AdeMaxDiffTerms, reward_sqrt,
                                stats.policy_diff_hits, stats.policy_diff_reward_sqrt);
      accumulate_policy_success(trial_diff_mode, AdeDiffModeCount, reward_sqrt,
                                stats.policy_diff_mode_hits,
                                stats.policy_diff_mode_reward_sqrt);
      if (collect_high_order_stats && trial_base >= 0 &&
          trial_base < AdeBaseModeCount && trial_diff_mode >= 0 &&
          trial_diff_mode < AdeDiffModeCount) {
        stats.policy_base_diff_hits[trial_base][trial_diff_mode]++;
        stats.policy_base_diff_reward_sqrt[trial_base][trial_diff_mode] += reward_sqrt;
        if (trial_mutation >= 0 && trial_mutation < AdeMutationTypeCount) {
          stats.policy_path_hits[trial_base][trial_diff_mode][trial_mutation]++;
          stats.policy_path_reward_sqrt[trial_base][trial_diff_mode][trial_mutation] +=
              reward_sqrt;
        }
      }
      if (ade_path_center != nullptr && ade_recent_path != nullptr) {
        const double path_rate =
            clamp_value(0.018 + 0.055 * Seri[i][AdePathBlend], 0.018, 0.075);
        const double recent_rate = clamp_value(2.2 * path_rate, 0.04, 0.16);
        const int path_update_dim = min(Nvar, ADE_PATH_UPDATE_DIM);
        for (int step = 0; step < path_update_dim; step++) {
          const int dim =
              path_update_dim == Nvar ? step : (i * 101 + step * 9973) % Nvar;
          const double successful_step = newpop[i][dim] - pop[i][dim];
          ade_path_center[dim] =
              (1.0 - path_rate) * ade_path_center[dim] + path_rate * successful_step;
          ade_recent_path[dim] = (1.0 - recent_rate) * ade_recent_path[dim] +
                                 recent_rate * successful_step;
        }
        ade_path_ready = true;
      }
      stats.memory_f1_num += weight * success_f1 * success_f1;
      stats.memory_f1_den += weight * success_f1;
      stats.memory_f2_num += weight * success_f2 * success_f2;
      stats.memory_f2_den += weight * success_f2;
      stats.memory_cr_sum += weight * success_cr;
    } else
      Sflag[i] = true;
  }
}
// Implement ade_active_population_size for this module; retain its input/output
// contract, iteration order and state updates.
int MultiMet::ade_active_population_size() const {
  return ade_active_size;
}
// Implement compact_active_population for this module; retain its input/output
// contract, iteration order and state updates.
void MultiMet::compact_active_population() {
  static vector<double> pop_store;
  static vector<double> ibest_store;
  vector<int> order(Popsize);
  vector<double> pop_fit_store(Popsize);
  vector<double> ibest_fit_store(Popsize);
  pop_store.resize(ade_active_size * Nvar);
  ibest_store.resize(ade_active_size * Nvar);
  for (int i = 0; i < Popsize; i++)
    order[i] = i;
  sort(order.begin(), order.end(),
       [&](int a, int b) { return pop_fit[a] < pop_fit[b]; });
  for (int i = 0; i < ade_active_size; i++) {
    const int source = order[i];
    copy_candidate(&pop_store[i * Nvar], pop[source], Nvar);
    copy_candidate(&ibest_store[i * Nvar], ibest[source], Nvar);
    pop_fit_store[i] = pop_fit[source];
    ibest_fit_store[i] = ibest_fit[source];
  }
  for (int i = ade_active_size; i < Popsize; i++) {
    const int source = i % ade_active_size;
    copy_candidate(pop[i], &pop_store[source * Nvar], Nvar);
    copy_candidate(ibest[i], &ibest_store[source * Nvar], Nvar);
    pop_fit[i] = pop_fit_store[source];
    ibest_fit[i] = ibest_fit_store[source];
  }
  for (int i = 0; i < ade_active_size; i++) {
    copy_candidate(pop[i], &pop_store[i * Nvar], Nvar);
    copy_candidate(ibest[i], &ibest_store[i * Nvar], Nvar);
    pop_fit[i] = pop_fit_store[i];
    ibest_fit[i] = ibest_fit_store[i];
  }
}
// Implement update_shade_population_size for this module; retain its input/output
// contract, iteration order and state updates.
void MultiMet::update_shade_population_size(double progress, int stagnant_generations,
                                            const AdeTrialStats &stats) {
  const int min_size = max(8, Popsize / 2);
  int target = (int)round(Popsize - (Popsize - min_size) * progress);
  if (stagnant_generations > 60 && stats.success_count == 0)
    target = max(target, ade_active_size - 1);
  if (target < min_size)
    target = min_size;
  else if (target > Popsize)
    target = Popsize;
  target = min(target, ade_active_size);
  if (target < ade_active_size) {
    ade_active_size = target;
    compact_active_population();
  }
}
// Implement adapt_successful_seri for this module; retain its input/output contract,
// iteration order and state updates.
void MultiMet::adapt_successful_seri(double *seri, const double *mf1, const double *mf2,
                                     const double *mcr, double progress) {
  const double explore = 1.0 - progress;
  const int m = rand() % AdeMemorySize;
  const double memory_mix = 0.12 + 0.18 * explore;
  if (randval(0.0, 1.0) < 0.10 * explore)
    seri[AdeBaseIndex] = rand() % max(1, ade_active_size);
  if (randval(0.0, 1.0) < 0.12 * explore)
    seri[AdeDiffCount] = 1 + rand() % 2;
  if (randval(0.0, 1.0) < 0.08 * explore)
    seri[AdeDiffModeIndex] = rand() % AdeDiffModeCount;
  seri[seri_diff_weight_index(0)] =
      (1.0 - memory_mix) * seri[seri_diff_weight_index(0)] +
      memory_mix * (mf1[m] + normal_step(0.0, 0.04 * explore + 0.008));
  seri[seri_diff_weight_index(1)] =
      (1.0 - memory_mix) * seri[seri_diff_weight_index(1)] +
      memory_mix * (mf2[m] + normal_step(0.0, 0.04 * explore + 0.008));
  seri[AdeCr] = (1.0 - memory_mix) * seri[AdeCr] +
                memory_mix * (mcr[m] + normal_step(0.0, 0.06 * explore + 0.008));
  if (randval(0.0, 1.0) < 0.08 * explore)
    seri[AdeMutationType] = rand() % AdeMutationTypeCount;
  seri[AdeMutationRate] += normal_step(0.0, 0.009 * explore + 0.0015);
  seri[AdeMutationScale] += normal_step(0.0, 0.003 * explore + 0.0006);
  seri[AdeMutationMix] += normal_step(0.0, 0.025 * explore + 0.003);
  normalize_seri(seri, progress);
}
namespace {
// Implement clamp_index for this module; retain its input/output contract, iteration
// order and state updates.
int clamp_index(double value, int low, int high) {
  const int index = (int)value;
  if (index < low)
    return low;
  if (index > high)
    return high;
  return index;
}
struct AdeCandidateContext {
  int base_mode;
  int diff_count;
  int diff_mode;
  int active_limit;
  int mutation_type;
  double diff_scale;
  double diff_weight[MultiMet::AdeMaxDiffTerms];
  double bee_phi;
  double mutation_rate;
  double mutation_scale;
  double mutation_mix;
  double crossover_rate;
  double path_blend;
  double path_scale;
  double path_recent_mix;
  int path_source;
  double lower_bound;
  double upper_bound;
  double bound_sum;
  double bound_range;
  const double *parent;
  const double *personal_best;
  const double *global_best;
  const double *pbest;
  const double *random_best;
  const double *indexed_best;
  const double *r1_best;
  const double *r2_best;
  const double *r3_best;
  const double *r4_best;
  const double *bee_neighbor_best;
  const double *elite_a_best;
  const double *elite_b_best;
  const double *base_vector;
  const double *path_center;
  const double *recent_path;
  const double *diff_left_value[MultiMet::AdeMaxDiffTerms];
  const double *diff_right_value[MultiMet::AdeMaxDiffTerms];
};
// Implement random_other_index for this module; retain its input/output contract,
// iteration order and state updates.
int random_other_index(int active_limit, int avoid) {
  if (active_limit <= 1)
    return 0;
  int index = rand() % active_limit;
  while (index == avoid)
    index = rand() % active_limit;
  return index;
}
const double *ade_source_pointer(MultiMet &solver, int candidate, int source,
                                 int active_limit) {
  if (source >= 0 && source < solver.ade_active_size)
    return solver.ibest[source];
  if (source >= solver.ade_active_size && source < solver.Popsize)
    return solver.ibest[source % active_limit];
  if (source == solver.Popsize)
    return solver.gbest;
  if (source == solver.Popsize + 1)
    return solver.pop[candidate];
  if (source == solver.Popsize + 2)
    return solver.ibest[candidate];
  return solver.pop[candidate];
}
// Implement collect_elite_indices for this module; retain its input/output contract,
// iteration order and state updates.
void collect_elite_indices(MultiMet &solver, int active_limit,
                           vector<int> &elite_indices) {
  const int elite_count = min(active_limit, max(1, active_limit / 5));
  elite_indices.clear();
  if ((int)elite_indices.capacity() < elite_count)
    elite_indices.reserve(elite_count);
  for (int candidate = 0; candidate < active_limit; candidate++) {
    int pos = 0;
    while (pos < (int)elite_indices.size() &&
           solver.ibest_fit[elite_indices[pos]] <= solver.ibest_fit[candidate])
      pos++;
    if (pos < elite_count) {
      elite_indices.insert(elite_indices.begin() + pos, candidate);
      if ((int)elite_indices.size() > elite_count)
        elite_indices.pop_back();
    }
  }
}
// Implement make_ade_context for this module; retain its input/output contract,
// iteration order and state updates.
AdeCandidateContext make_ade_context(MultiMet &solver, double *seri, int index,
                                     const vector<int> &elite_indices) {
  AdeCandidateContext ctx;
  ctx.active_limit = max(1, solver.ade_active_size);
  ctx.base_mode =
      clamp_index(seri[MultiMet::AdeBaseMode], 0, MultiMet::AdeBaseModeCount - 1);
  const int base_index =
      clamp_index(seri[MultiMet::AdeBaseIndex], 0, ctx.active_limit - 1);
  ctx.diff_count =
      clamp_index(seri[MultiMet::AdeDiffCount], 1, MultiMet::AdeMaxDiffTerms);
  ctx.diff_mode =
      clamp_index(seri[MultiMet::AdeDiffModeIndex], 0, MultiMet::AdeDiffModeCount - 1);
  ctx.diff_scale = 1.0 / sqrt((double)ctx.diff_count);
  ctx.lower_bound = solver.Lbound;
  ctx.upper_bound = solver.Ubound;
  ctx.bound_sum = solver.Lbound + solver.Ubound;
  ctx.bound_range = fabs((double)(solver.Ubound - solver.Lbound));
  const int pbest_index = elite_indices[rand() % elite_indices.size()];
  const int r1 = rand() % ctx.active_limit;
  const int r2 = random_other_index(ctx.active_limit, r1);
  const int r3 = random_other_index(ctx.active_limit, r2);
  const int r4 = random_other_index(ctx.active_limit, r3);
  const int random_best_index = rand() % ctx.active_limit;
  const int bee_neighbor =
      random_other_index(ctx.active_limit, index % ctx.active_limit);
  ctx.bee_phi = solver.randval(-1.0, 1.0);
  const int elite_a = elite_indices[rand() % elite_indices.size()];
  const int elite_b = elite_indices[rand() % elite_indices.size()];
  ctx.parent = solver.pop[index];
  ctx.personal_best = solver.ibest[index];
  ctx.global_best = solver.gbest;
  ctx.pbest = solver.ibest[pbest_index];
  ctx.random_best = solver.ibest[random_best_index];
  ctx.indexed_best = solver.ibest[base_index];
  ctx.r1_best = solver.ibest[r1];
  ctx.r2_best = solver.ibest[r2];
  ctx.r3_best = solver.ibest[r3];
  ctx.r4_best = solver.ibest[r4];
  ctx.bee_neighbor_best = solver.ibest[bee_neighbor];
  ctx.elite_a_best = solver.ibest[elite_a];
  ctx.elite_b_best = solver.ibest[elite_b];
  ctx.base_vector = 0;
  if (ctx.base_mode == MultiMet::AdeBasePersonalBest)
    ctx.base_vector = ctx.personal_best;
  else if (ctx.base_mode == MultiMet::AdeBaseGlobalBest)
    ctx.base_vector = ctx.global_best;
  else if (ctx.base_mode == MultiMet::AdeBaseRandomBest)
    ctx.base_vector = ctx.random_best;
  else if (ctx.base_mode == MultiMet::AdeBaseIndexedBest)
    ctx.base_vector = ctx.indexed_best;
  else if (ctx.base_mode == MultiMet::AdeBaseEliteMean)
    ctx.base_vector = ctx.pbest;
  else if (ctx.base_mode == MultiMet::AdeBaseCurrent)
    ctx.base_vector = ctx.parent;
  for (int term = 0; term < MultiMet::AdeMaxDiffTerms; term++) {
    int diff_left =
        clamp_index(seri[MultiMet::seri_diff_left_index(term)], 0, solver.Popsize + 2);
    int diff_right =
        clamp_index(seri[MultiMet::seri_diff_right_index(term)], 0, solver.Popsize + 2);
    if (diff_left == diff_right)
      diff_right = (diff_right + 1) % ctx.active_limit;
    ctx.diff_weight[term] = seri[MultiMet::seri_diff_weight_index(term)];
    ctx.diff_left_value[term] =
        ade_source_pointer(solver, index, diff_left, ctx.active_limit);
    ctx.diff_right_value[term] =
        ade_source_pointer(solver, index, diff_right, ctx.active_limit);
  }
  ctx.mutation_type = (int)seri[MultiMet::AdeMutationType];
  ctx.mutation_rate = seri[MultiMet::AdeMutationRate];
  ctx.mutation_scale = seri[MultiMet::AdeMutationScale] * ctx.bound_range;
  ctx.mutation_mix = seri[MultiMet::AdeMutationMix];
  ctx.crossover_rate = seri[MultiMet::AdeCr];
  ctx.path_blend = seri[MultiMet::AdePathBlend];
  ctx.path_source = clamp_index(seri[MultiMet::AdePathSource], 0, 3);
  ctx.path_scale = seri[MultiMet::AdePathScale];
  ctx.path_center = solver.ade_path_ready ? solver.ade_path_center : 0;
  ctx.recent_path = solver.ade_path_ready ? solver.ade_recent_path : 0;
  ctx.path_recent_mix = seri[MultiMet::AdePathRecentMix];
  return ctx;
}
// Implement build_ade_base_value for this module; retain its input/output contract,
// iteration order and state updates.
double build_ade_base_value(const AdeCandidateContext &ctx, int dim) {
  if (ctx.base_vector)
    return ctx.base_vector[dim];
  switch (ctx.base_mode) {
  case MultiMet::AdeBaseCurrentToBest:
    return ctx.parent[dim] +
           ctx.diff_weight[0] * (ctx.global_best[dim] - ctx.parent[dim]);
  case MultiMet::AdeBaseCurrentToPBest:
    return ctx.parent[dim] + ctx.diff_weight[0] * (ctx.pbest[dim] - ctx.parent[dim]);
  default:
    return ctx.parent[dim];
  }
}
// Implement ade_diff_delta for this module; retain its input/output contract, iteration
// order and state updates.
double ade_diff_delta(const AdeCandidateContext &ctx, int dim, double current_value) {
  switch (ctx.diff_mode) {
  case MultiMet::AdeDiffAdaptivePairs: {
    double delta = 0.0;
    for (int term = 0; term < ctx.diff_count; term++) {
      delta += ctx.diff_scale * ctx.diff_weight[term] *
               (ctx.diff_left_value[term][dim] - ctx.diff_right_value[term][dim]);
    }
    return delta;
  }
  case MultiMet::AdeDiffRand1:
    return ctx.diff_weight[0] * (ctx.r1_best[dim] - ctx.r2_best[dim]);
  case MultiMet::AdeDiffBest1:
    return 0.5 * ctx.diff_weight[0] * (ctx.global_best[dim] - current_value) +
           ctx.diff_weight[1] * (ctx.r1_best[dim] - ctx.r2_best[dim]);
  case MultiMet::AdeDiffCurrentToBest1:
    return ctx.diff_weight[0] * (ctx.global_best[dim] - ctx.parent[dim]) +
           ctx.diff_weight[1] * (ctx.r1_best[dim] - ctx.r2_best[dim]);
  case MultiMet::AdeDiffCurrentToPBest1:
    return ctx.diff_weight[0] * (ctx.pbest[dim] - ctx.parent[dim]) +
           ctx.diff_weight[1] * (ctx.r1_best[dim] - ctx.r2_best[dim]);
  case MultiMet::AdeDiffRand2:
    return ctx.diff_scale *
           (ctx.diff_weight[0] * (ctx.r1_best[dim] - ctx.r2_best[dim]) +
            ctx.diff_weight[1] * (ctx.r3_best[dim] - ctx.r4_best[dim]));
  case MultiMet::AdeDiffElite:
    return ctx.diff_weight[0] * (ctx.elite_a_best[dim] - ctx.elite_b_best[dim]);
  case MultiMet::AdeDiffOpposition: {
    const double opposite = ctx.bound_sum - ctx.r1_best[dim];
    return ctx.diff_weight[0] * (opposite - ctx.r2_best[dim]);
  }
  case MultiMet::AdeDiffBeeNeighbor:
    return ctx.diff_weight[0] * ctx.bee_phi *
           (ctx.bee_neighbor_best[dim] - ctx.parent[dim]);
  default:
    return 0.0;
  }
}
// Implement repair_ade_bound for this module; retain its input/output contract,
// iteration order and state updates.
double repair_ade_bound(const AdeCandidateContext &ctx, int dim, double value) {
  if (value > ctx.upper_bound)
    return 0.5 * (ctx.upper_bound + ctx.parent[dim]);
  if (value < ctx.lower_bound)
    return 0.5 * (ctx.lower_bound + ctx.parent[dim]);
  return value;
}
// Implement mutate_ade_value for this module; retain its input/output contract,
// iteration order and state updates.
double mutate_ade_value(MultiMet &solver, const AdeCandidateContext &ctx, int dim,
                        double value) {
  if (ctx.mutation_type == 0)
    return repair_ade_bound(ctx, dim, value);
  if (ctx.mutation_type == 1) {
    if (solver.randval(0.0, 1.0) < ctx.mutation_rate)
      value += normal_step(0.0, ctx.mutation_scale);
  } else if (ctx.mutation_type == 2) {
    if (solver.randval(0.0, 1.0) < ctx.mutation_rate) {
      double cauchy = tan(kPi * (solver.randval(0.0, 1.0) - 0.5));
      cauchy = clamp_value(cauchy, -4.0, 4.0);
      value += ctx.mutation_scale * cauchy;
    }
  } else if (ctx.mutation_type == 3) {
    value += ctx.mutation_mix * (ctx.global_best[dim] - value);
    if (solver.randval(0.0, 1.0) < ctx.mutation_rate)
      value += normal_step(0.0, ctx.mutation_scale * 0.25);
  } else if (ctx.mutation_type == 4) {
    if (solver.randval(0.0, 1.0) < ctx.mutation_rate)
      value = solver.randval(ctx.lower_bound, ctx.upper_bound);
  } else if (ctx.mutation_type == 5) {
    if (solver.randval(0.0, 1.0) < ctx.mutation_rate) {
      const double opposite = ctx.bound_sum - value;
      value =
          0.5 * value + 0.5 * opposite + normal_step(0.0, ctx.mutation_scale * 0.15);
    }
  } else if (ctx.mutation_type == 6) {
    if (solver.randval(0.0, 1.0) < ctx.mutation_rate) {
      const double local_phi = solver.randval(-1.0, 1.0);
      value += ctx.mutation_mix * local_phi * (ctx.bee_neighbor_best[dim] - value);
    }
  }
  return repair_ade_bound(ctx, dim, value);
}
// Implement apply_policy_path_value for this module; retain its input/output contract,
// iteration order and state updates.
double apply_policy_path_value(MultiMet &solver, const AdeCandidateContext &ctx,
                               int dim, double value) {
  (void)solver;
  if (ctx.path_blend <= 0.0)
    return repair_ade_bound(ctx, dim, value);
  double direction = 0.0;
  double noise = 0.0;
  double path_scale = ctx.path_scale;
  if (ctx.path_source == 0 && ctx.path_center) {
    const double recent_mix = ctx.recent_path ? ctx.path_recent_mix : 0.0;
    direction = (1.0 - recent_mix) * ctx.path_center[dim];
    if (ctx.recent_path)
      direction += recent_mix * ctx.recent_path[dim];
  } else if (ctx.path_source == 1)
    direction = ctx.global_best[dim] - ctx.parent[dim];
  else if (ctx.path_source == 2)
    direction = ctx.personal_best[dim] - ctx.parent[dim];
  else if (ctx.path_source == 3)
    direction = ctx.pbest[dim] - ctx.parent[dim];
  else
    direction = ctx.global_best[dim] - ctx.parent[dim];
  value += ctx.path_blend * path_scale * direction + ctx.path_blend * noise;
  return repair_ade_bound(ctx, dim, value);
}
// Implement build_ade_trial_value for this module; retain its input/output contract,
// iteration order and state updates.
double build_ade_trial_value(MultiMet &solver, const AdeCandidateContext &ctx,
                             int dim) {
  double value = build_ade_base_value(ctx, dim);
  value += ade_diff_delta(ctx, dim, value);
  value = mutate_ade_value(solver, ctx, dim, value);
  return apply_policy_path_value(solver, ctx, dim, value);
}
// Implement configure_random_immigrant_path for this module; retain its input/output
// contract, iteration order and state updates.
void configure_random_immigrant_path(MultiMet &solver, double *seri) {
  const int active_limit = max(1, solver.ade_active_size);
  seri[MultiMet::AdeBaseMode] = MultiMet::AdeBaseCurrent;
  seri[MultiMet::AdeBaseIndex] = rand() % active_limit;
  seri[MultiMet::AdeDiffCount] = 1;
  seri[MultiMet::AdeCr] = 1.0;
  seri[MultiMet::AdeMutationType] = 4;
  seri[MultiMet::AdeMutationRate] = 1.0;
  seri[MultiMet::AdeMutationScale] = 0.01;
  seri[MultiMet::AdeMutationMix] = 0.0;
  seri[MultiMet::AdeDiffModeIndex] = MultiMet::AdeDiffAdaptivePairs;
  seri[MultiMet::AdePathBlend] = 0.0;
  for (int term = 0; term < MultiMet::AdeMaxDiffTerms; term++) {
    seri[MultiMet::seri_diff_left_index(term)] = rand() % active_limit;
    seri[MultiMet::seri_diff_right_index(term)] = rand() % active_limit;
    if ((int)seri[MultiMet::seri_diff_left_index(term)] ==
        (int)seri[MultiMet::seri_diff_right_index(term)])
      seri[MultiMet::seri_diff_right_index(term)] =
          ((int)seri[MultiMet::seri_diff_right_index(term)] + 1) % active_limit;
    seri[MultiMet::seri_diff_weight_index(term)] = 0.20;
  }
}
} // namespace
// Implement build_ade_candidate for this module; retain its input/output contract,
// iteration order and state updates.
void MultiMet::build_ade_candidate(double *Seri, int i,
                                   const vector<int> &elite_indices) {
  const AdeCandidateContext ctx = make_ade_context(*this, Seri, i, elite_indices);
  const int forced_dim = rand() % Nvar;
  double *trial_vector = newpop[i];
  const double *parent = pop[i];
  if (Nvar <= 100000) {
    for (int j = 0; j < Nvar; j++)
      trial_vector[j] = (j == forced_dim || randval(0.0, 1.0) <= ctx.crossover_rate)
                            ? build_ade_trial_value(*this, ctx, j)
                            : parent[j];
    return;
  }
  const int crossover_dim =
      min(Nvar, Nvar <= 500000 ? ADE_LARGE_CROSSOVER_DIM : ADE_HUGE_CROSSOVER_DIM);
  int block_begin = 0;
  int block_size = Nvar;
#if ADE_BIPOP_BLOCK_CYCLING
  if (CE_Tnum > 0 && M_Jnum > 0 && M_OPTnum > 0) {
    const int operations = M_Jnum * M_OPTnum;
    const int block = (ade_generation + i) & 3;
    if (block == 0) {
      block_begin = 0;
      block_size = CE_Tnum;
    } else if (block == 1) {
      block_begin = CE_Tnum;
      block_size = CE_Tnum;
    } else if (block == 2) {
      block_begin = 2 * CE_Tnum;
      block_size = operations;
    } else {
      block_begin = 2 * CE_Tnum + operations;
      block_size = operations;
    }
  }
#endif
  block_size = max(1, min(block_size, Nvar - block_begin));
  const int local_forced_dim = block_begin + rand() % block_size;
  trial_vector[local_forced_dim] = build_ade_trial_value(*this, ctx, local_forced_dim);
  const int offset = rand() % block_size;
  vector<int> changed_dims;
  vector<unsigned char> changed_flags;
  changed_dims.reserve(crossover_dim + 1);
  changed_flags.reserve(crossover_dim + 1);
  changed_dims.push_back(local_forced_dim);
  changed_flags.push_back(1);
  for (int step = 0; step < crossover_dim; step++) {
    int j =
        block_begin + (ade_dim_index(block_size, i, step, 83) + offset) % block_size;
#if ADE_PROXY_ALIGNED_DIMENSIONS
    if (step < min(crossover_dim, 96) && CE_Tnum > 0 && M_Jnum > 0) {
      const int group = step & 3;
      const int sample = step >> 2;
      if (group < 2) {
        const int stride = max(1, CE_Tnum / 256);
        const int sample_count = (CE_Tnum + stride - 1) / stride;
        const int local =
            ((ade_generation * 29 + sample * 17 + i * 7) % sample_count) * stride;
        j = (group == 0 ? 0 : CE_Tnum) + min(local, CE_Tnum - 1);
      } else {
        const int operations = M_Jnum * M_OPTnum;
        const int stride = max(1, operations / 512);
        const int sample_count = (operations + stride - 1) / stride;
        const int local =
            ((ade_generation * 31 + sample * 19 + i * 11) % sample_count) * stride;
        const int base = 2 * CE_Tnum + (group == 3 ? operations : 0);
        j = base + min(local, operations - 1);
      }
    }
#endif
    const bool changed = randval(0.0, 1.0) <= ctx.crossover_rate;
    if (changed)
      trial_vector[j] = build_ade_trial_value(*this, ctx, j);
    changed_dims.push_back(j);
    changed_flags.push_back(changed ? 1 : 0);
  }
#if ADE_FACTORY_STRATIFIED_BLOCK
  if (CE_Tnum >= 1000 && M_Jnum == CE_Tnum && M_OPTnum > 0) {
    const int tasks_per_factory = 1000;
    const int factories = CE_Tnum / tasks_per_factory;
    const int local_task = (ade_generation * 37 + i * 101 + 83) % tasks_per_factory;
    const int operation_count = M_Jnum * M_OPTnum;
    for (int factory = 0; factory < factories; ++factory) {
      const int task = factory * tasks_per_factory + local_task;
      const int task_dims[2] = {task, CE_Tnum + task};
      for (int d = 0; d < 2; ++d) {
        const int dim = task_dims[d];
        const bool changed = randval(0.0, 1.0) <= ctx.crossover_rate;
        if (changed)
          trial_vector[dim] = build_ade_trial_value(*this, ctx, dim);
        changed_dims.push_back(dim);
        changed_flags.push_back(changed ? 1 : 0);
      }
      const int operation_base = task * M_OPTnum;
      for (int operation = 0; operation < M_OPTnum; ++operation) {
        const int local_operation = operation_base + operation;
        const int operation_dims[2] = {2 * CE_Tnum + local_operation,
                                       2 * CE_Tnum + operation_count + local_operation};
        for (int d = 0; d < 2; ++d) {
          const int dim = operation_dims[d];
          const bool changed = randval(0.0, 1.0) <= ctx.crossover_rate;
          if (changed)
            trial_vector[dim] = build_ade_trial_value(*this, ctx, dim);
          changed_dims.push_back(dim);
          changed_flags.push_back(changed ? 1 : 0);
        }
      }
    }
  }
#endif
  if ((int)ade_pending_dimensions.size() != Popsize) {
    ade_pending_dimensions.resize(Popsize);
    ade_pending_previous_values.resize(Popsize);
  }
  vector<int> &pending_dims = ade_pending_dimensions[i];
  vector<double> &pending_values = ade_pending_previous_values[i];
  pending_dims.clear();
  pending_values.clear();
  pending_dims.reserve(changed_dims.size());
  pending_values.reserve(changed_dims.size());
  for (int k = 0; k < (int)changed_dims.size(); ++k) {
    if (!changed_flags[k])
      continue;
    pending_dims.push_back(changed_dims[k]);
    pending_values.push_back(parent[changed_dims[k]]);
  }
#if ADE_SPARSE_SUCCESS_ARCHIVE
  if ((int)ade_sparse_archive.size() == Popsize && !ade_sparse_archive[i].empty()) {
    const int source_count = (int)ade_sparse_archive[i].size() + 1;
    const int source_a = rand() % source_count;
    int source_b = rand() % (source_count - 1);
    if (source_b >= source_a)
      ++source_b;
    const double archive_f = clamp_value(std::fabs(ctx.diff_weight[0]), 0.10, 0.90);
    for (int k = 0; k < (int)pending_dims.size(); ++k) {
      const int dim = pending_dims[k];
      double value_a = parent[dim];
      double value_b = parent[dim];
      for (int age = 0; age < max(source_a, source_b); ++age) {
        const AdeSparseArchiveEntry &entry =
            ade_sparse_archive[i][ade_sparse_archive[i].size() - 1 - age];
        for (int p = 0; p < (int)entry.dimensions.size(); ++p) {
          if (entry.dimensions[p] != dim)
            continue;
          if (age < source_a)
            value_a = entry.previous_values[p];
          if (age < source_b)
            value_b = entry.previous_values[p];
          break;
        }
      }
      trial_vector[dim] = repair_ade_bound(
          ctx, dim, trial_vector[dim] + archive_f * (value_a - value_b));
    }
  }
#endif
}
// Implement ADE for this module; retain its input/output contract, iteration order and
// state updates.
void MultiMet::ADE(double Seri[][AdeSeriSize], int p_start, int p_end) {
  if (!normalize_population_range(ade_active_size, p_start, p_end))
    return;
  static vector<int> elite_indices;
  collect_elite_indices(*this, max(1, ade_active_size), elite_indices);
  const int candidate_count = p_end - p_start;
  const int immigrant_count = min(ADE_RANDOM_IMMIGRANTS, max(0, candidate_count - 1));
  for (int i = p_start; i < p_end; i++) {
    if (i >= p_end - immigrant_count)
      configure_random_immigrant_path(*this, Seri[i]);
    build_ade_candidate(Seri[i], i, elite_indices);
  }
}
// Implement EnsureADERuntime for this module; retain its input/output contract,
// iteration order and state updates.
void MultiMet::EnsureADERuntime(double progress, int hyper_state) {
  if ((int)ade_seri_pool.size() != Popsize * AdeSeriSize)
    ade_runtime_ready = false;
  if (ade_runtime_ready)
    return;
  ade_seri_pool.assign(Popsize * AdeSeriSize, 0.0);
  ade_success_flags.assign(Popsize, 1);
  ade_sparse_archive.assign(Popsize, vector<AdeSparseArchiveEntry>());
  ade_pending_dimensions.assign(Popsize, vector<int>());
  ade_pending_previous_values.assign(Popsize, vector<double>());
  for (int i = 0; i < AdeMemorySize; i++) {
    ade_mf1[i] = 0.45;
    ade_mf2[i] = 0.28;
    ade_mcr[i] = 0.88;
  }
  ade_memory_pos = 0;
  ade_stagnant_generations = 0;
  ade_generation = 0;
  ade_last_best = gbest_fit;
  ade_active_size = Popsize;
  ade_policy = default_seri_policy();
  if (ade_path_center != nullptr && ade_recent_path != nullptr)
    for (int i = 0; i < Nvar; i++) {
      ade_path_center[i] = 0.0;
      ade_recent_path[i] = 0.0;
    }
  ade_path_ready = false;
  double (*seri)[AdeSeriSize] =
      reinterpret_cast<double (*)[AdeSeriSize]>(ade_seri_pool.data());
  reset_seri_pool(seri, ade_mf1, ade_mf2, ade_mcr, progress, hyper_state);
  ade_runtime_ready = true;
}
// Implement ADE for this module; retain its input/output contract, iteration order and
// state updates.
void MultiMet::ADE(int gen, int max_gen, int p_start, int p_end) {
  double progress = max_gen > 0 ? (double)gen / (double)max_gen : 1.0;
  progress = clamp_value(progress, 0.0, 1.0);
  int hyper_state = search_state(progress, ade_stagnant_generations);
  EnsureADERuntime(progress, hyper_state);
  ade_generation = gen;
  double (*seri)[AdeSeriSize] =
      reinterpret_cast<double (*)[AdeSeriSize]>(ade_seri_pool.data());
  ADE(seri, p_start, p_end);
}
// Implement FinalizeADEGeneration for this module; retain its input/output contract,
// iteration order and state updates.
void MultiMet::FinalizeADEGeneration(int gen, int max_gen, int p_start, int p_end) {
  double progress = max_gen > 0 ? (double)(gen + 1) / (double)max_gen : 1.0;
  progress = clamp_value(progress, 0.0, 1.0);
  int hyper_state = search_state(progress, ade_stagnant_generations);
  EnsureADERuntime(progress, hyper_state);
  double (*seri)[AdeSeriSize] =
      reinterpret_cast<double (*)[AdeSeriSize]>(ade_seri_pool.data());
  AdeTrialStats stats;
  if ((int)ade_success_flags.size() != Popsize)
    ade_success_flags.assign(Popsize, 1);
  else
    fill(ade_success_flags.begin(), ade_success_flags.end(), 1);
  collect_ade_trial_stats(seri, ade_success_flags.data(), stats, p_start, p_end);
#if ADE_SPARSE_SUCCESS_ARCHIVE
  for (int i = p_start; i < p_end; ++i) {
    if (ade_success_flags[i] || ade_pending_dimensions[i].empty())
      continue;
    AdeSparseArchiveEntry entry;
    entry.dimensions.swap(ade_pending_dimensions[i]);
    entry.previous_values.swap(ade_pending_previous_values[i]);
    vector<AdeSparseArchiveEntry> &archive = ade_sparse_archive[i];
    archive.push_back(std::move(entry));
    if ((int)archive.size() > ADE_SPARSE_ARCHIVE_SIZE)
      archive.erase(archive.begin());
  }
#endif
  update_ade_memory(ade_mf1, ade_mf2, ade_mcr, ade_memory_pos, stats);
  update_seri_policy(hyper_state, stats);
  const bool has_success = stats.success_count > 0;
  share_seri_policy(ade_policy, hyper_state, has_success ? 0.011 : 0.014);
  const double success_ratio = (double)stats.success_count / max(1, p_end - p_start);
  const double keep_success_probability =
      clamp_value(0.52 + 0.25 * progress + 0.25 * success_ratio, 0.45, 0.92);
  const int resample_state = has_success ? hyper_state : HyperStagnation;
  for (int i = p_start; i < p_end; i++) {
    if (!ade_success_flags[i] && randval(0.0, 1.0) < keep_success_probability)
      adapt_successful_seri(seri[i], ade_mf1, ade_mf2, ade_mcr, progress);
    else
      sample_seri(seri[i], ade_mf1, ade_mf2, ade_mcr, progress, resample_state);
  }
  const bool defer_success_commit = p_start == 0 && p_end == Popsize && Popsize <= 8;
  if (defer_success_commit) {
    vector<unsigned char> gbest_updated_sparsely(Popsize, 0);
    for (int i = p_start; i < p_end; i++) {
      if (ade_success_flags[i]) {
        if (Nvar > 100000 && i < (int)ade_pending_dimensions.size() &&
            !ade_pending_dimensions[i].empty()) {
          for (int dim : ade_pending_dimensions[i])
            newpop[i][dim] = pop[i][dim];
        } else {
          copy_candidate(newpop[i], pop[i], Nvar);
        }
#if ADE_SPARSE_COMMIT
      } else if (Nvar > 100000 && i < (int)ade_pending_dimensions.size() &&
                 !ade_pending_dimensions[i].empty()) {
        const double old_pop_fit = pop_fit[i];
        const bool ibest_matches_parent = std::fabs(ibest_fit[i] - old_pop_fit) <=
                                          1e-12 * (1.0 + std::fabs(old_pop_fit));
        const bool gbest_matches_parent = std::fabs(gbest_fit - old_pop_fit) <=
                                          1e-12 * (1.0 + std::fabs(old_pop_fit));
        for (int dim : ade_pending_dimensions[i])
          pop[i][dim] = newpop[i][dim];
        pop_fit[i] = newpop_fit[i];
        if (newpop_fit[i] < ibest_fit[i]) {
          if (ibest_matches_parent) {
            for (int dim : ade_pending_dimensions[i])
              ibest[i][dim] = newpop[i][dim];
          } else {
            copy_candidate(ibest[i], newpop[i], Nvar);
          }
          ibest_fit[i] = newpop_fit[i];
        }
        if (newpop_fit[i] < gbest_fit && gbest_matches_parent) {
          for (int dim : ade_pending_dimensions[i])
            gbest[dim] = newpop[i][dim];
          gbest_fit = newpop_fit[i];
          gbest_updated_sparsely[i] = 1;
        }
#endif
      }
#if ADE_SPARSE_COMMIT
      newpop_fit[i] = pop_fit[i];
#else
      newpop_fit[i] = ade_success_flags[i] ? pop_fit[i] : newpop_fit[i];
#endif
      if (i < (int)ade_pending_dimensions.size()) {
        ade_pending_dimensions[i].clear();
        ade_pending_previous_values[i].clear();
      }
    }
    int best_index = p_start;
    for (int i = p_start + 1; i < p_end; i++)
      if (newpop_fit[i] < newpop_fit[best_index])
        best_index = i;
    if (!gbest_updated_sparsely[best_index] && newpop_fit[best_index] < gbest_fit) {
      copy_candidate(gbest, newpop[best_index], Nvar);
      gbest_fit = newpop_fit[best_index];
    }
  } else {
    pop_better_update(p_start, p_end);
    worst_and_best();
    copy_candidate(gbest, pop[cur_best], Nvar);
    gbest_fit = pop_fit[cur_best];
  }
  update_shade_population_size(progress, ade_stagnant_generations, stats);
  if (gbest_fit < ade_last_best) {
    ade_last_best = gbest_fit;
    ade_stagnant_generations = 0;
  } else {
    ade_stagnant_generations++;
  }
  if (ade_stagnant_generations > 0 && ade_stagnant_generations % 80 == 0)
    reset_seri_pool(seri, ade_mf1, ade_mf2, ade_mcr, progress, HyperStagnation);
  if (!defer_success_commit) {
    for (int i = p_start; i < p_end; i++) {
      if (ade_success_flags[i])
        copy_candidate(newpop[i], pop[i], Nvar);
      newpop_fit[i] = pop_fit[i];
    }
  }
}
