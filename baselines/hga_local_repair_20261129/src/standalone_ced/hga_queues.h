// HGA queue operators: splice, deduplicate, restore missing eligible operations and
// mutate machine queues. Publication cleanup only; executable semantics are checked
// against the frozen source.

#pragma once
#include <algorithm>
#include <numeric>
#include <random>
#include <stdexcept>
#include <vector>

namespace hga_queue {
using Queues = std::vector<std::vector<int>>;
struct Model {
  // Stable machine/operation ordering is part of the CED adapter specification.
  std::vector<std::vector<int>> machines, operations, eligible;
  std::vector<int> machine_group;
};
struct Counts {
  long long splices = 0, removed = 0, inserted = 0, mutated = 0, order_pairs = 0,
            order_violations = 0;
};
// Implement repair for this module; retain its input/output contract, iteration order
// and state updates.
inline void repair(Queues &q, const Model &m, int group,
                   std::vector<unsigned char> &seen, Counts &counts) {
  for (int job : m.operations.at(group))
    seen.at(job) = 0;
  for (int machine : m.machines.at(group)) {
    auto &jobs = q.at(machine);
    size_t write = 0;
    for (int job : jobs) {
      if (seen.at(job)) {
        ++counts.removed;
        continue;
      }
      seen[job] = 1;
      jobs[write++] = job;
    }
    jobs.resize(write);
  }
  for (int job : m.operations.at(group))
    if (!seen[job]) {
      int best = -1;
      for (int machine : m.eligible.at(job)) {
        if (m.machine_group.at(machine) != group)
          continue;
        if (best < 0 || q[machine].size() < q[best].size())
          best = machine;
      }
      if (best < 0)
        throw std::runtime_error("No eligible machine for missing token");
      q[best].push_back(job);
      seen[job] = 1;
      ++counts.inserted;
    }
}
// Author ox_crossover call path: queue-tail splice, then group repair after
// EACH selected machine. Repair is not deferred across multiple splices.
// Implement crossover for this module; retain its input/output contract, iteration
// order and state updates.
inline Queues crossover(const Queues &p1, const Queues &p2, const Model &m,
                        std::mt19937_64 &rng, Counts &counts) {
  Queues child = p1;
  std::vector<int> valid;
  for (size_t i = 0; i < p1.size(); ++i)
    if (p1[i].size() >= 2 && p2.at(i).size() >= 2)
      valid.push_back(int(i));
  if (valid.empty())
    return child;
  std::shuffle(valid.begin(), valid.end(), rng);
  int number = 1 + int(rng() % std::max(size_t(1), valid.size() - 1));
  std::vector<unsigned char> seen(m.eligible.size(), 0);
  for (int k = 0; k < number; ++k) {
    int machine = valid[k];
    size_t cut = 1 + rng() % (p1[machine].size() - 1);
    auto &jobs = child[machine];
    jobs.resize(std::min(cut, jobs.size()));
    if (cut < p2[machine].size())
      jobs.insert(jobs.end(), p2[machine].begin() + cut, p2[machine].end());
    ++counts.splices;
    repair(child, m, m.machine_group.at(machine), seen, counts);
  }
  return child;
}
// Implement mutate for this module; retain its input/output contract, iteration order
// and state updates.
inline void mutate(Queues &q, std::mt19937_64 &rng, Counts &counts) {
  if (q.empty())
    return;
  std::vector<int> machines(q.size());
  std::iota(machines.begin(), machines.end(), 0);
  std::shuffle(machines.begin(), machines.end(), rng);
  int number = 1 + int(rng() % machines.size());
  for (int k = 0; k < number; ++k) {
    auto &jobs = q[machines[k]];
    int kind = int(rng() % 4);
    if (jobs.size() < 2)
      continue;
    ++counts.mutated;
    if (kind == 0) {
      std::shuffle(jobs.begin(), jobs.end(), rng);
      continue;
    }
    size_t a = rng() % jobs.size(), b = rng() % (jobs.size() - 1);
    if (b >= a)
      ++b;
    if (kind == 1) {
      std::swap(jobs[a], jobs[b]);
      continue;
    }
    if (a > b)
      std::swap(a, b);
    if (kind == 2)
      std::reverse(jobs.begin() + a, jobs.begin() + b + 1);
    else
      std::shuffle(jobs.begin() + a, jobs.begin() + b + 1, rng);
  }
}
} // namespace hga_queue
