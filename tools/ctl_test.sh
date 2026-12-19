#!/bin/sh
# Offline check of the controller calibration, accessibility options, presets and Single Stick Broadcasting (alpha.5f). g++ only.
# Optional argument: a folder for the CSV files (response curves, preset table).
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/ctl_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -Wno-misleading-indentation -o "$out" "$d/ctl_test.cpp" && "$out" "$@"
