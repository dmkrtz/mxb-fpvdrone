#!/bin/sh
# Offline check of the session resume (alpha 6.1c). g++ only.
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/resume_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -o "$out" "$d/resume_test.cpp" && "$out" "$@"
