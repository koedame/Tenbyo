#!/bin/sh
# sh extras/test/compile-sketches.sh <folder>: compiles what extras/web/test.mjs wrote there. Stops at the first sketch that does not compile.
set -e; cd "$(dirname "$0")/../.."
CXX="${CXX:-g++}"
W="-std=c++17 -Wall -Wextra -Werror -fsyntax-only"
for s in "$1"/*.ino; do
  $CXX $W -Iextras/test/mock -Isrc -include Arduino.h -x c++ "$s"
done
for s in "$1"/linux_*.cpp; do
  $CXX $W -Isrc "$s"
done
for s in "$1"/idf_*.cpp; do
  $CXX $W -Iextras/test/mock/idf -Isrc "$s"
done
for s in "$1"/snippet_*.cpp; do
  $CXX $W -Isrc -Iextras/test "$s"
done
echo "compiled: $(ls "$1" | wc -l) files"
