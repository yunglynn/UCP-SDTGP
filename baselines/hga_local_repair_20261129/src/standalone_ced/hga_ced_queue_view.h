// Build factory/capability repair domains and convert between queues and the unchanged
// CED bucket-key representation. Publication cleanup only; executable semantics are
// checked against the frozen source.

#pragma once
#include "hga_queues.h"
#include <cmath>
#include <cstdint>
#include <cstring>

namespace hga_queue {
// Data-defined repair domains: factory and operation capability stage.
// These constants come from the unchanged regional benchmark generator.
// No connectivity inference or extra scheduling heuristic is introduced.
// Implement model for this module; retain its input/output contract, iteration order
// and state updates.
template <class Problem> Model model(const Problem &p) {
  Model m;
  const int n = p.operation_count(), d = p.device_count();
  const int tasks = p.task_count(), stages = p.operations_per_job();
  if (tasks % 1000 || stages != 5 || d != (tasks / 1000) * 64 || n != tasks * stages)
    throw std::runtime_error("Factory-stage metadata does not match fixed benchmark");
  const int groups = (tasks / 1000) * stages;
  m.machines.resize(groups);
  m.operations.resize(groups);
  m.machine_group.resize(d);
  m.eligible.resize(n);
  for (int device = 0; device < d; ++device) {
    int g = (device / 64) * stages + (device % 64) % stages;
    m.machine_group[device] = g;
    m.machines[g].push_back(device);
  }
  for (int token = 0; token < n; ++token) {
    int g = (token / (1000 * stages)) * stages + token % stages;
    m.operations[g].push_back(token);
    int k = p.operation_device_choice_count(token);
    if (k <= 0)
      throw std::runtime_error("Empty eligibility");
    for (int j = 0; j < k; ++j) {
      int device = p.operation_device_choice(token, j);
      if (device < 0 || device >= d || m.machine_group[device] != g)
        throw std::runtime_error("Eligibility crosses declared factory/stage domain");
      m.eligible[token].push_back(device);
    }
  }
  return m;
}
// Implement slot for this module; retain its input/output contract, iteration order and
// state updates.
inline int slot(double v, int n) {
  if (n <= 1)
    return 0;
  if (!std::isfinite(v))
    v = .5;
  return std::min(n - 1, std::max(0, int(std::min(1., std::max(0., v)) * (n - 1))));
}
// Implement bucket for this module; retain its input/output contract, iteration order
// and state updates.
inline unsigned bucket(double v) {
  if (!std::isfinite(v))
    v = .5;
  return static_cast<unsigned>(std::min(1., std::max(0., v)) * 65535.);
}
// EXACT frozen CED ordering: stable bucket number, then original token ID.
// Implement order for this module; retain its input/output contract, iteration order
// and state updates.
inline std::vector<int> order(const double *keys, int n) {
  std::vector<int> a(n);
  std::vector<size_t> count(65536), offset(65536);
  for (int i = 0; i < n; ++i)
    ++count[bucket(keys[i])];
  for (int i = 1; i < 65536; ++i)
    offset[i] = offset[i - 1] + count[i - 1];
  for (int i = 0; i < n; ++i)
    a[offset[bucket(keys[i])]++] = i;
  return a;
}
// Implement view for this module; retain its input/output contract, iteration order and
// state updates.
inline Queues view(const double *x, int tasks, const Model &m,
                   std::vector<int> *order_out = nullptr) {
  int n = int(m.eligible.size());
  Queues q(m.machine_group.size());
  auto sorted = order(x + 2 * tasks, n);
  for (int i : sorted) {
    int device = m.eligible[i][slot(x[2 * tasks + n + i], int(m.eligible[i].size()))];
    q[device].push_back(i);
  }
  if (order_out)
    *order_out = std::move(sorted);
  return q;
}
// Representation conversion only: serialize existing device keys in ascending
// device ID, preserving each queue's order. No parent priority, heap merge,
// scheduling rule or completion-time estimate is used. This ordering is an
// explicit adapter convention, NOT an original-paper search mechanism.
// Implement write for this module; retain its input/output contract, iteration order
// and state updates.
inline void write(std::vector<double> &x, int tasks, const Model &m, const Queues &q,
                  Counts *stats = nullptr) {
  const int n = int(m.eligible.size());
  std::vector<unsigned char> seen(n, 0);
  int k = 0;
  for (size_t d = 0; d < q.size(); ++d)
    for (int token : q[d]) {
      if (seen.at(token))
        throw std::runtime_error("Duplicate queue token");
      seen[token] = 1;
      const auto &e = m.eligible[token];
      auto it = std::find(e.begin(), e.end(), int(d));
      if (it == e.end())
        throw std::runtime_error("Ineligible queue token");
      x[2 * tasks + token] = (k++ + .5) / n;
      if (e[slot(x[2 * tasks + n + token], int(e.size()))] != int(d))
        x[2 * tasks + n + token] =
            (e.size() == 1
                 ? 0.
                 : (std::distance(e.begin(), it) == int(e.size()) - 1
                        ? 1.
                        : (std::distance(e.begin(), it) + .5) / (e.size() - 1)));
    }
  if (k != n)
    throw std::runtime_error("Missing queue token");
  if (stats)
    for (const auto &jobs : q)
      for (size_t i = 1; i < jobs.size(); ++i) {
        int a = jobs[i - 1], b = jobs[i];
        ++stats->order_pairs;
        auto ba = bucket(x[2 * tasks + a]), bb = bucket(x[2 * tasks + b]);
        if (ba > bb || (ba == bb && a > b))
          ++stats->order_violations;
      }
}
} // namespace hga_queue
