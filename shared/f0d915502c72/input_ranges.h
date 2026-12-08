// Dataset min-max feature ranges, including the zero output used for constant-valued
// inputs. Publication cleanup only; executable semantics are checked against the frozen
// source.

#pragma once
#include <limits>
struct NumericRange {
  double low = std::numeric_limits<double>::infinity(),
         high = -std::numeric_limits<double>::infinity();
  // Implement observe for this module; retain its input/output contract, iteration
  // order and state updates.
  void observe(double x) {
    low = std::min(low, x);
    high = std::max(high, x);
  }
  // Implement normalize for this module; retain its input/output contract, iteration
  // order and state updates.
  double normalize(double x) const {
    return high > low ? (x - low) / (high - low) : 0.;
  }
};
struct InputRanges {
  NumericRange computation, communication, relations, edge_choices, duration,
      device_choices;
};
static InputRanges input_ranges;
// Implement initialize_input_ranges for this module; retain its input/output contract,
// iteration order and state updates.
static void initialize_input_ranges(sc::CedProblem &p) {
  input_ranges = InputRanges{};
  for (int i = 0; i < p.task_count(); ++i) {
    input_ranges.computation.observe(p.task_computation(i));
    input_ranges.communication.observe(p.task_communication(i));
    input_ranges.relations.observe(p.task_relation_count(i));
    input_ranges.edge_choices.observe(p.task_edge_choice_count(i));
  }
  for (int i = 0; i < p.operation_count(); ++i) {
    input_ranges.duration.observe(p.operation_time(i));
    input_ranges.device_choices.observe(p.operation_device_choice_count(i));
  }
}
