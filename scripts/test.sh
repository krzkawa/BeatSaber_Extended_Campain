#!/usr/bin/env bash
# Builds and runs the tests on a PC. No headset or NDK needed. Needs extern/ from `qpm restore`.
set -euo pipefail
cd "$(dirname "$0")/.."
CXX="${CXX:-g++}"
FLAGS=(-std=c++20 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -isystem extern/includes)
# the model of the game never frees anything, like a garbage collector that never runs
export ASAN_OPTIONS=detect_leaks=0
sources=(src/campaign/catalog.cpp src/campaign/layout.cpp src/game/extension.cpp src/game/hooks.cpp)
tests=(test_catalog test_layout test_game)
# The game code is compiled against a small model of the game: every game header resolves to that one file.
mock=build-tests/mock
mkdir -p "$mock"
{ echo main.hpp; grep -hoE '#include "[^"]+"' src/game/*.?pp | cut -d'"' -f2 | grep -E '^(GlobalNamespace|HMUI|UnityEngine|beatsaber-hook)/'; } | sort -u | while read -r header; do
    mkdir -p "$mock/$(dirname "$header")"
    echo '#include "mock_game.hpp"' > "$mock/$header"
done
GAME_FLAGS=(-I"$mock" -Itests/mock -isystem extern/includes/fmt/fmt/include -DFMT_HEADER_ONLY -DSUPPORTED_GAME_VERSION='"1.45.3"')
build() { local extra=(); [[ $1 == src/game/* || $1 == tests/test_game.cpp ]] && extra=("${GAME_FLAGS[@]}")
    "$CXX" "${FLAGS[@]}" "${extra[@]}" -c "$1" -o "build-tests/$(basename "$1" .cpp).o"; }
pids=()
for f in "${sources[@]}" "${tests[@]/#/tests/}"; do [[ $f == *.cpp ]] || f="$f.cpp"; build "$f" & pids+=($!); done
for p in "${pids[@]}"; do wait "$p"; done
status=0
for t in "${tests[@]}"; do
    objects=(build-tests/catalog.o build-tests/layout.o)
    [[ $t == test_game ]] && objects+=(build-tests/extension.o build-tests/hooks.o)
    "$CXX" "${FLAGS[@]}" "build-tests/$t.o" "${objects[@]}" -o "build-tests/$t"
    echo "== $t"
    "build-tests/$t" || status=1
done
exit $status
