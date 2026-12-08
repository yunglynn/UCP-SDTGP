// Prepared dual-tree evaluation and constant-tree shortcuts; preserve the original
// operation order and sigmoid mapping. Publication cleanup only; executable semantics
// are checked against the frozen source.

#pragma once
// Generation-local execution plan. No algebraic simplification or genome edits.
struct PreparedTree {
  struct Instruction {
    int op, left, right;
    double value;
  };
  std::vector<Instruction> code;
  int root;
  // Implement operation for this module; retain its input/output contract, iteration
  // order and state updates.
  static double operation(int op, double a, double b) {
    switch (op) {
    case 0:
      return protected_value(a + b);
    case 1:
      return protected_value(a - b);
    case 2:
      return protected_value(a * b);
    case 3:
      return std::fabs(b) < 1e-12 ? a : protected_value(a / b);
    case 4:
      return std::max(a, b);
    default:
      return std::min(a, b);
    }
  }
  // Implement compile for this module; retain its input/output contract, iteration
  // order and state updates.
  int compile(const Tree &t, int n, int terminals, const std::vector<bool> &fixed,
              const double *values) {
    if (n >= kNodes || t[n] == kInactive) {
      code.push_back({-2, 0, 0, 0.});
      return code.size() - 1;
    }
    int symbol = t[n];
    if (symbol >= kFunctions) {
      int i = (symbol - kFunctions) % terminals;
      code.push_back(fixed[i] ? Instruction{-2, 0, 0, values[i]}
                              : Instruction{-1, i, 0, 0.});
      return code.size() - 1;
    }
    auto begin = code.size();
    int l = compile(t, 2 * n + 1, terminals, fixed, values),
        r = compile(t, 2 * n + 2, terminals, fixed, values);
    if (code[l].op == -2 && code[r].op == -2) {
      double v = operation(symbol, code[l].value, code[r].value);
      code.resize(begin);
      code.push_back({-2, 0, 0, v});
      return code.size() - 1;
    }
    code.push_back({symbol, l, r, 0.});
    return code.size() - 1;
  }
  PreparedTree(const Tree &t, int count, const std::vector<bool> &fixed,
               const double *values) {
    code.reserve(kNodes);
    root = compile(t, 0, count, fixed, values);
  }
  // Forward an exact schedule evaluation and retain the original evaluator/counter side
  // effects.
  double evaluate(const double *terminals) const {
    double values[kNodes];
    for (size_t i = 0; i < code.size(); ++i) {
      const auto &c = code[i];
      if (c.op == -2)
        values[i] = c.value;
      else if (c.op == -1)
        values[i] = terminals[c.left];
      else
        values[i] = operation(c.op, values[c.left], values[c.right]);
    }
    return values[root];
  }
};
