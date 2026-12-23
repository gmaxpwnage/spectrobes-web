# Spectrobes web player

[Open the player](https://gmaxpwnage.github.io/spectrobes-web/) and select a local Spectrobes USA cartridge dump (ASUE, SHA-1 `114121829efdb64d4cc8cb178f0af1a32cdfe30a`). The page checks the file on the device, opens the corresponding WebAssembly package, and boots with FreeBIOS and generated firmware. The file picker does not upload the ROM.

The browser runs ndsrecomp’s generated ARM9 and ARM7 code banks, interpreter, and software renderer in a dedicated Web Worker. The player samples the latest keyboard and pointer input before each frame and keeps only one frame in flight. The main thread handles Canvas and Web Audio. Browser storage keeps the cartridge save on the same origin. Clearing site data removes that save. Wireless play is disabled.

## Decompilation

The [reconstruction log](docs/decompilation.md) tracks recovered functions, ARM9 addresses, tests and outstanding work. Handwritten C++ in `game/` runs independently of the player. The web build currently uses portions of the excavation module alongside ndsrecomp. Run the native tests without a ROM or DS runtime using the commands in the log.

The program in `app/` runs recovered scenes on their own in the browser, from the logos through the story to the credits, with sound. Only the wireless and Wi-Fi modes are missing. It is not part of the deployed site. Build and open it with the commands under "Running the recovered code" in the log.

## Source and deployment

The port targets [ndsrecomp commit 1071ea7](https://github.com/RetroPortingToolKit/ndsrecomp/tree/1071ea7286af3ebf04912fcbf1019307c07cc3b1) with Emscripten 4.0.23. The port directory contains the engine patch and cartridge-specific generation and packaging tools. Each push to main verifies the generated web assets and deploys the site directory to GitHub Pages through Actions. The workflow needs no ROM or build secret.

The package contains gzip-compressed WebAssembly sealed with AES-GCM using a key derived from the local cartridge bytes. The repository excludes the cartridge, extracted images and generated C. For a local rebuild, use Python 3.12+, ndspy 4.2.0, Git, CMake, Ninja, a native C++ compiler, Node.js, and the activated Emscripten SDK. Run `bash port/build.sh /path/to/Spectrobes.nds` from this checkout on Linux. The script uses a fresh build directory.

## Performance checks

During excavation the browser build accelerates the 224×192 progress scan, 15×15 brush stamps, debris slot search and texture uploads. The game stamps the brush repeatedly between touch samples, so rapid circular motion can be much more expensive than a slow stroke. These routines process a row or cell per emulated cycle to help the game finish an update before vertical blank. This intentionally changes ARM9 timing during digging. The fast paths check the live instructions and memory mappings, and stop at device deadlines. The player keeps the normal DS display and audio clock.

Run `node port/bench-dig.mjs Spectrobes.nds path/to/excavation-state.gz` with a compatible local gzip savestate taken while the drill is selected. The replay sweeps the lower screen twice without writing saves. It compares consecutive touch-screen buffers over 260 frames after warmup. A high emulator frame rate can still produce jerky movement if many of those images repeat. The digest covers the touch screen and stereo output. Only compare digests from the same starting snapshot.

Append `--rings` to hold the stylus down for repeated concentric circles centered at (112, 96). The test makes two revolutions at each radius from 82 to 34 pixels, taking 15 emulated frames per turn. It reports six consecutive 60-frame windows so brief slowdowns are visible.

Run `node port/bench-title.mjs Spectrobes.nds` from the repository root. The benchmark boots with an empty save, skips the opening movie, taps the title screen and measures engine time before, during and after the transition. Compare the video and audio hashes across builds to check for changes in playback. Timing excludes browser rendering and audio playback.

Upstream notices are in LICENSE, LICENSE-GPL, LICENSE-MIT and THIRD_PARTY_ATTRIBUTION.md.
