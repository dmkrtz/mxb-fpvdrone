#!/bin/sh
# Alpha 6.1: Classic R3 + Select opens the Quick Menu in every press order (no game, no Windows). g++ only.
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/classic_menu_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -Wno-misleading-indentation -o "$out" "$d/classic_menu_test.cpp" && "$out"
