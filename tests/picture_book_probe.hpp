#pragma once

#include <vector>

#include "../game/book/picture_book.hpp"

namespace picture_book_test {

using namespace spectrobes;

inline void testPictureBook() {
    Collection collection;
    collection.addSpecies(2);
    collection.addSpecies(107);
    PictureBook book(collection, {false, false, true, false, false, true, false});
    auto play = [&](PictureBook::Input input = {}) { book.update(input, [](auto) {}); };
    auto wait = [&](int frames) { while (frames--) play(); };
    auto drag = [&](int x, int y, int toX, int toY) {
        play({true, false, x, y});
        play({false, false, toX, toY});
        play({false, true, toX, toY});
    };
    wait(20);
    assert(book.step() == PictureBook::Step::choosing && book.page() == PictureBook::families);

    // Nobody of the first family is known, so it cannot be opened.
    drag(24, 72, 128, 16);
    assert(book.step() == PictureBook::Step::choosing && !book.dragging());
    // The bar and the arrows scroll the list.
    play({true, false, 250, 100});
    assert(book.scroll() == 40);
    play({false, true, 250, 100});
    play({true, false, 250, 186});
    assert(book.scroll() == 48);
    play({false, true, 250, 186});

    // The second page has the two special forms that the player owns.
    play({true, false, 36, 24});
    wait(40);
    assert(book.page() == PictureBook::specials && book.scroll() == 0 && book.specialsShown() == 2);
    drag(72, 72, 128, 16);
    play();
    assert(book.closed() && book.choice().page == PictureBook::specials && book.choice().entry == 5);

    // Leaving while a page turns does not work, not even later.
    PictureBook stuck(collection, {true});
    auto leave = [&] { stuck.update({false, false, 0, 0, true}, [](auto) {}); };
    stuck.update({}, [](auto) {});
    leave();
    assert(stuck.step() == PictureBook::Step::leaving);
    for (int i = 0; i < 60; ++i) leave();
    assert(stuck.step() == PictureBook::Step::choosing && !stuck.closed());

    // The book opens where it was left, but goes back to the start at once.
    PictureBook again(collection, {}, {PictureBook::families, 1, 80, 40});
    assert(again.scroll() == 40 && again.namesScroll() == 80);
    for (int i = 0; i < 20; ++i) again.update({}, [](auto) {});
    assert(again.scroll() == 0 && again.namesScroll() == 0);
}

#ifdef REFERENCE_TEST
extern "C" PictureBook* bookCreate(const uint32_t* known, const uint8_t* owned, const int* last) {
    Collection collection;
    std::copy_n(known, collection.known.size(), collection.known.begin());
    std::array<bool, PictureBook::specialCount> forms{};
    for (unsigned i = 0; i < forms.size(); ++i) forms[i] = owned[i] != 0;
    return new PictureBook(collection, forms, {PictureBook::Page(last[0]), 0, int16_t(last[1]), int16_t(last[2])});
}
extern "C" void bookDestroy(PictureBook* book) { delete book; }
// Pressed, released, x, y and back. Returns the number of sounds.
extern "C" int bookUpdate(PictureBook* book, const int* in, uint8_t* sounds) {
    int count = 0;
    book->update({bool(in[0]), bool(in[1]), in[2], in[3], bool(in[4])}, [&](auto sound) { sounds[count++] = uint8_t(sound); });
    return count;
}
extern "C" void bookRead(const PictureBook* book, int* out) {
    for (int value : {int(book->step()), int(book->page()), int(book->dragging()), int(book->opens()), int(book->overBox()),
                      int(book->selected()), book->scroll(), book->namesScroll(), int(book->closed()), int(book->choice().entry),
                      int(book->choice().page), int(book->choice().names), int(book->choice().list)})
        *out++ = value;
}
#endif

} // namespace picture_book_test
