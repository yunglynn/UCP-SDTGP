// Selected solver support. Preserve the tested state layout, random streams, evaluation
// order and numerical conventions. Publication cleanup only; executable semantics are
// checked against the frozen source.

#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <vector>

// User-selected fixed-CED adaptation, NOT the agricultural task-volume model.
// All statistics below are READ from an already exactly decoded schedule.
namespace amtsa_ced {
// Implement unit for this module; retain its input/output contract, iteration order and
// state updates.
inline double unit(double x) {
  return std::isfinite(x) ? std::clamp(x, 0., 1.) : .5;
}
// Implement bucket for this module; retain its input/output contract, iteration order
// and state updates.
inline unsigned bucket(double x) {
  return static_cast<unsigned>(unit(x) * 65535.);
}
// Implement index for this module; retain its input/output contract, iteration order
// and state updates.
inline int index(double x, int n) {
  return n <= 1 ? 0 : std::min(n - 1, static_cast<int>(unit(x) * (n - 1)));
}
// Implement key for this module; retain its input/output contract, iteration order and
// state updates.
inline double key(int slot, int n) {
  return n <= 1 ? 0. : (slot == n - 1 ? 1. : (slot + .5) / (n - 1));
}
struct Operation {
  int gene, logical;
  double duration, start, end, ready;
};
struct Observation {
  int device = -1;
  double anchor_objective = 0, last_finish = 0;
  std::vector<double> busy, finish;
  std::vector<Operation> queue;
};
// Implement order for this module; retain its input/output contract, iteration order
// and state updates.
inline std::vector<int> order(const std::vector<double> &x, int t, int n) {
  std::array<int, 65536> count{}, offset{};
  for (int i = 0; i < n; ++i)
    ++count[bucket(x[2 * t + i])];
  for (int b = 1; b < 65536; ++b)
    offset[b] = offset[b - 1] + count[b - 1];
  std::vector<int> result(n);
  for (int i = 0; i < n; ++i)
    result[offset[bucket(x[2 * t + i])]++] = i;
  return result;
}
template <class Problem>
// Implement observe for this module; retain its input/output contract, iteration order
// and state updates.
Observation observe(const Problem &p, const std::vector<double> &x, double objective) {
  const int t = p.task_count(), n = p.operation_count(), m = p.operations_per_job();
  Observation obs;
  obs.anchor_objective = objective;
  obs.busy.assign(p.device_count(), 0.);
  obs.finish.assign(p.device_count(), 0.);
  auto sorted = order(x, t, n);
  std::vector<int> occurrence(t);
  // Mirror the FROZEN decoder exactly: a sorted gene selects its device;
  // the job occurrence count determines the logical operation's time entry.
  // Do not silently assume gene==logical or repair that existing convention.
  for (int gene : sorted) {
    int job = gene / m, logical = job * m + occurrence[job]++;
    const auto &eligible = p.operation_devices(gene);
    int device = eligible.at(index(x[2 * t + n + gene], eligible.size()));
    obs.busy[device] += p.operation_time(logical);
    obs.finish[device] = std::max(obs.finish[device], p.decoded_operation_end(logical));
  }
  for (int device = 0; device < p.device_count(); ++device)
    if (obs.device < 0 || obs.finish[device] > obs.finish[obs.device] ||
        (obs.finish[device] == obs.finish[obs.device] &&
         obs.busy[device] > obs.busy[obs.device]))
      obs.device = device;
  obs.last_finish = obs.finish.at(obs.device);
  std::fill(occurrence.begin(), occurrence.end(), 0);
  for (int gene : sorted) {
    int job = gene / m, logical = job * m + occurrence[job]++;
    const auto &eligible = p.operation_devices(gene);
    int device = eligible.at(index(x[2 * t + n + gene], eligible.size()));
    if (device == obs.device)
      obs.queue.push_back({gene, logical, p.operation_time(logical),
                           p.decoded_operation_start(logical),
                           p.decoded_operation_end(logical),
                           logical % m ? p.decoded_operation_end(logical - 1) : 0.});
  }
  return obs;
}

// Partition a bottleneck device's WHOLE operations across eligible devices.
// Busy-time balancing proposes a candidate, not a predicted CED fitness.
// The complete candidate is subsequently judged by ONE true CED evaluation.
template <class Problem>
// Implement spatial for this module; retain its input/output contract, iteration order
// and state updates.
int spatial(std::vector<double> &child, const Problem &p, const Observation &obs) {
  std::vector<double> load = obs.busy;
  std::vector<Operation> operations = obs.queue;
  std::stable_sort(
      operations.begin(), operations.end(),
      [](const Operation &a, const Operation &b) { return a.duration > b.duration; });
  int changed = 0, base = 2 * p.task_count() + p.operation_count();
  for (const Operation &op : operations) {
    const auto &eligible = p.operation_devices(op.gene);
    int best = -1;
    for (int slot = 0; slot < static_cast<int>(eligible.size()); ++slot) {
      int device = eligible[slot];
      if (device == obs.device)
        continue;
      if (best < 0 || load[device] < load[eligible[best]] ||
          (load[device] == load[eligible[best]] && device < eligible[best]))
        best = slot;
    }
    if (best < 0)
      continue;
    int target = eligible[best];
    double before = std::max(load[obs.device], load[target]);
    double after = std::max(std::max(0., load[obs.device] - op.duration),
                            load[target] + op.duration);
    if (after >= before)
      continue;
    child[base + op.gene] = key(best, eligible.size());
    load[obs.device] = std::max(0., load[obs.device] - op.duration);
    load[target] += op.duration;
    ++changed;
  }
  return changed;
}

// Reuse existing priority slots, so unrelated genes and the decoder's16-bit
// quantization remain untouched. Tied buckets may prevent an exact reorder;
// report effective bucket changes instead of assuming arbitrary permutations.
template <class Problem>
// Implement temporal for this module; retain its input/output contract, iteration order
// and state updates.
int temporal(std::vector<double> &child, const Problem &p, const Observation &obs) {
  std::vector<Operation> sequence = obs.queue;
  std::stable_sort(sequence.begin(), sequence.end(),
                   [](const Operation &a, const Operation &b) {
                     if (a.ready != b.ready)
                       return a.ready < b.ready;
                     if (a.duration != b.duration)
                       return a.duration < b.duration;
                     return a.gene < b.gene;
                   });
  int base = 2 * p.task_count(), changed = 0;
  std::vector<double> slots;
  slots.reserve(sequence.size());
  for (const Operation &op : obs.queue)
    slots.push_back(child[base + op.gene]);
  std::sort(slots.begin(), slots.end());
  for (size_t i = 0; i < sequence.size(); ++i) {
    int at = base + sequence[i].gene;
    changed += bucket(child[at]) != bucket(slots[i]);
    child[at] = slots[i];
  }
  return changed;
}
} // namespace amtsa_ced
