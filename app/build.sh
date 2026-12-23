#!/usr/bin/env bash
# Builds the page that runs the recovered scenes into build/app. Needs em++ on the path, or its command in EMXX.
# With PICTURE_TEST=1 the page can also compare the GPU's pictures with those of the processor (play.mjs, ?check).
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/app
${EMXX:-em++} -std=c++17 -O2 -fexceptions app/main.cpp -o build/app/game.mjs \
  -sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=web ${PICTURE_TEST:+-DPICTURE_TEST} \
  -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sGL_ENABLE_GET_PROC_ADDRESS=0 -sALLOW_MEMORY_GROWTH -sINITIAL_MEMORY=209715200 \
  -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=UTF8ToString,HEAPU8,HEAP32,HEAPF32
# A new address for each build, so that the browser does not mix it with files it kept from the last one
version=$(date +%s)
for file in index.html play.mjs microphone.mjs; do sed "s/?VERSION/?$version/g" "app/$file" > "build/app/$file"; done
