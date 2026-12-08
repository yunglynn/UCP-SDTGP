// Bounded local replaced-parent archive used by the selected NL-SHADE adaptation.
// Publication cleanup only; executable semantics are checked against the frozen source.

#pragma once
#include <vector>
#include <cstddef>
struct NLLocalArchive {
  size_t capacity = 0;
  long long inserts = 0;
  std::vector<std::vector<double>> vectors;
  std::vector<double> fitness;
  template <class RNG>
  // Implement insert for this module; retain its input/output contract, iteration order
  // and state updates.
  void insert(const double *parent, int dimension, double fit, RNG draw) {
    if (!capacity)
      return;
    size_t slot = vectors.size();
    if (slot < capacity) {
      vectors.emplace_back();
      fitness.push_back(fit);
    } else {
      slot = draw() % capacity;
      size_t counter = 0;
      while (fitness[slot] < fit) {
        slot = draw() % capacity;
        if (++counter == capacity)
          break;
      }
    }
    vectors[slot].assign(parent, parent + dimension);
    fitness[slot] = fit;
    ++inserts;
  }
};
