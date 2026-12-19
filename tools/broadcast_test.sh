#!/bin/sh
# Offline check of the independent manual repositioning, altitude control and the shot presets (alpha.5e). g++ only. Optional argument: a folder for CSV files.
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/broadcast_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -Wno-misleading-indentation -o "$out" "$d/broadcast_test.cpp" && "$out" "$@"
