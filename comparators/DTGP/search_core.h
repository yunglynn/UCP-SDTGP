// Dual-tree representation, protected arithmetic, subtree operators and
// rule-to-scheduling-coordinate construction. Publication cleanup only; executable
// semantics are checked against the frozen source.

#include "../../common/ced/benchmark_config.h"
#include "ced_problem.h"
#include "mpi_support.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iostream>
#include <numeric>
#include <random>
#include <iomanip>
#include <stdexcept>
namespace sc = standalone_ced;
namespace {
constexpr int kDepth = 8;
constexpr int kSubtreeDepth = 3;
constexpr int kNodes = (1 << (kDepth + 1)) - 1;
constexpr unsigned char kInactive = 255;
constexpr int kFunctions = 6;
constexpr int kVmTerminals = 11;
constexpr int kTaskTerminals = 7;
using Tree = std::array<unsigned char, kNodes>;

// Preserve finite protected tree arithmetic and the original saturation bounds.
double protected_value(double value) {
  if (!std::isfinite(value))
    return 0.0;
  return std::max(-1e6, std::min(1e6, value));
}

// Recursively evaluate the tree in the original left/right order with protected
// arithmetic.
double eval_tree(const Tree &tree, int node, const double *terminal,
                 int terminal_count) {
  if (node >= kNodes || tree[node] == kInactive)
    return 0.0;
  const int symbol = tree[node];
  if (symbol >= kFunctions)
    return terminal[(symbol - kFunctions) % terminal_count];
  const double left = eval_tree(tree, 2 * node + 1, terminal, terminal_count);
  const double right = eval_tree(tree, 2 * node + 2, terminal, terminal_count);
  switch (symbol) {
  case 0:
    return protected_value(left + right);
  case 1:
    return protected_value(left - right);
  case 2:
    return protected_value(left * right);
  case 3:
    return std::fabs(right) < 1e-12 ? left : protected_value(left / right);
  case 4:
    return std::max(left, right);
  default:
    return std::min(left, right);
  }
}

template <typename Rng>
// Implement weighted_pick for this module; retain its input/output contract, iteration
// order and state updates.
int weighted_pick(const std::vector<double> &weights, Rng &rng) {
  std::discrete_distribution<int> distribution(weights.begin(), weights.end());
  return distribution(rng);
}

template <typename Rng>
// Implement build_subtree for this module; retain its input/output contract, iteration
// order and state updates.
void build_subtree(Tree &tree, int node, int depth, int target_depth,
                   int terminal_count, const std::vector<double> &weights,
                   double sampling_ratio, Rng &rng, bool grow) {
  if (node >= kNodes)
    return;
  std::uniform_real_distribution<double> uniform(0.0, 1.0);
  const bool terminal =
      depth >= target_depth || (grow && depth > 0 && uniform(rng) < 0.35);
  if (terminal) {
    int selected = 0;
    if (uniform(rng) < sampling_ratio)
      selected = weighted_pick(weights, rng);
    else
      selected = static_cast<int>(rng() % terminal_count);
    tree[node] = static_cast<unsigned char>(kFunctions + selected);
    return;
  }
  tree[node] = static_cast<unsigned char>(rng() % kFunctions);
  build_subtree(tree, 2 * node + 1, depth + 1, target_depth, terminal_count, weights,
                sampling_ratio, rng, grow);
  build_subtree(tree, 2 * node + 2, depth + 1, target_depth, terminal_count, weights,
                sampling_ratio, rng, grow);
}

// Implement clear_subtree for this module; retain its input/output contract, iteration
// order and state updates.
void clear_subtree(Tree &tree, int node) {
  if (node >= kNodes)
    return;
  tree[node] = kInactive;
  clear_subtree(tree, 2 * node + 1);
  clear_subtree(tree, 2 * node + 2);
}

// Implement crossover for this module; retain its input/output contract, iteration
// order and state updates.
template <typename Rng> void crossover(Tree &first, const Tree &second, Rng &rng) {
  std::vector<int> first_nodes, second_nodes;
  for (int i = 0; i < kNodes; ++i) {
    if (first[i] != kInactive)
      first_nodes.push_back(i);
    if (second[i] != kInactive)
      second_nodes.push_back(i);
  }
  const int destination = first_nodes[rng() % first_nodes.size()];
  const int source = second_nodes[rng() % second_nodes.size()];
  clear_subtree(first, destination);
  std::vector<std::pair<int, int>> stack{{destination, source}};
  while (!stack.empty()) {
    const auto [to, from] = stack.back();
    stack.pop_back();
    if (to >= kNodes || from >= kNodes || second[from] == kInactive)
      continue;
    first[to] = second[from];
    stack.push_back({2 * to + 1, 2 * from + 1});
    stack.push_back({2 * to + 2, 2 * from + 2});
  }
}

#include "../../common/gp/input_ranges.h"
} // namespace

#include "../../common/gp/policy.h"
#include "prepared_tree.h"
// Use the original constant-cost reward; do not replace it with wall-clock
// measurements.
inline double configuration_reward(double p, double c, double) {
  return true_reward(p, c, 1.);
}
using Genome = std::array<Tree, 2>;
struct Rule {
  Genome genes;
  double fitness;
  int birth;
  int retention_action = -1;
};
// Validate that each active internal tree node has its required descendants.
bool complete(const Tree &t, int n = 0) {
  return n < kNodes && t[n] != kInactive &&
         (t[n] >= kFunctions || (complete(t, 2 * n + 1) && complete(t, 2 * n + 2)));
}
// Keep subtree crossover only when the resulting tree representation is complete.
void safe_cross(Tree &t, const Tree &d, std::mt19937_64 &r) {
  Tree trial = t;
  crossover(trial, d, r);
  if (complete(trial))
    t = trial;
}
// Implement policy_subtree for this module; retain its input/output contract, iteration
// order and state updates.
void policy_subtree(Tree &t, int n, int depth, int limit, int terminals, Policy &p,
                    std::vector<int> &used, std::mt19937_64 &r, Policy &operators,
                    std::vector<int> &op_used) {
  if (n >= kNodes)
    return;
  std::uniform_real_distribution<double> u(0., 1.);
  if (depth >= limit || (depth > 0 && u(r) < .35)) {
    int a = p.choose(r);
    t[n] = kFunctions + a;
    used.push_back(a);
    return;
  }
  int op = operators.choose(r);
  t[n] = op;
  op_used.push_back(op);
  policy_subtree(t, 2 * n + 1, depth + 1, limit, terminals, p, used, r, operators,
                 op_used);
  policy_subtree(t, 2 * n + 2, depth + 1, limit, terminals, p, used, r, operators,
                 op_used);
}
// Choose an active subtree root and regenerate it with the original terminal/function
// policies.
void policy_mutate(Tree &t, int terminals, Policy &p, std::vector<int> &used,
                   std::mt19937_64 &r, Policy &operators, std::vector<int> &op_used) {
  std::vector<int> active;
  for (int n = 0; n < kNodes; ++n)
    if (t[n] != kInactive)
      active.push_back(n);
  int root = active[r() % active.size()], depth = 0;
  for (int v = root + 1; v > 1; v >>= 1)
    ++depth;
  clear_subtree(t, root);
  policy_subtree(t, root, 0, std::min(kSubtreeDepth, kDepth - depth), terminals, p,
                 used, r, operators, op_used);
}
