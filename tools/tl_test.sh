#!/bin/sh
# Offline check of manual Target Lock (alpha.5b): Subject Relative movement, Full / Horizontal Only tracking. g++ only.
# Optional argument: a folder for the CSV files.
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/tl_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -Wno-misleading-indentation -o "$out" "$d/tl_test.cpp" && "$out" "$@"
