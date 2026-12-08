// Direct-coding encoder: raw GP outputs, four independent min-max blocks, constant
// blocks zero.
#pragma once
// Normalize this complete encoding block to [0,1]; constant blocks are exactly zero, as in the tested DCDTGP.
static void normalize_encoding_block(std::vector<double> &x, int first, int count) {
  auto begin = x.begin() + first, end = begin + count;
  auto bounds = std::minmax_element(begin, end);
  double lo = *bounds.first, hi = *bounds.second;
  if (!std::isfinite(lo) || !std::isfinite(hi))
    throw std::logic_error("nonfinite direct tree output");
  if (hi == lo) {
    std::fill(begin, end, 0.);
    return;
  }
  for (auto p = begin; p != end; ++p) {
    if (!std::isfinite(*p))
      throw std::logic_error("nonfinite raw output");
    *p = (*p - lo) / (hi - lo);
  }
}
// Evaluate the same GP terminals without sigmoid or piecewise allocation; retain original cache/generation reuse.
static void build_raw_direct(const Tree &vm, const Tree &task, sc::CedProblem &problem,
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
  PreparedTree ce(
      vm, kVmTerminals,
      {false, false, false, true, false, false, false, false, false, true, true},
      ce_fixed);
  PreparedTree dev(
      vm, kVmTerminals,
      {false, false, false, true, true, false, false, false, false, true, true},
      dev_fixed);
  PreparedTree order(task, kTaskTerminals,
                     {false, true, false, false, false, true, true}, task_fixed);
#ifdef DTGP_SPARSE_TERMINALS
  const unsigned cm = ce.terminal_mask(), dm = dev.terminal_mask(),
                 om = order.terminal_mask();
#else
  constexpr unsigned cm = ~0u, dm = ~0u, om = ~0u;
#endif
  auto logistic = [](double value) { return value; };
#ifdef DTGP_MEMO_LINK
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
        cache.wrapped = cache.output;
    }
    return cache.output;
  };
#endif
#ifdef DTGP_FAST_EXPAND
  const bool ce_constant = ce.code[ce.root].op == -2;
  const bool dev_constant = dev.code[dev.root].op == -2;
  const bool order_constant = order.code[order.root].op == -2;
  auto wrap = [](double score) { return score; };
#endif
  if (!reuse_ce) {
#ifdef DTGP_FAST_EXPAND
    if (ce_constant) {
      const double score = logistic(ce.code[ce.root].value);
      std::fill_n(solution.begin(), tasks, score);
      std::fill_n(solution.begin() + tasks, tasks, wrap(score));
    } else
#endif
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
#if defined(DTGP_MEMO_LINK) && !defined(DTGP_FAST_EXPAND)
        solution[i] = linked(ce_link, ce.evaluate(terminal), true);
        solution[tasks + i] = ce_link.wrapped;
#else
      double score = logistic(ce.evaluate(terminal));
      solution[i] = score;
#if defined(DTGP_FAST_EXPAND)
      solution[tasks + i] = wrap(score);
#else
      solution[tasks + i] = score;
#endif
#endif
      }
  }
#ifdef DTGP_FAST_EXPAND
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
#endif
  if (reuse_order && reuse_device)
    return;
#ifdef DTGP_CACHE_OP_INPUTS
  // One immutable problem per solver process; initialize inside the search.
  static std::vector<double> durations, device_counts;
  if (durations.empty()) {
    durations.resize(operations);
    device_counts.resize(operations);
    for (int i = 0; i < operations; ++i) {
      durations[i] = input_ranges.duration.normalize(problem.operation_time(i));
      device_counts[i] = input_ranges.device_choices.normalize(
          problem.operation_device_choice_count(i));
    }
  }
#endif
  int first_scalar = 0;
#ifdef DTGP_BATCH_TREE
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
#endif
  for (int i = first_scalar; i < operations; ++i) {
#ifdef DTGP_CACHE_OP_INPUTS
    const double duration = ((om & 0x11) || (dm & 0x61)) ? durations[i] : 0.;
    const double choices = ((om & 0x08) || (dm & 0x162)) ? device_counts[i] : 0.;
#else
    const double duration =
        ((om & 0x11) || (dm & 0x61))
            ? input_ranges.duration.normalize(problem.operation_time(i))
            : 0.;
    const double choices = ((om & 0x08) || (dm & 0x162))
                               ? input_ranges.device_choices.normalize(
                                     problem.operation_device_choice_count(i))
                               : 0.;
#endif
    const double position = ((om & 0x14) || (dm & 0x184))
                                ? static_cast<double>(i) / std::max(1, operations - 1)
                                : 0.;
    double terminal[kTaskTerminals] = {
        duration, 1. - progress, position, choices, duration + position, progress, 1.};
    if (!reuse_order)
#ifdef DTGP_MEMO_LINK
      solution[2 * tasks + i] = linked(order_link, order.evaluate(terminal));
#else
      solution[2 * tasks + i] = logistic(order.evaluate(terminal));
#endif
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
#ifdef DTGP_MEMO_LINK
      solution[2 * tasks + operations + i] =
          linked(device_link, dev.evaluate(vm_terminal));
#else
      solution[2 * tasks + operations + i] = logistic(dev.evaluate(vm_terminal));
#endif
  }
}

// Construct the raw dense solution, then independently normalize all four original scheduling blocks.
static void build_direct_minmax(const Tree &vm, const Tree &task, sc::CedProblem &p,
                                std::vector<double> &x, int g) {
  build_raw_direct(vm, task, p, x, g);
  const int t = p.task_count(), o = p.operation_count();
  normalize_encoding_block(x, 0, t);
  normalize_encoding_block(x, t, t);
  normalize_encoding_block(x, 2 * t, o);
  normalize_encoding_block(x, 2 * t + o, o);
}
