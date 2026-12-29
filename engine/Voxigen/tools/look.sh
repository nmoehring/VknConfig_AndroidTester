#!/bin/sh
# Builds look, if it isn't there yet or the engine changed, and runs it: tools/look.sh place.txt picture.ppm
# It needs only a C++20 compiler. See docs/FOR_AIS.md at the top.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"; O="${TMPDIR:-/tmp}/voxigen-look"; mkdir -p "$O"
if [ ! -x "$O/look" ] || [ -n "$(find "$HERE/.." -name 'Vox*.[ch]pp' -newer "$O/look" | head -1)" ] || [ "$HERE/look.cpp" -nt "$O/look" ]; then
    (cd "$HERE/.." && ls Vox*.cpp | grep -v VoxRenderer | xargs -P4 -I{} "${CXX:-g++}" -std=c++20 -O2 -Iinclude -include algorithm -include cstdint -w -c {} -o "$O/{}.o" && "${CXX:-g++}" -std=c++20 -O2 -include algorithm -w tools/look.cpp "$O"/*.o -pthread -o "$O/look") >&2
fi
exec "$O/look" "$@"
