#!/bin/sh
# Offline check of the settings migration (cfg.h) and the state model (state.h). g++ only.
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/cfg_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -Wno-misleading-indentation -o "$out" "$d/cfg_test.cpp" && "$out"
