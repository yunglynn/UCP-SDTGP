// Scoring encoder: selected high-score resource rules and normalized ordering keys; no
// operation-time simulation.
#pragma once
#include <queue>
#include <set>
// All scores are raw. Equal priorities use the lowest stable resource/operation ID.
// Encode the chosen manufacturing slot using the unchanged count-minus-one device decoder.
inline double device_decision_slot(int i, int count) {
  return count <= 1 ? 0. : i == count - 1 ? 1. : (i + .5) / (count - 1);
}
// Encode the chosen compute-resource index so the common DECODER=2 recovers the same actual resource.
inline double compute_decision_slot(int i, int count) {
  return count <= 1 ? 0. : (i + .5) / count;
}
// Score the original eligible resources and operations, preserve stable ties, and construct the tested CED keys.
static void build_resource_scored(const Tree &resource, const Tree &task,
                                  sc::CedProblem &p, std::vector<double> &x,
                                  int /*generation*/) {
  const int T = p.task_count(), O = p.operation_count(), K = p.operations_per_job();
  const int C = sc::kCloudCount, E = sc::kEdgeCount, D = sc::kDeviceCount;
  double zeros[kVmTerminals] = {};
  PreparedTree route(resource, kVmTerminals, std::vector<bool>(kVmTerminals, false),
                     zeros);
  PreparedTree sequence(task, kTaskTerminals, std::vector<bool>(kTaskTerminals, false),
                        zeros);
  // Identical cloud candidates at equal assigned counts have identical terminals.
  // Evaluate one representative per count; the smallest ID wins an exact tie.
  std::map<int, std::set<int>> buckets;
  for (int c = 0; c < C; ++c)
    buckets[0].insert(c);
  std::vector<int> edge_load(E);
  for (int i = 0; i < T; ++i) {
    double best = -INFINITY;
    int id = -1, pos = -1, load = -1;
    bool edge = false;
    auto test = [&](int rid, int slot, bool isedge, int jobs) {
      const double work = p.task_computation(i), speed = isedge ? 2.2 : 3.7,
                   capacity = isedge ? 6. : 20.;
      double f[] = {work,
                    p.task_communication(i),
                    double(p.task_relation_count(i)),
                    double(jobs),
                    work / speed,
                    capacity,
                    speed,
                    double(isedge),
                    jobs / capacity,
                    work / speed * (1. + jobs / capacity),
                    1.};
      double v = route.evaluate(f);
      if (v > best || (v == best && rid < id)) {
        best = v;
        id = rid;
        pos = slot;
        edge = isedge;
        load = jobs;
      }
    };
    for (const auto &b : buckets)
      test(*b.second.begin(), *b.second.begin(), false, b.first);
    int n = p.task_edge_choice_count(i);
    for (int j = 0; j < n; ++j) {
      int e = p.edge_at(i, j);
      test(C + e, j, true, edge_load[e]);
    }
    x[i] = edge;
    x[T + i] = compute_decision_slot(pos, edge ? n : C);
    if (edge)
      ++edge_load[id - C];
    else {
      auto it = buckets.find(load);
      it->second.erase(id);
      if (it->second.empty())
        buckets.erase(it);
      buckets[load + 1].insert(id);
    }
  }
  // Select eligible devices stage by stage using raw rule scores.
  // No operation start/end, machine availability or job-completion simulation.
  std::vector<int> previous(T, -1), assigned_count(D);
  double lo = INFINITY, hi = -INFINITY;
  for (int stage = 0; stage < K; ++stage)
    for (int j = 0; j < T; ++j) {
      int op = j * K + stage, n = p.operation_device_choice_count(op), slot = -1,
          m = -1;
      double dur = p.operation_time(op), best = -INFINITY, travel = 0.;
      for (int k = 0; k < n; ++k) {
        int c = p.device_at(op, k);
        double tr = p.transport(previous[j], c);
        double f[] = {dur,
                      double(n),
                      double(K - stage),
                      double(assigned_count[c]),
                      dur + tr,
                      1.,
                      1.,
                      0.,
                      0.,
                      dur + tr,
                      1.};
        double v = route.evaluate(f);
        if (v > best || (v == best && c < m)) {
          best = v;
          slot = k;
          m = c;
          travel = tr;
        }
      }
      if (slot < 0)
        throw std::logic_error("no eligible device");
      x[2 * T + O + op] = device_decision_slot(slot, n);
      previous[j] = m;
      ++assigned_count[m];
      double rem = 0;
      for (int h = stage; h < K; ++h)
        rem += p.operation_time(j * K + h);
      double f[] = {dur, rem, double(K - stage), double(n), 0., travel, 1.};
      double score = sequence.evaluate(f);
      if (!std::isfinite(score))
        throw std::logic_error("nonfinite priority");
      x[2 * T + op] = score;
      lo = std::min(lo, score);
      hi = std::max(hi, score);
    }
  for (int op = 0; op < O; ++op) {
    double &key = x[2 * T + op];
    key = hi > lo ? (key - lo) / (hi - lo) : 0.;
    if (!(key >= 0. && key <= 1.))
      throw std::logic_error("invalid normalized priority");
  }
}
