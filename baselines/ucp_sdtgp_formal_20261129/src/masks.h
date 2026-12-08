// Deterministic per-generation feature masks: sample 25 unique coordinates from each of
// four scheduling blocks. Publication cleanup only; executable semantics are checked
// against the frozen source.

#pragma once
#include <array>
#include <algorithm>
#include <random>
#include <stdexcept>
#include <vector>
using Mask100 = std::array<int, 100>;
// Implement make_masks for this module; retain its input/output contract, iteration
// order and state updates.
inline std::vector<Mask100> make_masks(int t, int o, int rank, int rounds, int seed) {
  if (t < 25 || o < 25)
    throw std::logic_error("block shorter than 25");
  std::seed_seq seq{seed, rank, 100, 25};
  std::mt19937 rng(seq);
  std::vector<Mask100> masks(rounds);
  for (auto &m : masks) {
    int offset = 0;
    for (int b = 0; b < 4; ++b) {
      const int len = b < 2 ? t : o;
      auto begin = m.begin() + 25 * b;
      for (int j = 0; j < 25; ++j) {
        int i;
        do {
          i = offset + std::uniform_int_distribution<int>(0, len - 1)(rng);
        } while (std::find(begin, begin + j, i) != begin + j);
        begin[j] = i;
      }
      std::sort(begin, begin + 25);
      offset += len;
    }
  }
  return masks;
}
