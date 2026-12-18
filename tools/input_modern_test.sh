#!/bin/sh
# Offline check of the Modern controls (alpha.5a): bindings, Select layer, shoulders, cancellation (no game, no Windows). g++ only.
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/input_modern_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -Wno-misleading-indentation -o "$out" "$d/input_modern_test.cpp" && "$out"
