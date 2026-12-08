// Selected solver support. Preserve the tested state layout, random streams, evaluation
// order and numerical conventions. Publication cleanup only; executable semantics are
// checked against the frozen source.

#pragma once
#include <algorithm>
#include <stdexcept>
namespace bpcde {
// All ranks mirror this global reservation ledger; they execute disjoint
// slots in each batch. Actual evaluator counters independently audit it.
class SearchBudget {
public:
  // Implement reserve for this module; retain its input/output contract, iteration
  // order and state updates.
  int reserve(int requested) {
    if (requested < 0)
      throw std::invalid_argument("Negative exact-call request");
    const int count = std::min(requested, remaining());
    used_ += count;
    return count;
  }
  // Implement used for this module; retain its input/output contract, iteration order
  // and state updates.
  int used() const {
    return used_;
  }
  // Implement remaining for this module; retain its input/output contract, iteration
  // order and state updates.
  int remaining() const {
    return 400 - used_;
  }

private:
  int used_ = 0;
};
} // namespace bpcde
