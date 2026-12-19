#!/bin/sh
# Offline check of the rider telemetry buffer (alpha.5e). g++ only. Optional argument: a folder for CSV files.
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/tele_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -Wno-misleading-indentation -o "$out" "$d/tele_test.cpp" && "$out" "$@"
