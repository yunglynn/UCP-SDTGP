// Stable sequence decoding and representable random-key writeback for QPHH actions.
// Publication cleanup only; executable semantics are checked against the frozen source.

#pragma once
#include <algorithm>
#include <vector>

namespace qphh_sequence {
// Match SortUnitKeyIndices: counting sort, preserving token ID at ties.
// Implement decode for this module; retain its input/output contract, iteration order
// and state updates.
inline std::vector<int> decode(const double *keys, int count) {
  std::vector<int> offsets(65536), order(count);
  auto bucket = [&](int i) { return static_cast<int>(keys[i] * 65535.0); };
  for (int i = 0; i < count; ++i)
    ++offsets[bucket(i)];
  int start = 0;
  for (int &offset : offsets) {
    int frequency = offset;
    offset = start;
    start += frequency;
  }
  for (int i = 0; i < count; ++i)
    order[offsets[bucket(i)]++] = i;
  return order;
}

// Each token-ID descent requires a new bucket. Commit only if the complete
// permutation fits. Interior keys avoid rounding onto a bucket boundary.
// Implement encode for this module; retain its input/output contract, iteration order
// and state updates.
inline bool encode(const std::vector<int> &order, double *keys) {
  int descents = 0;
  for (size_t i = 1; i < order.size(); ++i)
    if (order[i - 1] > order[i] && ++descents > 65535)
      return false;
  int bucket = 0;
  for (size_t i = 0; i < order.size(); ++i) {
    if (i && order[i - 1] > order[i])
      ++bucket;
    keys[order[i]] = bucket == 65535 ? 1.0 : (bucket + 0.5) / 65535.0;
  }
  return true;
}

// Implement insert for this module; retain its input/output contract, iteration order
// and state updates.
inline void insert(std::vector<int> &order, int from, int gap) {
  auto p = order.begin();
  if (from < gap)
    std::rotate(p + from, p + from + 1, p + gap);
  else if (gap < from)
    std::rotate(p + gap, p + from, p + from + 1);
}
} // namespace qphh_sequence
