#!/bin/sh
# Offline check of the alpha.6.1 Follow defaults (formation base, no standstill orbit, presets) in a simplified follower model. g++ only. Optional argument: a folder for CSV files.
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/follow61_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -Wno-misleading-indentation -o "$out" "$d/follow61_test.cpp" && "$out" "$@"
