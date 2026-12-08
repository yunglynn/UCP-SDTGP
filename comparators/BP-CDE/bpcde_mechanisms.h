// Selected solver support. Preserve the tested state layout, random streams, evaluation
// order and numerical conventions. Publication cleanup only; executable semantics are
// checked against the frozen source.

#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <random>
#include <stdexcept>
#include <vector>
namespace bpcde {
constexpr int NP = 8, HALF = 4;
constexpr double CR = .9, KCOV = .001, KDIV = .1;
using Vec = std::vector<double>;
struct Individual {
  Vec x;
  double f;
};
using Pop = std::array<Individual, NP>;
// Implement less for this module; retain its input/output contract, iteration order and
// state updates.
inline bool less(const Individual &a, const Individual &b) {
  return a.f < b.f;
}
// Implement compose for this module; retain its input/output contract, iteration order
// and state updates.
inline void compose(Vec &out, const Vec &background, const std::vector<int> &active,
                    const Vec &slice) {
  if (active.size() != slice.size())
    throw std::invalid_argument("Context/slice dimension mismatch");
  out = background;
  for (size_t j = 0; j < active.size(); ++j)
    out.at(active[j]) = slice[j];
}
// Implement commit for this module; retain its input/output contract, iteration order
// and state updates.
inline void commit(double *row, const std::vector<int> &active, const Vec &slice) {
  if (active.size() != slice.size())
    throw std::invalid_argument("Commit dimension mismatch");
  for (size_t j = 0; j < active.size(); ++j)
    row[active[j]] = slice[j];
}
// Implement replace_best_only for this module; retain its input/output contract,
// iteration order and state updates.
inline int replace_best_only(Pop &p, const Individual &best) {
  const int slot = int(std::min_element(p.begin(), p.end(), less) - p.begin());
  if (less(best, p[slot]))
    p[slot] = best;
  return slot;
}

// Implement repair for this module; retain its input/output contract, iteration order
// and state updates.
inline double repair(double v) {
  v = std::fmod(v, 2.);
  if (v < 0)
    v += 2;
  return v <= 1 ? v : 2 - v;
}
// Implement converged for this module; retain its input/output contract, iteration
// order and state updates.
inline bool converged(const Pop &p, int lo, int hi) {
  for (size_t d = 0; d < p[0].x.size(); ++d) {
    double a = p[lo].x[d], b = a;
    for (int i = lo + 1; i < hi; ++i) {
      a = std::min(a, p[i].x[d]);
      b = std::max(b, p[i].x[d]);
    }
    if (b - a > KCOV)
      return false;
  }
  return true;
}
// Implement needs_restart for this module; retain its input/output contract, iteration
// order and state updates.
inline bool needs_restart(const Pop &p) {
  double sum = 0;
  for (size_t d = 0; d < p[0].x.size(); ++d) {
    double mean = 0, ss = 0;
    for (int i = HALF; i < NP; ++i)
      mean += p[i].x[d] / HALF;
    for (int i = HALF; i < NP; ++i)
      ss += std::pow(p[i].x[d] - mean, 2);
    sum += std::sqrt(ss / HALF);
  }
  return sum <= KDIV * .6 * p[0].x.size(); // Equation7, full subproblem, unit bounds.
}
// Implement select for this module; retain its input/output contract, iteration order
// and state updates.
inline Pop select(const Pop &parent, const Pop &trial,
                  const std::array<bool, NP> &valid) {
  Pop next = parent;
  for (int i = 0; i < HALF; ++i) {
    Individual best = parent[i];
    if (valid[i] && less(trial[i], best))
      best = trial[i];
    if (less(parent[i + HALF], best))
      best = parent[i + HALF];
    if (valid[i + HALF] && less(trial[i + HALF], best))
      best = trial[i + HALF];
    next[i] = best; // Algorithm4: cross-population FOUR-way local selection.
    if (valid[i + HALF] && less(trial[i + HALF], parent[i + HALF]))
      next[i + HALF] = trial[i + HALF];
  }
  return next;
}
// Implement mutate for this module; retain its input/output contract, iteration order
// and state updates.
inline Vec mutate(const Pop &p, int i, std::mt19937_64 &rng, int &which) {
  std::uniform_real_distribution<double> u(0, 1);
  std::normal_distribution<double> normalF(
      .5, .05); // TableI: second parameter interpreted as stddev.
  const double F = normalF(rng);
  const bool first = u(rng) < .5;
  const int lo = i < HALF ? 0 : HALF;
  std::array<int, 3> donor{};
  int k = 0;
  while (k < 3) {
    int v = lo + int(rng() % HALF);
    if (v == i || std::find(donor.begin(), donor.begin() + k, v) != donor.begin() + k)
      continue;
    donor[k++] = v;
  }
  int best = int(std::min_element(p.begin(), p.end(), less) - p.begin());
  which = (i < HALF ? 0 : 2) + (first ? 0 : 1);
  const int forced = int(rng() % p[i].x.size());
  Vec child = p[i].x;
  for (size_t j = 0; j < child.size(); ++j) {
    if (u(rng) >= CR && int(j) != forced)
      continue;
    const double diff = p[donor[0]].x[j] - p[donor[1]].x[j];
    double v;
    if (i < HALF)
      v = first ? p[best].x[j] + F * diff
                : p[i].x[j] + F * (p[best].x[j] - p[i].x[j] + diff);
    else
      v = first ? p[donor[2]].x[j] + F * diff
                : p[i].x[j] + F * (p[donor[2]].x[j] - p[i].x[j] + diff);
    child[j] = repair(v);
  }
  return child;
}
// Algorithm5 scheduler: sample unoptimized groups without replacement first,
// then use measured positive improvement contributions. Uniform fallback if all0.
class Groups {
  std::vector<int> unvisited;
  std::vector<double> contributions;
  std::array<int, 5> boundaries;

public:
  Groups(int tasks, int operations)
      : boundaries{0, tasks, 2 * tasks, 2 * tasks + operations,
                   2 * tasks + 2 * operations} {
    if (tasks <= 0 || operations <= 0)
      throw std::invalid_argument("Empty CED block");
    unvisited = {0, 1, 2, 3};
    contributions.assign(4, 0.);
  }
  // Sample the original exploration/exploitation distribution without changing
  // random-number consumption.
  int choose(std::mt19937_64 &rng) {
    if (!unvisited.empty()) {
      int k = int(rng() % unvisited.size());
      int id = unvisited[k];
      unvisited[k] = unvisited.back();
      unvisited.pop_back();
      return id;
    }
    if (std::accumulate(contributions.begin(), contributions.end(), 0.) == 0)
      return int(rng() % contributions.size());
    std::discrete_distribution<int> wheel(contributions.begin(), contributions.end());
    return wheel(rng);
  }
  // Implement indices for this module; retain its input/output contract, iteration
  // order and state updates.
  std::vector<int> indices(int id) const {
    std::vector<int> active(boundaries.at(id + 1) - boundaries.at(id));
    std::iota(active.begin(), active.end(), boundaries.at(id));
    return active;
  }
  // Update only the selected policy state using the original reward and bounded
  // learning rule.
  void update(int id, double gain) {
    contributions.at(id) = std::max(0., gain);
  }
};
} // namespace bpcde
