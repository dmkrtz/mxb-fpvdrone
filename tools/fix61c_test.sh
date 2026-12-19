#!/bin/sh
# Before / after of the alpha 6.1c Follow fixes on the 6.1b ride log. g++ only.
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/fix61c_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -o "$out" "$d/fix61c_test.cpp" && (cd "$d/.." && "$out" "$@")
