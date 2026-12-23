#!/bin/bash
# Compiles Voxigen for the browser. Needs Emscripten, and the engine's folder as the argument.
set -euo pipefail
ENGINE=$(realpath "${1:-../app/src/main/cpp/VknConfig_SubModule}")
cd "$(dirname "$0")"
em++ -std=c++20 -O3 -I"$ENGINE" voxigen_web.cpp "$ENGINE"/Voxigen/VoxDag.cpp "$ENGINE"/Voxigen/VoxGrowth.cpp \
    -sMODULARIZE=1 -sEXPORT_NAME=Voxigen -sSINGLE_FILE=1 -sALLOW_MEMORY_GROWTH=1 -sENVIRONMENT=web \
    -sEXPORTED_RUNTIME_METHODS=HEAPU32 -o voxigen.js
