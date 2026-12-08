// Lazy scalar access to the same scheduling coordinates produced by dense dual-tree
// construction. Publication cleanup only; executable semantics are checked against the
// frozen source.

#pragma once
// Exact scalar access to the OLD build_solution mapping. No new rule/encoding.
// Evaluate only the requested coordinate of the same dense rule encoding.
double rule_coordinate(const Tree &vm, const Tree &task, sc::CedProblem &problem, int g,
                       int index) {
  const int T = problem.task_count(), O = problem.operation_count();
  const double progress = static_cast<double>(g + 1) / MAXGEN;
  auto logistic = [](double v) {
    v = std::max(-30., std::min(30., v));
    return 1. / (1. + std::exp(-v));
  };
  if (index < 2 * T) {
    int i = index < T ? index : index - T;
    double comp = input_ranges.computation.normalize(problem.task_computation(i)),
           comm = input_ranges.communication.normalize(problem.task_communication(i));
    double relation = input_ranges.relations.normalize(problem.task_relation_count(i)),
           choices =
               input_ranges.edge_choices.normalize(problem.task_edge_choice_count(i));
    double terminal[kVmTerminals] = {
        comp,          comm,        choices,
        1. - progress, relation,    static_cast<double>(i) / std::max(1, T - 1),
        comp + comm,   comp - comm, relation + choices,
        progress,      1.};
    double score = logistic(eval_tree(vm, 0, terminal, kVmTerminals));
    return index < T ? score : allocation(score);
  }
  int i = index < 2 * T + O ? index - 2 * T : index - 2 * T - O;
  double duration = input_ranges.duration.normalize(problem.operation_time(i)),
         choices = input_ranges.device_choices.normalize(
             problem.operation_device_choice_count(i));
  double position = static_cast<double>(i) / std::max(1, O - 1);
  if (index < 2 * T + O) {
    double terminal[kTaskTerminals] = {
        duration, 1. - progress, position, choices, duration + position, progress, 1.};
    return logistic(eval_tree(task, 0, terminal, kTaskTerminals));
  }
  double terminal[kVmTerminals] = {duration,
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
  return logistic(eval_tree(vm, 0, terminal, kVmTerminals));
}
