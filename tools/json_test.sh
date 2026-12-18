#!/bin/sh
# Offline check that the F8 description (tune::json) is strictly valid JSON for every page and setting combination. g++ only.
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/json_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -Wno-misleading-indentation -D_WIN32 -I"$d/stubs" -I"$d/.." -o "$out" "$d/json_test.cpp" && "$out"
