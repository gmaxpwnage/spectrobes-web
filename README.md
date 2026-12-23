# Spectrobes for the web

A reconstruction of Spectrobes (Nintendo DS, USA) in handwritten C++ that runs in the browser. It does not emulate the console or run the original program.

[Play it here](https://gmaxpwnage.github.io/spectrobes-web/). You need your own cartridge dump of the USA version (ASUE, SHA-1 `114121829efdb64d4cc8cb178f0af1a32cdfe30a`). Graphics, text, models and sound come from that file while you play. The file stays on your device, and neither this repository nor the site contains any of it.

## What works

- The single-player game from the logos to the credits: story, planets, excavation, awakening, the lab and incubator, battles with Ultimates, courses, shops, the card reader and all menus.
- Films, music, sound effects and voices.
- Your microphone, for blowing dust away and calling Spectrobes. The browser asks for it the first time the game listens. The sound stays on your device. The page has a level meter and a sensitivity slider.
- Saved games, kept in the browser. Clearing the site's data removes them.
- Optional picture improvements: 4x MSAA, filtered textures and colors without banding. "Steady characters" removes twitches in sprites and makes Rallen walk where the original moves him in a jump. With all of them off, the game looks like the original.

## What is missing

- Trades, duels and tournaments between two consoles. Their rules are recovered, but nothing connects two players.
- Nintendo Wi-Fi, whose servers are closed.
- Savestates, and buttons on the page for phones.

The story was tested event by event, and nobody has played it from start to finish in one sitting yet. Please report what breaks.

## Controls

| Key | Button |
| --- | --- |
| Arrow keys | Control pad |
| X, Z | A, B |
| S, A | X, Y |
| Q, W | L, R |
| Enter, Shift | Start, Select |
| B | Blow into the microphone, without a real one |
| Mouse or finger on the lower screen | Stylus |

## Building

With Emscripten 4.0.23 on the path:

```sh
bash app/build.sh
python -m http.server 8123 --bind 127.0.0.1
```

Then open http://localhost:8123/build/app/. On this address the page uses a `Spectrobes.nds` in the checkout at once. The build needs no cartridge.

Each push to main runs the tests that need no cartridge, builds the game and publishes it on GitHub Pages.

## Source

- `game/` holds the recovered game. `engine.hpp` leads from scene to scene. Each part of the game has a folder with its rules and its screens, such as `title`, `planets`, `map`, `excavation`, `battle` and `incubator`. `core`, `console`, `graphics`, `sound` and `save` hold what they share.
- `app/` holds the player: the page, the WebGL2 renderer, and the input, microphone and sound of the browser.
- `tests/` compares the recovered code with the original, which runs in an ARM emulator with your cartridge. There are 442 comparisons. The [reconstruction log](docs/decompilation.md) explains how to run them, and lists the recovered functions and their addresses.
- `port/` and `site/` hold the [earlier player](port/README.md), which ran the original program through ndsrecomp. It is no longer published.

Upstream notices are in LICENSE, LICENSE-GPL, LICENSE-MIT and THIRD_PARTY_ATTRIBUTION.md.
