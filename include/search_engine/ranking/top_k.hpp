#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

namespace search_engine {

// Selects the top-k elements of `items` under the strict weak ordering `better`
// (better(a, b) == true means a should be ranked ahead of b), without fully
// sorting the input.
//
// A bounded min-heap of size k is maintained: its root is always the weakest
// of the k items kept so far, so each of the remaining n - k candidates only
// needs one comparison against the root instead of being placed into a fully
// sorted order. That brings result selection from O(n log n) down to
// O(n log k), which matters once n (matching documents) is much larger than
// k (results actually requested).
template <typename T, typename Better>
std::vector<T> selectTopK(std::vector<T> items, std::size_t top_k, Better better) {
  if (top_k == 0 || items.empty()) {
    return {};
  }
  if (items.size() <= top_k) {
    std::sort(items.begin(), items.end(), better);
    return items;
  }

  std::vector<T> heap(items.begin(), items.begin() + static_cast<std::ptrdiff_t>(top_k));
  std::make_heap(heap.begin(), heap.end(), better);

  for (std::size_t i = top_k; i < items.size(); ++i) {
    if (better(heap.front(), items[i])) {
      // The current worst kept result still beats this candidate; skip it.
      continue;
    }
    std::pop_heap(heap.begin(), heap.end(), better);
    heap.back() = std::move(items[i]);
    std::push_heap(heap.begin(), heap.end(), better);
  }

  std::sort(heap.begin(), heap.end(), better);
  return heap;
}

} // namespace search_engine
