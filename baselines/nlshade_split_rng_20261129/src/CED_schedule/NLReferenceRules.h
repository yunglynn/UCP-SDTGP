// NL-SHADE donor/index rules, separated random streams and true-evaluation progress
// calculations. Publication cleanup only; executable semantics are checked against the
// frozen source.

#pragma once
#include <cmath>
#include <unordered_map>
#include <vector>
namespace nl_reference {
struct Cell {
  double f = 0.5, cr = 0.9;
};
struct Success {
  double f, cr, gain;
};
class Memory {
  std::unordered_map<size_t, Cell> written;
  size_t cursor = 0;

public:
  // Implement read for this module; retain its input/output contract, iteration order
  // and state updates.
  Cell read(size_t i) const {
    auto it = written.find(i);
    return it == written.end() ? Cell{} : it->second;
  }
  // Update only the selected policy state using the original reward and bounded
  // learning rule.
  void update(size_t length, const std::vector<Success> &successes, double progress) {
    if (successes.empty()) {
      written[cursor] = {0.5, 0.5};
      return;
    }
    double total = 0;
    for (const auto &s : successes)
      total += s.gain;
    auto lehmer = [&](double Success::*param, double exponent) {
      double num = 0, den = 0;
      for (const auto &s : successes) {
        double x = s.*param, w = s.gain / total;
        num += w * std::pow(x, exponent);
        den += w * std::pow(x, exponent - 1.5);
      }
      return std::fabs(den) > 1e-6 ? num / den : 0.5;
    };
    Cell old = read(cursor);
    written[cursor] = {(old.f + lehmer(&Success::f, 3.5 - 2 * progress)) / 2,
                       (old.cr + lehmer(&Success::cr, 1 + 0.5 * progress)) / 2};
    cursor = (cursor + 1) % length;
  }
};
template <class Draw, class Valid>
// Implement bounded_draw for this module; retain its input/output contract, iteration
// order and state updates.
int bounded_draw(Draw draw, Valid valid, int max_draws) {
  int index = draw();
  for (int n = 1; n < max_draws && !valid(index); ++n)
    index = draw();
  return index;
}
} // namespace nl_reference
