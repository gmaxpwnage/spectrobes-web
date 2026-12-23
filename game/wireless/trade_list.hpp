#pragma once

#include "../save/collection.hpp"
#include "../core/library_sort.hpp"
#include "../map/transition.hpp"
#include "../core/resources.hpp"

// ASUE overlay 7, trade offer lists in the programs 020E5BC0 and 020E4E58.
// Only the tests translate source indices to guest pointers.
namespace spectrobes {

struct TradeList {
    enum class Category { spectrobes, parts, fossils };
    enum class Order { family, species, element, level };
    struct Entry {
        int species = 0, element = 0, color = 0, quantity = 0;
        int source = 0; // Index in storage, the part counters or the fossil case.
        int rank = 0;   // Tie breaker, or the part number or fossil flag.
        int quality = 0;
    };
    Category category;
    Order order = Order::family;
    std::vector<Entry> entries;

    explicit TradeList(Category category) : category(category) {}

    // 020B6854. The scene stores a separate capacity and scroll range for
    // each category.
    int capacity() const {
        switch (category) {
        case Category::spectrobes: return 256;
        case Category::parts: return 138;
        case Category::fossils: return 99;
        }
        return 0;
    }
    int scrollEnd() const {
        switch (category) {
        case Category::spectrobes: return 2344;
        case Category::parts: return 1192;
        case Category::fossils: return 808;
        }
        return 0;
    }

    // 020BD2D8, 020BD514, 020BD414, 020BD338. Storage may be absent.
    void fill(const Collection* collection, const std::array<map::Save::Fossil, 99>& fossils,
              Bytes speciesTable, Bytes partTable) {
        entries.clear();
        const auto element = [&](int species) {
            return speciesTable.half(80 * speciesTableRow(species) + 78) & 7;
        };
        for (int i = 0; i < capacity(); ++i) {
            if (category == Category::spectrobes) {
                if (!collection) break;
                const auto& record = collection->stored[i];
                if (!record.species || record.location) continue;
                entries.push_back({record.species, element(record.species), record.color, record.level,
                                   i, int(entries.size()), 0});
            } else if (category == Category::parts) {
                if (!collection || !collection->partCounts[i]) continue;
                const auto row = partTable.slice(54 * i, 54);
                const int species = row.half(2);
                entries.push_back({species, element(species), 0, collection->partCounts[i], i, (row.half(52) >> 1) & 3, 0});
            } else {
                const auto& fossil = fossils[i];
                if (fossil.id) entries.push_back({fossil.id, 0, 0, 1, i, fossil.flags & 1, fossil.value});
            }
        }
    }

    // 020BC8C0. Storage uses the previous order for ties. Parts have a
    // smaller key and fossils stay in case order.
    void sort(Order next) {
        order = next;
        if (entries.size() < 2 || category == Category::fossils) return;
        const auto key = [&](const Entry& e) {
            const int family = e.species % 100 * 10 + e.species / 100 % 10;
            if (category == Category::parts) return family * 16 + e.rank;
            switch (order) {
            case Order::family: return family * 4096 + e.rank;
            case Order::species: return e.species * 4096 + e.rank;
            case Order::element: return e.element * 4096 + e.rank;
            case Order::level: return e.rank - e.quantity * 4096;
            }
            return 0;
        };
        librarySort(entries.data(), int(entries.size()), [&](const Entry& a, const Entry& b) {
            return key(a) - key(b);
        });
        if (category == Category::spectrobes)
            for (size_t i = 0; i < entries.size(); ++i) entries[i].rank = int(i);
    }
};

} // namespace spectrobes
