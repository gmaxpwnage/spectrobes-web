#pragma once

#include <cstddef>
#include <optional>

namespace spectrobes {

// The save keeps fossils and Spectrobes in fixed lists without holes.

// 02012D80. The first free place, or nothing when the list is full. The search
// strides forward by (size - 1) / 16 records until it lands on a blank one or
// passes the end, then walks back to the last record in use.
template<class List, class Blank>
std::optional<std::size_t> freePlace(const List& list, Blank&& blank) {
    const std::size_t last = list.size() - 1;
    std::size_t place = 0;
    while (place <= last && !blank(list[place])) place += last / 16;
    if (place > last) {
        if (!blank(list[last])) return {};
        place = last;
    }
    while (place && blank(list[place - 1])) --place;
    return place;
}

// 02012930. The records after `place` move up until the first blank one. The
// original builds its blank fossil on the stack without clearing it first, so
// the upper four flag bits can keep old contents. They are zero here.
template<class List, class Blank>
bool removeRecord(List& list, std::size_t place, Blank&& blank) {
    if (place >= list.size()) return false;
    for (; place + 1 < list.size() && !blank(list[place + 1]); ++place) list[place] = list[place + 1];
    list[place] = {};
    return true;
}

} // namespace spectrobes
