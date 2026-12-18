#!/bin/sh
# Offline check of the translations (i18n.h, lang/*.json against the real F8 description of tune.h). g++ only.
# Option: --dump <file> writes all English F8 texts.
d=$(dirname "$0"); out=${TMPDIR:-/tmp}/i18n_test_bin
g++ -std=c++17 -O1 -Wall -Wno-unused -Wno-misleading-indentation -fpermissive -w -I"$d/i18n/winshim" -o "$out" "$d/i18n_test.cpp" && "$out" "$d/.." "$@"
