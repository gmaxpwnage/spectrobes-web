#pragma once

#include "card.hpp"

namespace spectrobes {

// What the card scene says while the player reads cards (020A5A6C, `Seq_Card`).
// The card reader in card.hpp handles the taps. This part shows the texts, asks
// for another card, saves the prizes and leaves.
class CardScene {
public:
    enum class State {
        checkingStorage,  // Is there room for another Spectrobe?
        storageFull, askLeave, reading,
        refused, notACard,
        found, revealing, whitening, showing, askAgain,
        noPrize, explained, saving, saveWaiting, failed, leaving
    };
    // Numbers of the texts in the order of the cartridge's table (020D96E4).
    enum Text {
        tapCorners = 0, cardUsed = 3, noRoomLeft = 4, leaveQuestion = 5, storageNowFull = 6, wrongCard = 8,
        againQuestion = 10, nothingWon = 19, notYetKnown = 20, alreadyOwned = 21, savingNow = 22,
        saveUnreadable = 23, saveFailure = 25, notSaved = 27, noText = 28
    };
    enum class SaveResult { busy, done, broken, unavailable };

    struct Input {
        bool pressed = false;   // The pen, in this frame.
        bool accept = false;    // Button A.
        bool back = false;      // Button B.
        bool anyButton = false; // Any button but Start and Select.
        bool side = false;      // Left or right.
    };

    static constexpr int frameTime = 167;  // Tenths of a millisecond.
    static constexpr int choiceSound = 1, acceptSound = 2, backSound = 3, savedSound = 8, shineSound = 152;
    static constexpr int quietMusic = 4, prizeMusic = 49, otherMusic = 53;

    // Takes the result of reading the save.
    explicit CardScene(SaveResult loaded = SaveResult::done) {
        if (loaded != SaveResult::done) fail(loaded, saveUnreadable);
    }

    State current() const { return state; }
    int text() const { return shownText; }
    // Both answers stand next to each other while the scene asks something.
    bool answersVisible() const { return answers; }
    bool yes() const { return chosenYes; }
    int timeLeft() const { return time; }

    // After the reader has found a card. `won` tells whether it gave a prize.
    void foundCard(CardResult cardResult) {
        state = State::found;
        time = 3333;
        result = cardResult;
        if (result == CardResult::given) unsaved = true;
    }
    void refusedCard() {
        state = State::refused;
        time = 0;
    }
    // The text makes room as soon as the first hole is tapped.
    void firstTap() { say(noText); }

    template<class Host>
    void update(const Input& input, Host&& host) {
        const bool tapped = input.accept || input.pressed;
        const bool anything = input.anyButton || input.pressed;
        switch (state) {
        case State::checkingStorage:
            if (host.hasRoom()) {
                state = State::reading;
            } else {
                say(noRoomLeft);
                state = State::storageFull;
            }
            break;
        case State::storageFull:
            if (!anything) break;
            ask(leaveQuestion, false);
            state = State::askLeave;
            break;
        case State::askLeave:
            choose(input, host);
            if (!input.accept) break;
            if (chosenYes) leaveRequested = true;
            else restart(host);
            break;

        case State::reading:
            if (!input.back) break;
            leaveRequested = true;
            host.sound(backSound);
            break;
        case State::refused:
            time += frameTime;
            if (time <= 20000) break;
            say(wrongCard);
            state = State::notACard;
            break;
        case State::notACard:
        case State::explained:
            if (tapped) restart(host);
            break;

        case State::found:
            time -= frameTime;
            if (time > 0) break;
            if (result == CardResult::given) {
                time = 54175;
                state = State::revealing;
            } else {
                time = 0;
                say(nothingWon);
                state = State::noPrize;
            }
            host.sound(shineSound);
            break;
        case State::noPrize:
            if (!anything) break;
            say(explanation());
            state = State::explained;
            break;

        case State::revealing:
            time -= frameTime;
            // The player can shorten it after one and a half seconds.
            if (time >= 40000 || (time > 0 && !anything)) break;
            time = 0;
            state = State::whitening;
            host.stopSound(shineSound);
            host.fadeToWhite();
            break;
        case State::whitening:
            if (host.fading()) break;
            state = State::showing;
            host.fadeFromWhite();
            host.showPrize();
            break;
        case State::showing:
            if (!host.playing(otherMusic) || !host.playing(prizeMusic)) host.playMusic(quietMusic);
            if (!anything) break;
            if (!host.playing(quietMusic)) host.stopMusic();
            host.playMusic(quietMusic);
            ask(againQuestion, true);
            state = State::askAgain;
            break;
        case State::askAgain:
            choose(input, host);
            if (!input.accept) break;
            if (chosenYes) restart(host);
            else leaveRequested = true;
            host.sound(acceptSound);
            break;

        case State::saving:
            say(savingNow);
            state = State::saveWaiting;
            host.startSaving();
            break;
        case State::failed:
            // The last text stays until the player turns the DS off.
            if (tapped && pagesLeft) --pagesLeft, ++shownText;
            break;
        case State::saveWaiting:
        case State::leaving:
            break;
        }
    }

    // 020A6090 runs on its own, before the states of the next frame.
    void handleLeaving() {
        if (!leaveRequested) return;
        leaveRequested = false;
        // Without a new prize there is nothing to save.
        state = unsaved ? State::saving : State::leaving;
    }

    // 020A60EC runs on its own as well, once saving has begun.
    template<class Host>
    void handleSaving(SaveResult saved, Host&& host) {
        if (state != State::saveWaiting || saved == SaveResult::busy) return;
        if (saved == SaveResult::done) {
            state = State::leaving;
            host.sound(savedSound);
        } else {
            fail(saved, notSaved);
        }
    }

private:
    void say(int number) {
        shownText = number;
        answers = false;
    }
    void ask(int number, bool answer) {
        shownText = number;
        answers = true;
        chosenYes = answer;
    }

    // 020A61E0
    void fail(SaveResult how, int brokenText) {
        const bool unavailable = how == SaveResult::unavailable;
        shownText = unavailable ? int(saveFailure) : brokenText;
        pagesLeft = unavailable ? 1 : 0;
        state = State::failed;
    }

    // 020A9D64
    template<class Host>
    void choose(const Input& input, Host&& host) {
        if (!input.side) return;
        chosenYes = !chosenYes;
        host.sound(choiceSound);
    }

    // 020A5F24
    template<class Host>
    void restart(Host&& host) {
        say(tapCorners);
        time = 0;
        state = State::reading;
        host.stopSound(shineSound);
    }

    int explanation() const {
        switch (result) {
        case CardResult::used: return cardUsed;
        case CardResult::storageFull: return storageNowFull;
        case CardResult::tooEarly: return notYetKnown;
        default: return alreadyOwned;
        }
    }

    State state = State::checkingStorage;
    CardResult result = CardResult::used;
    int time = 0, shownText = tapCorners, pagesLeft = 0;
    bool unsaved = false, answers = false, chosenYes = false, leaveRequested = false;
};

} // namespace spectrobes
