// Online discrete action weights: exploration/exploitation, verified-improvement
// rewards and bounded updates. Publication cleanup only; executable semantics are
// checked against the frozen source.

#pragma once
#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>
#include <vector>
// Same discrete selection, reward and update equations as selected UCP.
struct Policy {
  std::vector<double> weights;
  std::vector<int> trials;
  // Implement Policy for this module; retain its input/output contract, iteration order
  // and state updates.
  explicit Policy(int n) : weights(n, 1.), trials(n, 0) {}
  // Sample the original exploration/exploitation distribution without changing
  // random-number consumption.
  template <class R> int choose(R &rng) const {
    int count = std::accumulate(trials.begin(), trials.end(), 0);
    double epsilon =
        std::min(1., std::log(double(weights.size())) / std::max(1, count));
    std::uniform_real_distribution<double> u(0., 1.);
    double draw = u(rng), sum = std::accumulate(weights.begin(), weights.end(), 0.),
           cumulative = 0.;
    for (int a = 0; a < int(weights.size()); ++a) {
      cumulative += epsilon / weights.size() + (1. - epsilon) * weights[a] / sum;
      if (draw <= cumulative)
        return a;
    }
    return int(weights.size()) - 1;
  }
  // Update only the selected policy state using the original reward and bounded
  // learning rule.
  void update(int a, double reward) {
    double rate = 1. / std::sqrt(double(++trials.at(a)));
    if (reward > 0)
      weights[a] += rate * reward;
    else
      weights[a] *= 1. - .25 * rate;
    weights[a] = std::clamp(weights[a], .04, 3.5);
  }
  // Same equation restricted to currently distinct, eligible source actions.
  template <class R>
  // Implement choose_eligible for this module; retain its input/output contract,
  // iteration order and state updates.
  int choose_eligible(const std::vector<int> &eligible, R &rng) const {
    int count = 0;
    double sum = 0.;
    for (int a : eligible) {
      count += trials[a];
      sum += weights[a];
    }
    double epsilon =
        std::min(1., std::log(double(eligible.size())) / std::max(1, count));
    std::uniform_real_distribution<double> u(0., 1.);
    double draw = u(rng), cumulative = 0.;
    for (int a : eligible) {
      cumulative += epsilon / eligible.size() + (1. - epsilon) * weights[a] / sum;
      if (draw <= cumulative)
        return a;
    }
    return eligible.back();
  }
};
// Return the verified relative-improvement reward with the original fixed work-cost
// normalization.
inline double true_reward(double parent, double candidate, double work) {
  if (!std::isfinite(parent) || !std::isfinite(candidate) || candidate >= parent)
    return 0.;
  return std::sqrt((parent - candidate) / (std::fabs(parent) + 1e-12)) /
         std::sqrt(std::max(1., work) + 1.);
}
