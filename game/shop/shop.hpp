#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

#include "../incubator/mineral.hpp"
#include "../map/inventory.hpp"

// The four shops (ASUE, ARM9 overlay 3). Three sell battle items (02098A54),
// tools (0209A8E0) and equipment (0209C760). The fourth buys minerals from the
// player (0209FA0C). The player drags a ware to a box at the top of the screen
// and answers a question.
namespace spectrobes {

enum class ShopKind : uint8_t { items, tools, equipment, minerals };

struct Ware {
    int16_t id = 0; // 0 marks an empty place.
    int32_t price = 0;
    int16_t count = 0;    // How many minerals the player has.
    bool bought = false;  // Tools and equipment are sold once.
    bool keepsake = false; // This mineral cannot be sold.
};

class Shop {
public:
    enum class Step : uint8_t { start, choose, check, ask, tell, leave, closed };
    enum class Message : uint8_t { none, question, tooExpensive, tooMany, notForSale };

    struct Input {
        bool pressed = false, released = false; // The pen, in this frame.
        int x = 0, y = 0;
        bool accept = false, back = false, left = false, right = false;
    };

    static constexpr int tileSize = 48, columns = 5, places = 64;
    static constexpr int scrollLimit = 528;
    static constexpr int32_t mostMoney = 1 << 24;

    explicit Shop(ShopKind kind) : kind(kind), pages(kind == ShopKind::equipment ? 4 : 1) { tabs[0].opens = true; }

    void stock(unsigned page, const std::vector<Ware>& wares) {
        auto& places = pages[page].wares;
        places.fill({});
        std::copy_n(wares.begin(), std::min(wares.size(), places.size()), places.begin());
    }

    Step step() const { return current; }
    Message message() const { return shownMessage; }
    unsigned page() const { return shownPage; }
    int scroll() const { return scrolled; }
    bool selected() const { return chosen; }
    bool dragging() const { return held; }
    int amount() const { return number; }
    bool yes() const { return cursorOnYes; }
    // The ware that the top screen describes.
    std::function<void(int)> sound = [](int) {};
    static constexpr int pickSound = 1, acceptSound = 2, cancelSound = 3, refuseSound = 11;

    const Ware& ware() const { return pages[shownPage].current(); }
    const Ware& place(unsigned index) const { return pages[shownPage].wares[index]; }
    // The price in the question. If the player has room for fewer items than
    // they asked for, this still names the price of all of them.
    int32_t quoted() const { return quote; }
    // For the pictures
    std::optional<uint8_t> selectedPlace() const { return pages[shownPage].selected; }
    unsigned wanted() const { return wantedPage; }
    int32_t onePrice() const { return price; }
    int32_t allPrice() const { return total; }
    int box() const { return boxNumber; }
    bool aboveBox() const { return overBox; }
    bool holdsBought() const { return pressedBought; }
    bool slides() const { return sliding; }
    bool lockedNow() const { return locked; }
    bool tabMoving(unsigned i) const { return tabs[i].moving; }
    bool tabRaised(unsigned i) const { return tabs[i].raised; }

    // Once per frame. A scene runs the parts one by one, with its pictures in between.
    void update(const Input& input, map::Save& save, int32_t& money) {
        advance(input, save, money);
        movePen(input);
        pressBack(input);
        if (kind == ShopKind::equipment)
            for (unsigned i = 0; i < tabs.size(); ++i) moveTab(i, input);
        if (kind == ShopKind::minerals) {
            moveSlider(input);
            for (unsigned i = 0; i < 2; ++i) pressArrow(i, input);
        }
    }

    // 020AE334, 020AE550, 020AE778 and 020AEAE8 list the steps.
    void advance(const Input& input, map::Save& save, int32_t& money) {
        switch (current) {
        case Step::start:
            price = total = 0;
            if (severalAtOnce()) number = 0, boxNumber = 0;
            shownMessage = Message::none;
            chosen = cursorOnYes = false;
            current = Step::choose;
            break;
        case Step::check:
            shownMessage = check(save, money);
            current = shownMessage == Message::question ? Step::ask : Step::tell;
            if (current == Step::tell) sound(refuseSound);
            break;
        case Step::ask:
            if (const auto reply = answer(input)) {
                if (*reply) trade(save, money);
                current = Step::start;
            }
            break;
        case Step::tell:
            if (input.pressed) current = Step::start;
            break;
        case Step::leave:
            if (++leaveFrames >= 60) current = Step::closed;
            break;
        case Step::choose:
        case Step::closed:
            break;
        }
    }

    // 0209A13C, 0209BEB8, 0209E970 and 020A1AA4
    void movePen(const Input& input) {
        if (busy()) return;
        if (held) {
            if (input.released) {
                if (overBox && current == Step::choose) current = Step::check, sound(acceptSound);
                else {
                    chosen = false, price = total = 0;
                    if (severalAtOnce()) boxNumber = 0;
                }
                held = overBox = false;
            } else {
                overBox = hover(input.x, input.y);
            }
        } else if (pressedBought && input.released) {
            chosen = pressedBought = false, price = 0;
            if (kind == ShopKind::equipment) total = 0;  // The shop for tools forgets this.
        }
        if (input.pressed && shownPage == wantedPage) choose(input.x, input.y);
    }

    // 02096C60
    void pressBack(const Input& input) {
        if (busy() || penInUse()) return;
        const bool hit = input.pressed && input.x >= 208 && input.x <= 256 && input.y >= 0 && input.y <= 24;
        if (!hit && !input.back) return;
        locked = true;
        current = Step::leave;
        sound(cancelSound);
    }

    // 0209EC30. A tab takes eight frames up or down.
    void moveTab(unsigned index, const Input& input) {
        auto& tab = tabs[index];
        auto start = [&] { tab.moving = true, tab.frames = 0; };
        if (tab.moving) {
            if (++tab.frames < 8) return;
            tab.moving = false;
            tab.raised = !tab.raised;
            if (tab.raised) shownPage = wantedPage = uint8_t(index);
            locked = false;
            return;
        }
        if (tab.opens) {
            tab.opens = false;
            start();
            locked = true;
        } else if (index == shownPage) {
            if (tab.seen != wantedPage) start();
        } else if (tab.seen == wantedPage && !busy() && input.pressed &&
                   std::abs(input.x - int(23 + 25 * index)) <= 13 && std::abs(input.y - 17) <= 13) {
            start();
            wantedPage = uint8_t(index);
            locked = true;
            sound(pickSound);
        }
        tab.seen = wantedPage;
    }

    // 020A1904
    void moveSlider(const Input& input) {
        if (busy()) return;
        if (sliding && input.released) {
            sliding = false;
            return;
        }
        if (!sliding)
            sliding = input.pressed && input.x >= 242 && input.x < 254 && input.y >= 54 && input.y < 184;
        if (sliding) scrolled = std::min((std::clamp(input.y - 12, 54, 160) - 54) * 5, scrollLimit);
    }

    // 020A17C4. Goes to the next full row. This works during a question too.
    bool pressArrow(unsigned which, const Input& input) {
        const int top = which ? 183 : 46;
        if (!input.pressed || penInUse() || input.x < 242 || input.x > 258 || input.y < top || input.y > top + 8) return false;
        const int beyond = scrolled % tileSize;
        scrolled += which ? tileSize - beyond : -(beyond ? beyond : tileSize);
        scrolled = std::clamp(scrolled, 0, scrollLimit);
        sound(pickSound);
        return true;
    }

private:
    struct Page {
        std::array<Ware, places> wares{};
        std::optional<uint8_t> selected = 0; // Empty after the last one is sold.
        const Ware& current() const {
            static constexpr Ware nothing{};
            return selected ? wares[*selected] : nothing;
        }
    };
    // Dropping a ware here asks for this many.
    struct Box {
        int x, amount;
        bool contains(int px, int py) const { return px >= x && px < x + 32 && py >= 4 && py < 36; }
    };
    // A raised tab belongs to the open page.
    struct Tab {
        bool opens = false, moving = false, raised = false;
        uint8_t frames = 0, seen = 0;
    };

    ShopKind kind;
    std::vector<Page> pages;
    std::array<Tab, 4> tabs{};
    Step current = Step::start;
    Message shownMessage = Message::none;
    uint8_t shownPage = 0, wantedPage = 0;
    int scrolled = 0, leaveFrames = 0;
    int32_t price = 0, total = 0, quote = 0;
    int8_t number = 1;
    int boxNumber = 0;
    bool chosen = false, cursorOnYes = false;
    bool held = false, overBox = false, pressedBought = false, sliding = false;
    bool locked = false; // While the player leaves or a page turns.

    bool busy() const { return shownMessage != Message::none || locked; }
    bool penInUse() const { return held || pressedBought || sliding; }

    bool severalAtOnce() const { return kind == ShopKind::items || kind == ShopKind::minerals; }

    // 02098DD8, 0209AC44, 0209CAC8 and 0209FDFC
    Message check(const map::Save& save, int32_t money) {
        quote = total;
        if (kind == ShopKind::minerals) {
            if (ware().keepsake) return Message::notForSale;
            // The limit is 128, which the original takes for -128. Selling that
            // many costs money.
            number = std::min(number, int8_t(ware().count));
            quote = price * number;
            return Message::question;
        }
        if (money < total) return Message::tooExpensive;
        if (kind == ShopKind::items) {
            const auto owned = int8_t(save.party.inventory[unsigned(ware().id - 47)]);
            if (owned >= 99) return Message::tooMany;
            number = int8_t(std::min<int>(number, 99 - owned));
        }
        return Message::question;
    }

    // 02095BA8. The pen first moves the cursor and then presses the button.
    std::optional<bool> answer(const Input& input) {
        if (input.pressed) {
            const bool inRow = std::abs(input.y - 170) <= 16;
            const bool onYes = inRow && std::abs(input.x - 60) <= 16, onNo = inRow && std::abs(input.x - 180) <= 16;
            if (onYes && cursorOnYes) return sound(acceptSound), true;
            if (onNo && !cursorOnYes) return sound(cancelSound), false;
            if (onYes || onNo) cursorOnYes = onYes;
            return {};
        }
        if (input.accept) sound(cursorOnYes ? acceptSound : cancelSound);
        if (cursorOnYes ? input.right : input.left) {
            cursorOnYes = !cursorOnYes;
            return {};
        }
        if (input.accept) return cursorOnYes;
        return {};
    }

    // 02098D4C, 0209ABD8, 0209CA58 and 0209FD38
    void trade(map::Save& save, int32_t& money) {
        auto& page = pages[shownPage];
        auto& ware = page.wares[*page.selected];
        if (kind == ShopKind::minerals) {
            money = std::min(money + price * number, mostMoney);
            save.itemCounts[unsigned(ware.id - 1)] -= uint8_t(number);
            ware.count = int16_t(ware.count - number);
            if (ware.count <= 0) removeCurrent();
            return;
        }
        money -= kind == ShopKind::items ? price * number : total;
        if (kind == ShopKind::equipment) {
            save.unlocked[unsigned(ware.id - 1) / 32] |= 1u << ((ware.id - 1) % 32);
        } else {
            // The first tool comes with four uses (020AE548).
            auto& owned = save.party.inventory[unsigned(ware.id - 47)];
            if (kind == ShopKind::items) owned += uint8_t(number);
            else owned = ware.id == 62 ? 4 : 1;
        }
        ware.bought = kind != ShopKind::items;
    }

    // 0209FEF0
    void removeCurrent() {
        auto& page = pages[shownPage];
        std::move(page.wares.begin() + *page.selected + 1, page.wares.end(), page.wares.begin() + *page.selected);
        page.wares.back() = {};
        page.selected.reset();
    }

    std::optional<uint8_t> tileAt(int x, int y) const {
        if (x < 0 || x >= columns * tileSize || y < tileSize || y >= 192) return {};
        const int index = x / tileSize + columns * ((y + scrolled - tileSize) / tileSize);
        if (index >= places) return {};
        return uint8_t(index);
    }

    // 02095ED8
    void choose(int x, int y) {
        const auto tile = tileAt(x, y);
        auto& page = pages[shownPage];
        if (!tile || !page.wares[*tile].id) return;
        page.selected = tile;
        price = total = ware().price;
        chosen = true;
        sound(pickSound);
        (ware().bought ? pressedBought : held) = true;
        if (kind == ShopKind::minerals) reveal(*tile / columns);
    }

    // 02095E64
    bool hover(int x, int y) {
        static constexpr Box several[] = {{120, 1}, {72, 3}, {24, 5}};
        static constexpr Box one[] = {{104, 1}}, oneAtRight[] = {{120, 1}};
        auto drop = [&](const auto& boxes) {
            for (const auto& box : boxes) {
                if (!box.contains(x, y)) continue;
                number = int8_t(box.amount), boxNumber = int(&box - boxes);
                total = price * number;
                return true;
            }
            return false;
        };
        return severalAtOnce() ? drop(several) : kind == ShopKind::tools ? drop(one) : drop(oneAtRight);
    }

    // 02095CF4. Scrolls until the whole row is visible.
    void reveal(int row) {
        const int middle = row * tileSize + 72 - scrolled;
        if (middle < 72) scrolled -= 72 - middle;
        else if (middle > 154) scrolled += middle - 154;
    }
};

// 02011F0C. Event 191 adds the second half of the battle items.
inline std::vector<uint8_t> itemsOnSale(const map::Save& save) {
    if (save.flag(191)) return {67, 68, 69, 70, 71, 72, 73, 74, 75, 76};
    return {67, 68, 71, 72, 75};
}

// What the item table (02023674) says about an item.
inline Ware wareOnSale(ShopKind kind, uint8_t id, uint16_t price, const map::Save& save) {
    Ware ware;
    ware.id = id;
    ware.price = price;
    if (kind == ShopKind::tools) ware.bought = save.party.inventory[id - 47u] != 0;
    if (kind == ShopKind::equipment) ware.bought = save.unlocked[(id - 1) / 32] >> ((id - 1) % 32) & 1;
    return ware;
}

// 020A0DD0. Everything that the player has at least one of.
inline std::vector<Ware> mineralsToSell(const map::Save& save, const incubator::MineralTable& table) {
    std::vector<Ware> wares;
    for (uint8_t number = 1; number <= incubator::Mineral::kinds; ++number) {
        const auto count = save.itemCounts[number - 1u];
        if (!count) continue;
        const auto mineral = table[number];
        wares.push_back({number, mineral.price, count, false, mineral.keepsake});
    }
    return wares;
}

} // namespace spectrobes
