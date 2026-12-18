#!/bin/sh
# Offline check of the Follow formation policy and the stable crash target (alpha.5c). g++ only. Optional argument: a folder for CSV files.
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/follow_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -Wno-misleading-indentation -o "$out" "$d/follow_test.cpp" && "$out" "$@"
