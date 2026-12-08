# Spectrobes web player

[Open the player](https://gmaxpwnage.github.io/spectrobes-web/) and select a local Spectrobes USA cartridge dump (ASUE, SHA-1 `114121829efdb64d4cc8cb178f0af1a32cdfe30a`). The page checks the file on the device, opens the corresponding WebAssembly package, and boots with FreeBIOS and generated firmware. The file picker does not upload the ROM.

The browser runs ndsrecomp’s generated ARM9 and ARM7 code banks alongside its interpreter. The port uses a single-threaded software renderer, Canvas, keyboard and pointer input, and Web Audio. Browser storage keeps the cartridge save on the same origin. Clearing site data removes that save. Wireless play is disabled.

## Source and deployment

The port targets [ndsrecomp commit 1071ea7](https://github.com/RetroPortingToolKit/ndsrecomp/tree/1071ea7286af3ebf04912fcbf1019307c07cc3b1) with Emscripten 4.0.23. The port directory contains the engine patch and cartridge-specific generation and packaging tools. Each push to main verifies the generated web assets and deploys the site directory to GitHub Pages through Actions. The workflow needs no ROM or build secret.

The package contains gzip-compressed WebAssembly sealed with AES-GCM using a key derived from the local cartridge bytes. The repository excludes the cartridge, extracted images and generated C. For a local rebuild, use Python 3.12+, ndspy 4.2.0, Git, CMake, Ninja, a native C++ compiler, Node.js, and the activated Emscripten SDK. Run `bash port/build.sh /path/to/Spectrobes.nds` from this checkout on Linux. The script uses a fresh build directory.

Upstream notices are in LICENSE, LICENSE-GPL, LICENSE-MIT and THIRD_PARTY_ATTRIBUTION.md.
