#!/bin/sh
# Offline check of the 1.4 alpha.4 camera control (rig.h): Target Lock, body assist, return behaviour, horizon stabilization. g++ only.
# Optional argument: a folder for the trajectory CSV files.
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/cam_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -Wno-misleading-indentation -o "$out" "$d/cam_test.cpp" && "$out" "$@"
