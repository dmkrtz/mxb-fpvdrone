#!/bin/sh
# Offline check of the Watch / Follow -> free flight hand-over (alpha 6.1c). g++ only.
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/handover_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -o "$out" "$d/handover_test.cpp" && "$out" "$@"
