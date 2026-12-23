# The earlier player

Before the game was recovered, the site ran the original program: ndsrecomp's generated ARM9 and ARM7 code, its interpreter and its software renderer, compiled to WebAssembly. `port/` builds that player and `site/` holds it. It is no longer published.

To open it, serve the checkout with `python -m http.server 8123 --bind 127.0.0.1` and open http://localhost:8123/site/. It has savestates, buttons on the page and microphone input, which the recovered game does not have. The two keep their saved games apart.

## Building

The port targets [ndsrecomp commit 1071ea7](https://github.com/RetroPortingToolKit/ndsrecomp/tree/1071ea7286af3ebf04912fcbf1019307c07cc3b1) with Emscripten 4.0.23. This directory contains the engine patch and cartridge-specific generation and packaging tools. The package contains gzip-compressed WebAssembly sealed with AES-GCM using a key derived from the cartridge bytes. The repository excludes the cartridge, extracted images and generated C.

Use Python 3.12+, ndspy 4.2.0, Git, CMake, Ninja, a native C++ compiler, Node.js, and the activated Emscripten SDK. Run `bash port/build.sh /path/to/Spectrobes.nds` from the checkout on Linux. The script uses a fresh build directory. `sha256sum -c web-assets.sha256` checks the files in `site/`.

## Performance checks

During excavation the browser build accelerates the 224×192 progress scan, 15×15 brush stamps, debris slot search and texture uploads. The game stamps the brush repeatedly between touch samples, so rapid circular motion can be much more expensive than a slow stroke. These routines process a row or cell per emulated cycle to help the game finish an update before vertical blank. This intentionally changes ARM9 timing during digging. The fast paths check the live instructions and memory mappings, and stop at device deadlines. The player keeps the normal DS display and audio clock.

Run `node port/bench-dig.mjs Spectrobes.nds path/to/excavation-state.gz` with a compatible local gzip savestate taken while the drill is selected. The replay sweeps the lower screen twice without writing saves. It compares consecutive touch-screen buffers over 260 frames after warmup. A high emulator frame rate can still produce jerky movement if many of those images repeat. The digest covers the touch screen and stereo output. Only compare digests from the same starting snapshot.

Append `--rings` to hold the stylus down for repeated concentric circles centered at (112, 96). The test makes two revolutions at each radius from 82 to 34 pixels, taking 15 emulated frames per turn. It reports six consecutive 60-frame windows so brief slowdowns are visible.

Run `node port/bench-title.mjs Spectrobes.nds` from the repository root. The benchmark boots with an empty save, skips the opening movie, taps the title screen and measures engine time before, during and after the transition. Compare the video and audio hashes across builds to check for changes in playback. Timing excludes browser rendering and audio playback.
