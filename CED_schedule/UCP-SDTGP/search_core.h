// Dual-tree representation, protected arithmetic, subtree operators and
// rule-to-scheduling-coordinate construction. Publication cleanup only; executable
// semantics are checked against the frozen source.

// Implement allocation for this module; retain its input/output contract, iteration
// order and state updates.
static inline double allocation(double u) {
  return DECODER == 2 ? (u <= 0.5 ? 2 * u : 2 * u - 1) : u;
}
#include "../../common/ced/benchmark_config.h"
#include "ced_problem.h"
#include "../../common/mpi/gp_support.h"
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

template <typename Rng>
// Implement crossover for this module; retain its input/output contract, iteration
// order and state updates.
void crossover(Tree &first, const Tree &second, Rng &rng,
               bool alternate_source = false) {
  std::vector<int> first_nodes, second_nodes;
  for (int i = 0; i < kNodes; ++i) {
    if (first[i] != kInactive)
      first_nodes.push_back(i);
    if (second[i] != kInactive)
      second_nodes.push_back(i);
  }
  const int destination = first_nodes[rng() % first_nodes.size()];
  if (alternate_source)
    (void)rng();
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
// Construct all scheduling key blocks from the original tree terminals and
// sigmoid/resource mappings.
void build_solution(const Tree &vm, const Tree &task, sc::CedProblem &problem,
                    std::vector<double> &solution, int generation) {
  const int tasks = problem.task_count();
  const int operations = problem.operation_count();
  const double progress = static_cast<double>(generation + 1) / MAXGEN;
  auto logistic = [](double value) {
    value = std::max(-30.0, std::min(30.0, value));
    return 1.0 / (1.0 + std::exp(-value));
  };
  for (int i = 0; i < tasks; ++i) {
    const double comp = input_ranges.computation.normalize(problem.task_computation(i));
    const double comm =
        input_ranges.communication.normalize(problem.task_communication(i));
    const double relation =
        input_ranges.relations.normalize(problem.task_relation_count(i));
    const double choices =
        input_ranges.edge_choices.normalize(problem.task_edge_choice_count(i));
    double terminal[kVmTerminals] = {
        comp,           comm,        choices,
        1.0 - progress, relation,    static_cast<double>(i) / std::max(1, tasks - 1),
        comp + comm,    comp - comm, relation + choices,
        progress,       1.0};
    const double score = logistic(eval_tree(vm, 0, terminal, kVmTerminals));
    solution[i] = score;
    solution[tasks + i] = allocation(score);
  }
  for (int i = 0; i < operations; ++i) {
    const double duration = input_ranges.duration.normalize(problem.operation_time(i));
    const double choices =
        input_ranges.device_choices.normalize(problem.operation_device_choice_count(i));
    const double position = static_cast<double>(i) / std::max(1, operations - 1);
    double terminal[kTaskTerminals] = {duration, 1.0 - progress,      position,
                                       choices,  duration + position, progress,
                                       1.0};
    const double score = logistic(eval_tree(task, 0, terminal, kTaskTerminals));
    solution[2 * tasks + i] = score;
    double vm_terminal[kVmTerminals] = {duration,
                                        choices,
                                        position,
                                        progress,
                                        1.0 - progress,
                                        duration + choices,
                                        duration - choices,
                                        position,
                                        choices + position,
                                        1.0,
                                        0.5};
    solution[2 * tasks + operations + i] =
        logistic(eval_tree(vm, 0, vm_terminal, kVmTerminals));
  }
}

} // namespace

#include "../../common/gp/policy.h"
#include "../../common/gp/tree/rule_coordinate.h"
#include "../../common/gp/tree/prepared_tree.h"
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
  double prediction = std::numeric_limits<double>::quiet_NaN();
};
// Validate that each active internal tree node has its required descendants.
bool complete(const Tree &t, int n = 0) {
  return n < kNodes && t[n] != kInactive &&
         (t[n] >= kFunctions || (complete(t, 2 * n + 1) && complete(t, 2 * n + 2)));
}
// Keep subtree crossover only when the resulting tree representation is complete.
void safe_cross(Tree &t, const Tree &d, std::mt19937_64 &r,
                bool alternate_source = false) {
  Tree trial = t;
  crossover(trial, d, r, alternate_source);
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
