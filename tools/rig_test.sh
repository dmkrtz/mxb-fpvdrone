#!/bin/sh
# Offline check of the 1.4 movement reference / body heading / camera rig (rig.h). g++ only.
# Optional argument: a folder for the trajectory CSV files (reference scenario, circle test, reverse).
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/rig_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -Wno-misleading-indentation -o "$out" "$d/rig_test.cpp" && "$out" "$@"
