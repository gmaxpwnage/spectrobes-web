#!/usr/bin/env bash
set -euo pipefail
root=$(pwd)
rom=$(realpath "${1:?pass the Spectrobes USA ROM path}")
w="$root/build"
mkdir "$w"
git clone https://github.com/RetroPortingToolKit/ndsrecomp "$w/engine"
git -C "$w/engine" checkout 1071ea7286af3ebf04912fcbf1019307c07cc3b1
git -C "$w/engine" submodule update --init external/arm-recomp-core external/recomp-audio-core external/recomp-input-core external/recomp-diagnostics-core external/recomp-persistence-core external/recomp-mod-core third_party/recomp-ui third_party/freebios
git -C "$w/engine" apply "$root/port/web.patch"
cmake -G Ninja -S "$w/engine/recompiler" -B "$w/rc" -DCMAKE_BUILD_TYPE=Release
cmake --build "$w/rc" --target nds_recompile
python3 port/generate.py "$rom" "$w/engine" "$w/rc/nds_recompile" "$w/generated"
git clone --depth 1 --branch v1.3.1 https://github.com/madler/zlib "$w/zlib"
echo 'set_target_properties(zlibstatic PROPERTIES OUTPUT_NAME zweb)' >> "$w/zlib/CMakeLists.txt"
emcmake cmake -G Ninja -S "$w/zlib" -B "$w/zbuild" -DZLIB_BUILD_EXAMPLES=OFF
cmake --build "$w/zbuild" --target zlibstatic
mkdir "$w/include"
cp "$w/zlib/zlib.h" "$w/zbuild/zconf.h" "$w/include/"
emcmake cmake -G Ninja -S "$w/engine/runner" -B "$w/wasm" \
  -DNDS_BUILD_PROFILE=release -DNDS_SDL_BACKEND=NONE -DNDS_ENABLE_COMPUTE_RENDERER=OFF \
  -DNDS_CORE_IPO=OFF -DNDS_BOOTSTRAP_FIRMWARE=ON -DNDS_RETAIL_BIOS_BANKS=OFF \
  -DNDS_ENABLE_PCAP_BACKEND=OFF -DBUILD_TESTING=OFF \
  -DNDS_GENERATED_DIR="$w/generated/bios" -DNDS_TITLE_BANK_DIR="$w/generated/banks" \
  -DNDS_TITLE_ROM_SHA1=114121829efdb64d4cc8cb178f0af1a32cdfe30a \
  -DZLIB_LIBRARY="$w/zbuild/libzweb.a" -DZLIB_INCLUDE_DIR="$w/include"
cmake --build "$w/wasm" --target nds_runner
cp "$w/wasm/spectrobes.mjs" site/
node port/pack.mjs "$rom" "$w/wasm/spectrobes.wasm" site/spectrobes.pack
sha256sum site/spectrobes.mjs site/spectrobes.pack > web-assets.sha256
