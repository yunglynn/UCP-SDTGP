// Selected solver support. Preserve the tested state layout, random streams, evaluation
// order and numerical conventions. Publication cleanup only; executable semantics are
// checked against the frozen source.

#pragma once
#include <vector>
#include <algorithm>
// Implement compose_context for this module; retain its input/output contract,
// iteration order and state updates.
inline void compose_context(const std::vector<double> &bestmem,
                            const std::vector<double> &stored, int begin, int end,
                            std::vector<double> &context) {
  context = bestmem;
  std::copy(stored.begin() + begin, stored.begin() + end, context.begin() + begin);
}
// Implement commit_group for this module; retain its input/output contract, iteration
// order and state updates.
inline void commit_group(const std::vector<double> &context, int begin, int end,
                         std::vector<double> &stored) {
  std::copy(context.begin() + begin, context.begin() + end, stored.begin() + begin);
}
// Implement update_bestmem for this module; retain its input/output contract, iteration
// order and state updates.
inline void update_bestmem(const std::vector<double> &context, const double *winner,
                           int begin, int end, std::vector<double> &bestmem) {
  bestmem = context;
  std::copy(winner + begin, winner + end, bestmem.begin() + begin);
}
