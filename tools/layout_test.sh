#!/bin/sh
# Offline check of the OSD layout (osd_layout.h): bounds and overlaps at every supported resolution. g++ only. Optional argument: a folder for layout_report.txt.
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/layout_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -Wno-misleading-indentation -o "$out" "$d/layout_test.cpp" && "$out" "$@"
