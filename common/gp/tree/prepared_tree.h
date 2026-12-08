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
  // Implement terminal_mask for this module; retain its input/output contract,
  // iteration order and state updates.
  unsigned terminal_mask() const {
    unsigned mask = 0;
    for (const auto &c : code)
      if (c.op == -1)
        mask |= 1u << c.left;
    return mask;
  }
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
    if (code.size() == 1) {
      const auto &c = code.front();
      return c.op == -2 ? c.value : terminals[c.left];
    }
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
  template <int Width, int Count>
  // Implement evaluate_batch for this module; retain its input/output contract,
  // iteration order and state updates.
  void evaluate_batch(const double (&terminals)[Count][Width],
                      double (&out)[Width]) const {
    double values[kNodes][Width];
    for (size_t i = 0; i < code.size(); ++i) {
      const auto &c = code[i];
      switch (c.op) {
      case -2:
        for (int j = 0; j < Width; ++j)
          values[i][j] = c.value;
        break;
      case -1:
        for (int j = 0; j < Width; ++j)
          values[i][j] = terminals[c.left][j];
        break;
#define DTGP_BATCH_OP(OP)                                                              \
  case OP:                                                                             \
    for (int j = 0; j < Width; ++j)                                                    \
      values[i][j] = operation(OP, values[c.left][j], values[c.right][j]);             \
    break;
        DTGP_BATCH_OP(0)
        DTGP_BATCH_OP(1)
        DTGP_BATCH_OP(2)
        DTGP_BATCH_OP(3)
        DTGP_BATCH_OP(4)
        DTGP_BATCH_OP(5)
#undef DTGP_BATCH_OP
      }
    }
    for (int j = 0; j < Width; ++j)
      out[j] = values[root][j];
  }
};

// Implement uses_progress for this module; retain its input/output contract, iteration
// order and state updates.
bool uses_progress(const Tree &tree, int count, unsigned mask) {
  for (auto symbol : tree)
    if (symbol != kInactive && symbol >= kFunctions &&
        (mask & (1u << ((symbol - kFunctions) % count))))
      return true;
  return false;
}

// Implement build_solution_prepared for this module; retain its input/output contract,
// iteration order and state updates.
void build_solution_prepared(const Tree &vm, const Tree &task, sc::CedProblem &problem,
                             std::vector<double> &solution, int generation,
                             bool reuse_ce = false, bool reuse_device = false,
                             bool reuse_order = false) {
  if (reuse_ce && reuse_device && reuse_order)
    return;
  const int tasks = problem.task_count(), operations = problem.operation_count();
  const double progress = static_cast<double>(generation + 1) / MAXGEN;
  double ce_fixed[kVmTerminals] = {0, 0, 0, 1. - progress, 0, 0, 0, 0, 0, progress, 1.};
  double dev_fixed[kVmTerminals] = {0, 0, 0,  progress, 1. - progress, 0, 0,
                                    0, 0, 1., .5};
  double task_fixed[kTaskTerminals] = {0, 1. - progress, 0, 0, 0, progress, 1.};
  // Implement ce for this module; retain its input/output contract, iteration order and
  // state updates.
  PreparedTree ce(
      vm, kVmTerminals,
      {false, false, false, true, false, false, false, false, false, true, true},
      ce_fixed);
  // Implement dev for this module; retain its input/output contract, iteration order
  // and state updates.
  PreparedTree dev(
      vm, kVmTerminals,
      {false, false, false, true, true, false, false, false, false, true, true},
      dev_fixed);
  // Implement order for this module; retain its input/output contract, iteration order
  // and state updates.
  PreparedTree order(task, kTaskTerminals,
                     {false, true, false, false, false, true, true}, task_fixed);
  const unsigned cm = ce.terminal_mask(), dm = dev.terminal_mask(),
                 om = order.terminal_mask();
  auto logistic = [](double value) {
    value = std::max(-30., std::min(30., value));
    return 1. / (1. + std::exp(-value));
  };
  // Protected tree outputs are finite. Cache the complete CE mapping separately.
  struct LastLink {
    double input = std::numeric_limits<double>::quiet_NaN(), output = 0., wrapped = 0.;
  };
  LastLink ce_link, order_link, device_link;
  auto linked = [&](LastLink &cache, double value, bool wrap_ce = false) {
    if (value != cache.input) {
      cache.input = value;
      cache.output = logistic(value);
      if (wrap_ce)
        cache.wrapped = allocation(cache.output);
    }
    return cache.output;
  };
  const bool ce_constant = ce.code[ce.root].op == -2;
  const bool dev_constant = dev.code[dev.root].op == -2;
  const bool order_constant = order.code[order.root].op == -2;
  auto wrap = [](double score) { return allocation(score); };
  if (!reuse_ce) {
    if (ce_constant) {
      const double score = logistic(ce.code[ce.root].value);
      std::fill_n(solution.begin(), tasks, score);
      std::fill_n(solution.begin() + tasks, tasks, wrap(score));
    } else
      for (int i = 0; i < tasks; ++i) {
        const double comp =
            (cm & 0xc1)
                ? input_ranges.computation.normalize(problem.task_computation(i))
                : 0.;
        const double comm =
            (cm & 0xc2)
                ? input_ranges.communication.normalize(problem.task_communication(i))
                : 0.;
        const double relation =
            (cm & 0x110)
                ? input_ranges.relations.normalize(problem.task_relation_count(i))
                : 0.;
        const double choices =
            (cm & 0x104)
                ? input_ranges.edge_choices.normalize(problem.task_edge_choice_count(i))
                : 0.;
        const double position =
            (cm & 0x20) ? static_cast<double>(i) / std::max(1, tasks - 1) : 0.;
        double terminal[kVmTerminals] = {comp,          comm,        choices,
                                         1. - progress, relation,    position,
                                         comp + comm,   comp - comm, relation + choices,
                                         progress,      1.};
        double score = logistic(ce.evaluate(terminal));
        solution[i] = score;
        solution[tasks + i] = wrap(score);
      }
  }
  if (!reuse_order && order_constant) {
    std::fill_n(solution.begin() + 2 * tasks, operations,
                logistic(order.code[order.root].value));
    reuse_order = true;
  }
  if (!reuse_device && dev_constant) {
    std::fill_n(solution.begin() + 2 * tasks + operations, operations,
                logistic(dev.code[dev.root].value));
    reuse_device = true;
  }
  if (reuse_order && reuse_device)
    return;
  int first_scalar = 0;
  constexpr int width = 8;
  for (; first_scalar + width <= operations; first_scalar += width) {
    double ord[kTaskTerminals][width], dev_inputs[kVmTerminals][width], ord_out[width],
        dev_out[width];
    for (int j = 0; j < width; ++j) {
      const int i = first_scalar + j;
      const double duration =
          ((om & 0x11) || (dm & 0x61))
              ? input_ranges.duration.normalize(problem.operation_time(i))
              : 0.;
      const double choices = ((om & 0x08) || (dm & 0x162))
                                 ? input_ranges.device_choices.normalize(
                                       problem.operation_device_choice_count(i))
                                 : 0.;
      const double position = ((om & 0x14) || (dm & 0x184))
                                  ? static_cast<double>(i) / std::max(1, operations - 1)
                                  : 0.;
      const double o[kTaskTerminals] = {duration, 1. - progress,       position,
                                        choices,  duration + position, progress,
                                        1.};
      const double d[kVmTerminals] = {duration,
                                      choices,
                                      position,
                                      progress,
                                      1. - progress,
                                      duration + choices,
                                      duration - choices,
                                      position,
                                      choices + position,
                                      1.,
                                      .5};
      if (!reuse_order)
        for (int k = 0; k < kTaskTerminals; ++k)
          ord[k][j] = o[k];
      if (!reuse_device)
        for (int k = 0; k < kVmTerminals; ++k)
          dev_inputs[k][j] = d[k];
    }
    if (!reuse_order) {
      order.evaluate_batch(ord, ord_out);
      for (int j = 0; j < width; ++j)
        solution[2 * tasks + first_scalar + j] = logistic(ord_out[j]);
    }
    if (!reuse_device) {
      dev.evaluate_batch(dev_inputs, dev_out);
      for (int j = 0; j < width; ++j)
        solution[2 * tasks + operations + first_scalar + j] = logistic(dev_out[j]);
    }
  }
  for (int i = first_scalar; i < operations; ++i) {
    const double duration =
        ((om & 0x11) || (dm & 0x61))
            ? input_ranges.duration.normalize(problem.operation_time(i))
            : 0.;
    const double choices = ((om & 0x08) || (dm & 0x162))
                               ? input_ranges.device_choices.normalize(
                                     problem.operation_device_choice_count(i))
                               : 0.;
    const double position = ((om & 0x14) || (dm & 0x184))
                                ? static_cast<double>(i) / std::max(1, operations - 1)
                                : 0.;
    double terminal[kTaskTerminals] = {
        duration, 1. - progress, position, choices, duration + position, progress, 1.};
    if (!reuse_order)
      solution[2 * tasks + i] = linked(order_link, order.evaluate(terminal));
    double vm_terminal[kVmTerminals] = {duration,
                                        choices,
                                        position,
                                        progress,
                                        1. - progress,
                                        duration + choices,
                                        duration - choices,
                                        position,
                                        choices + position,
                                        1.,
                                        .5};
    if (!reuse_device)
      solution[2 * tasks + operations + i] =
          linked(device_link, dev.evaluate(vm_terminal));
  }
}
