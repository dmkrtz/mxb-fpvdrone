#!/bin/sh
# Offline check of the input layer: new evaluation against the 1.3.2 one (no game, no Windows). g++ only.
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/input_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -Wno-misleading-indentation -o "$out" "$d/input_test.cpp" && "$out"
