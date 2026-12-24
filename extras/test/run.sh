#!/bin/sh
set -e; cd "$(dirname "$0")/../.."
B="${TMPDIR:-/tmp}/tenbyo-test"
CXX="${CXX:-g++}"
I="-Iextras/test/mock -Isrc"
$CXX -std=c++17 -Wall -Wextra -O1 -g -fsanitize=address,undefined -fno-sanitize-recover $I src/*.cpp extras/test/test.cpp -o "$B"
"$B" "$@"
if [ $# -eq 0 ]; then
  for s in HelloMenu Gallery HotPlate Station RotaryEncoder OneButton SpiPanel; do   # sketches must at least compile
    $CXX -std=c++17 -Wall -Wextra -fsyntax-only $I -include Arduino.h -x c++ examples/$s/$s.ino && echo "syntax ok: $s"
  done
fi
