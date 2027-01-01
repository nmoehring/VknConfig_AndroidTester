#!/bin/bash
# Compiles Voxigen for the browser. Needs Emscripten. The engine is in ../engine, unless another folder is given.
set -euo pipefail
ENGINE=$(realpath "${1:-$(dirname "$0")/../engine}")
cd "$(dirname "$0")"
em++ -std=c++20 -O3 -fwasm-exceptions -I"$ENGINE" voxigen_web.cpp "$ENGINE"/Voxigen/VoxDag.cpp "$ENGINE"/Voxigen/VoxGrowth.cpp \
    "$ENGINE"/Voxigen/VoxMesh.cpp "$ENGINE"/Voxigen/VoxLand.cpp "$ENGINE"/Voxigen/VoxSculpt.cpp "$ENGINE"/Voxigen/VoxAlgebra.cpp "$ENGINE"/Voxigen/VoxWalker.cpp \
  "$ENGINE"/Voxigen/VoxRig.cpp "$ENGINE"/Voxigen/VoxJoints.cpp "$ENGINE"/Voxigen/VoxShell.cpp "$ENGINE"/Voxigen/VoxPerson.cpp "$ENGINE"/Voxigen/VoxMind.cpp "$ENGINE"/Voxigen/VoxRecipe.cpp "$ENGINE"/Voxigen/VoxRuin.cpp "$ENGINE"/Voxigen/VoxGrove.cpp "$ENGINE"/Voxigen/VoxWorkshop.cpp "$ENGINE"/Voxigen/VoxBuild.cpp "$ENGINE"/Voxigen/VoxMotion.cpp "$ENGINE"/Voxigen/VoxPosing.cpp "$ENGINE"/Voxigen/VoxFollow.cpp "$ENGINE"/Voxigen/VoxFolk.cpp "$ENGINE"/Voxigen/VoxField.cpp \
    -sMODULARIZE=1 -sEXPORT_NAME=Voxigen -sSINGLE_FILE=1 -sALLOW_MEMORY_GROWTH=1 -sENVIRONMENT=web,worker \
    -sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAPU32,HEAP32,HEAPF32 -o voxigen.js
# The whole body that learns, for browsers that can do four sums at once
V="$ENGINE"/Voxigen
em++ -std=c++20 -O3 -msimd128 -ffast-math -fwasm-exceptions -I"$ENGINE" body_web.cpp "$V"/VoxSchool.cpp "$V"/VoxWhole.cpp "$V"/VoxInner.cpp "$V"/VoxFlock.cpp "$V"/VoxFollow.cpp "$V"/VoxMotion.cpp "$V"/VoxPosing.cpp "$V"/VoxRig.cpp "$V"/VoxJoints.cpp \
    "$V"/VoxShell.cpp "$V"/VoxDag.cpp "$V"/VoxGrowth.cpp "$V"/VoxMesh.cpp "$V"/VoxLand.cpp "$V"/VoxSculpt.cpp "$V"/VoxAlgebra.cpp "$V"/VoxWalker.cpp "$V"/VoxPerson.cpp "$V"/VoxMind.cpp "$V"/VoxRecipe.cpp "$V"/VoxRuin.cpp "$V"/VoxGrove.cpp "$V"/VoxWorkshop.cpp "$V"/VoxBuild.cpp "$V"/VoxFolk.cpp "$V"/VoxField.cpp \
    -sMODULARIZE=1 -sEXPORT_NAME=Learner -sSINGLE_FILE=1 -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864 -sTOTAL_STACK=2097152 -sENVIRONMENT=web,worker -sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAP32,HEAPF32,HEAPF64 -o body.js
# The places that come with it, and the guide to writing one
python3 - "$ENGINE/Voxigen/recipes" > recipes.js <<'PY'
import json, sys
read = lambda name: json.dumps(open(f'{sys.argv[1]}/{name}', encoding='utf8').read(), ensure_ascii=False).replace('</', '<\\/')
print('// Made by build.sh from the engine\'s recipes')
print('const RECIPES = {')
print(',\n'.join(f'  {k}: {read(k + ".txt")}' for k in ('shop', 'town', 'woods', 'cabin')))
print('};')
print('// Worlds that are made for practising')
print('const TRAINING = {')
print(',\n'.join(f'  {k}: {read("training/" + k + ".txt")}' for k in ('balance', 'course', 'ice', 'ship', 'moon')))
print('};')
print('// Programs for the calculator\'s own screen')
print('const PROGRAMS = {')
print(',\n'.join(f'  {k}: {read("programs/" + k + ".txt")}' for k in ('cake', 'crystal', 'rule', 'life', 'sand')))
print('};')
print('// How skeletons move')
print('const MOTIONS = {')
print(',\n'.join(f'  {k}: {read("motions/" + k + ".txt")}' for k in ('breathe', 'walk', 'relaxed', 'stroll', 'sidestep', 'turn', 'run', 'jump', 'dance', 'wave', 'trot', 'slither')))
print('};')
print('// Models that grow, with sliders')
print('const PARTS = {')
print(',\n'.join(f'  {k}: {read("parts/" + k + ".txt")}' for k in ('stairs', 'spiral', 'wall', 'roof', 'column', 'dome', 'table', 'tree')))
print('};')
print(f'const GUIDE = {read("LANGUAGE.md")};')
PY
