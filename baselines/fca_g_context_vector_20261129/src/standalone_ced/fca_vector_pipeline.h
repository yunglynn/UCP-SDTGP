// Selected solver support. Preserve the tested state layout, random streams, evaluation
// order and numerical conventions. Publication cleanup only; executable semantics are
// checked against the frozen source.

#pragma once
#include <vector>
#include <algorithm>
// Active-block computation buffers only: no extra population/evaluations.
struct FcaVectorPipeline {
  std::vector<double> old, best_vector, pm1, pm2, pm3, pm4, mutant;
  // Implement snapshot for this module; retain its input/output contract, iteration
  // order and state updates.
  void snapshot(const double *population, int dimension, int begin, int end, int rank,
                int best, int r1, int r2, int r3, int r4, bool strategy1) {
    auto copy = [&](std::vector<double> &to, int member) {
      const double *start =
          population + static_cast<size_t>(member) * dimension + begin;
      to.assign(start, start + (end - begin));
    };
    copy(old, rank);
    copy(pm1, r1);
    copy(pm2, r2);
    copy(pm3, r3);
    if (strategy1) {
      copy(best_vector, best);
      copy(pm4, r4);
    }
    mutant.resize(end - begin);
  }
  // Implement mutate for this module; retain its input/output contract, iteration order
  // and state updates.
  void mutate(double scale, bool strategy1) {
    // Materialize full mutation before a separate crossover/repair pass.
    for (size_t i = 0; i < old.size(); ++i) {
      if (strategy1)
        mutant[i] = old[i] + scale * (best_vector[i] - old[i]) +
                    scale * (pm1[i] - pm2[i] + pm3[i] - pm4[i]);
      else
        mutant[i] = pm3[i] + scale * (pm1[i] - pm2[i]);
    }
  }
};
