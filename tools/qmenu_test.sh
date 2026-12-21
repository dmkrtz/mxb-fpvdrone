#!/bin/sh
# Offline check of the Quick Menu (alpha.6): model, pages, navigation, mode plans, F6 / Select / Classic entries, layout, fallbacks, dependencies. g++ only.
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/qmenu_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -Wno-misleading-indentation -o "$out" "$d/qmenu_test.cpp" && (cd "$d/.." && "$out" "$@")
