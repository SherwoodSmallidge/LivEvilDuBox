#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
flags=(-std=c++17 -Wall -Wextra -Werror -pedantic)
if [[ "${SANITIZE:-0}" == 1 ]]; then flags+=(-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer); else flags+=(-O2); fi
"${CXX:-g++}" "${flags[@]}" tests/looper_test.cpp -o build/looper_test
./build/looper_test
"${CXX:-g++}" "${flags[@]}" tests/performance_test.cpp -o build/performance_test
./build/performance_test
"${CXX:-g++}" "${flags[@]}" tests/midi_revision_test.cpp -o build/midi_revision_test
./build/midi_revision_test
"${CXX:-g++}" "${flags[@]}" tests/midi_debug_test.cpp -o build/midi_debug_test
./build/midi_debug_test
"${CXX:-g++}" "${flags[@]}" -pthread tests/snapshot_state_test.cpp -o build/snapshot_state_test
./build/snapshot_state_test
