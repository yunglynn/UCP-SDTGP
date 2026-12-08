// Selected solver support. Preserve the tested state layout, random streams, evaluation
// order and numerical conventions. Publication cleanup only; executable semantics are
// checked against the frozen source.

#pragma once
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>

// Prepared independently of the unresolved AMTSA operators. Each of exactly
// eight ranks owns50 search calls. Nested operators must share this object.
// This guarantees <=400 globally without allowing a trial batch to overshoot.
class SearchBudget {
public:
  // Implement SearchBudget for this module; retain its input/output contract, iteration
  // order and state updates.
  explicit SearchBudget(int processes) : limit_(50) {
    if (processes != 8)
      throw std::invalid_argument("Requires canonical MPI8");
  }
  SearchBudget(const SearchBudget &) = delete;
  SearchBudget &operator=(const SearchBudget &) = delete;
  // Implement initial for this module; retain its input/output contract, iteration
  // order and state updates.
  template <class F> auto initial(F &&f) {
    ++initial_;
    return std::forward<F>(f)();
  }
  // Implement search for this module; retain its input/output contract, iteration order
  // and state updates.
  template <class F> auto search(F &&f) -> std::optional<std::invoke_result_t<F>> {
    if (search_ >= limit_)
      return std::nullopt;
    ++search_;
    return std::forward<F>(f)();
  }
  // Implement final for this module; retain its input/output contract, iteration order
  // and state updates.
  template <class F> auto final(F &&f) {
    ++final_;
    return std::forward<F>(f)();
  }
  // Implement used for this module; retain its input/output contract, iteration order
  // and state updates.
  int used() const {
    return search_;
  }
  // Implement initial_calls for this module; retain its input/output contract,
  // iteration order and state updates.
  int initial_calls() const {
    return initial_;
  }
  // Implement final_calls for this module; retain its input/output contract, iteration
  // order and state updates.
  int final_calls() const {
    return final_;
  }

private:
  int limit_, search_ = 0, initial_ = 0, final_ = 0;
};
