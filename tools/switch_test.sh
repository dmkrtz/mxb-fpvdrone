#!/bin/sh
# Offline check of the smooth physical rider switching (alpha.5e). g++ only. Optional argument: a folder for CSV files.
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/switch_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -Wno-misleading-indentation -o "$out" "$d/switch_test.cpp" && "$out" "$@"
