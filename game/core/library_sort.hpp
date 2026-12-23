#pragma once

#include <utility>
#include <vector>

// 0205715C: the library's quicksort, as the game calls it on arrays of
// pointers. The middle element is the pivot, moved to the front; a Hoare
// partition follows; the larger part waits on the stack, so the smaller one is
// sorted first. `compare(a, b)` is negative, zero or positive like strcmp. Items
// that compare equal end up in the order these steps leave them, which the
// game's results depend on.
namespace spectrobes {

template<class T, class Compare>
void librarySort(T* items, int count, Compare compare) {
    if (count <= 1) return;
    std::vector<std::pair<int, int>> ranges{{0, count - 1}};
    while (!ranges.empty()) {
        const int low = ranges.back().first, high = ranges.back().second;
        ranges.pop_back();
        if (high - low == 1) {
            if (compare(items[low], items[high]) > 0) std::swap(items[low], items[high]);
            continue;
        }
        std::swap(items[low + (high - low) / 2], items[low]);
        int i = low + 1, j = high;
        for (;;) {
            while (i < high && compare(items[i], items[low]) < 0) ++i;
            while (compare(items[j], items[low]) > 0) --j;
            if (i >= j) break;
            std::swap(items[i++], items[j--]);
            if (i > j) break;
        }
        std::swap(items[low], items[j]);
        const bool leftLarger = j - low > high - j;
        const auto pushLeft = [&] { if (low < j - 1) ranges.push_back({low, j - 1}); };
        const auto pushRight = [&] { if (j + 1 < high) ranges.push_back({j + 1, high}); };
        if (leftLarger) pushLeft(), pushRight();
        else pushRight(), pushLeft();
    }
}

} // namespace spectrobes
