// Original CED feature/encoding helpers retained by the selected source closure.
// Publication cleanup only; executable semantics are checked against the frozen source.

#ifndef CED_PROBLEM_GUIDANCE_H
#define CED_PROBLEM_GUIDANCE_H

#include "../../common/ced/Problems.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <vector>

namespace ced_guidance {
// Exactly match the existing UnitIndex decoder, including its last bin.
// Implement decode for this module; retain its input/output contract, iteration order
// and state updates.
inline int decode(double key, int count) {
  if (!std::isfinite(key))
    key = 0.5;
  return count <= 1 ? 0
                    : static_cast<int>(std::max(0.0, std::min(1.0, key)) * (count - 1));
}
// Implement encode for this module; retain its input/output contract, iteration order
// and state updates.
inline double encode(int index, int count) {
  assert(count > 0 && index >= 0 && index < count);
  if (count == 1)
    return 0.0;
  return index == count - 1 ? 1.0 : (index + 0.5) / (count - 1);
}

// All scores use a frozen snapshot of the current candidate. Changes to other
// coordinates are not silently incorporated into the reference calculation.
template <class Solver> class Reference {
  Solver &s;
  const double *x;
  int rule, tasks, operations, sequence_base, device_base;
  std::vector<int> device, cloud_count, edge_count, node;
  std::vector<unsigned char> on_edge;
  std::vector<double> device_work, remaining, chosen_b, chosen_z;
  int least_cloud = 0;
  double max_remaining = 0.0;

  // Implement choose_compute for this module; retain its input/output contract,
  // iteration order and state updates.
  void choose_compute(int task) {
    if (chosen_b[task] >= 0.0)
      return;
    const auto &property = s.CETask_Property[task];
    const auto &edges = property.AvailEdgeServerList;
    assert(!edges.empty());
    const int job = task % s.M_Jnum;
    double cloud_comm = 0.0;
    std::vector<double> edge_comm(edges.size(), 0.0);
    for (int j = 0; j < s.M_OPTnum; ++j) {
      const int d = device[job * s.M_OPTnum + j];
      double best_rate = 0.0;
      for (size_t e = 0; e < edges.size(); ++e) {
        const double rate = CED_GuidanceLinkRate(s.EtoD_Distance, edges[e], d);
        best_rate = std::max(best_rate, rate);
        edge_comm[e] =
            std::max(edge_comm[e],
                     CED_GuidanceTransferTime(property.Communication, rate, false));
      }
      // Cloud access uses the best eligible access edge, followed by the
      // same backhaul rate reduction as the scheduling model.
      cloud_comm = std::max(cloud_comm, CED_GuidanceTransferTime(property.Communication,
                                                                 best_rate, true));
    }
    auto cost = [&](bool edge, int n, double communication) {
      int count = (edge ? edge_count[n] : cloud_count[n]);
      if (on_edge[task] == edge && node[task] == n)
        --count;
      return communication +
             CED_GuidanceComputeTime(property.Computation, count + 1, edge);
    };
    // Start with the existing decision: ties preserve the current key.
    bool best_edge = on_edge[task];
    int best_index = best_edge ? decode(x[tasks + task], edges.size()) : node[task];
    double best =
        cost(best_edge, node[task], best_edge ? edge_comm[best_index] : cloud_comm);
    const double cloud_score = cost(false, least_cloud, cloud_comm);
    if (cloud_score < best) {
      best = cloud_score;
      best_edge = false;
      best_index = least_cloud;
    }
    for (size_t e = 0; e < edges.size(); ++e) {
      const double score = cost(true, edges[e], edge_comm[e]);
      if (score < best) {
        best = score;
        best_edge = true;
        best_index = static_cast<int>(e);
      }
    }
    const int chosen_node = best_edge ? edges[best_index] : best_index;
    if (best_edge == static_cast<bool>(on_edge[task]) && chosen_node == node[task]) {
      chosen_b[task] = x[task];
      chosen_z[task] = x[tasks + task];
    } else {
      chosen_b[task] = best_edge ? 1.0 : 0.0;
      chosen_z[task] = encode(best_index, best_edge ? edges.size() : s.Cnum);
    }
  }

public:
  Reference(Solver &solver, const double *current, int selected_rule)
      : s(solver), x(current), rule(selected_rule), tasks(s.CE_Tnum),
        operations(s.M_Jnum * s.M_OPTnum), sequence_base(2 * tasks),
        device_base(sequence_base + operations) {
    if (rule == 0)
      return;
    if (rule == 2) {
      remaining.resize(operations);
      for (int job = 0; job < s.M_Jnum; ++job) {
        double sum = 0.0;
        for (int j = s.M_OPTnum - 1; j >= 0; --j) {
          const int op = job * s.M_OPTnum + j;
          sum += s.MTask_Time[op];
          remaining[op] = sum;
          max_remaining = std::max(max_remaining, sum);
        }
      }
      return;
    }
    device.resize(operations);
    if (rule == 1)
      device_work.assign(s.Dnum, 0.0);
    for (int op = 0; op < operations; ++op) {
      const auto &eligible = s.AvailDeviceList[op];
      assert(!eligible.empty());
      device[op] = eligible[decode(x[device_base + op], eligible.size())];
      if (rule == 1)
        device_work[device[op]] += s.MTask_Time[op];
    }
    if (rule != 3)
      return;
    cloud_count.assign(s.Cnum, 0);
    edge_count.assign(s.Enum, 0);
    node.resize(tasks);
    on_edge.resize(tasks);
    chosen_b.assign(tasks, -1.0);
    chosen_z.resize(tasks);
    for (int task = 0; task < tasks; ++task) {
      on_edge[task] = x[task] > 0.5;
      if (on_edge[task]) {
        const auto &eligible = s.CETask_Property[task].AvailEdgeServerList;
        assert(!eligible.empty());
        node[task] = eligible[decode(x[tasks + task], eligible.size())];
        ++edge_count[node[task]];
      } else {
        node[task] = decode(x[tasks + task], s.Cnum);
        ++cloud_count[node[task]];
      }
    }
    least_cloud = static_cast<int>(
        std::min_element(cloud_count.begin(), cloud_count.end()) - cloud_count.begin());
  }

  // Implement target for this module; retain its input/output contract, iteration order
  // and state updates.
  double target(int dim) {
    if (rule == 1 && dim >= device_base) {
      const int op = dim - device_base;
      const int stage = op % s.M_OPTnum;
      const auto &eligible = s.AvailDeviceList[op];
      int best = decode(x[dim], eligible.size());
      auto score = [&](int d) {
        double value = device_work[d] + s.MTask_Time[op];
        if (d == device[op])
          value -= s.MTask_Time[op];
        if (stage > 0)
          value += CED_GuidanceTransportTime(s.DtoD_Distance, device[op - 1], d);
        if (stage + 1 < s.M_OPTnum)
          value += CED_GuidanceTransportTime(s.DtoD_Distance, d, device[op + 1]);
        return value;
      };
      double best_score = score(eligible[best]);
      for (size_t k = 0; k < eligible.size(); ++k) {
        const double value = score(eligible[k]);
        if (value < best_score) {
          best_score = value;
          best = static_cast<int>(k);
        }
      }
      return eligible[best] == device[op] ? x[dim] : encode(best, eligible.size());
    }
    if (rule == 2 && dim >= sequence_base && dim < device_base) {
      return max_remaining > 0.0 ? 1.0 - remaining[dim - sequence_base] / max_remaining
                                 : x[dim];
    }
    if (rule == 3 && dim < sequence_base) {
      const int task = dim % tasks;
      choose_compute(task);
      return dim < tasks ? chosen_b[task] : chosen_z[task];
    }
    return x[dim];
  }
};
} // namespace ced_guidance
#endif
