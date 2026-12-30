#!/bin/sh
set -e; cd "$(dirname "$0")/../.."
B="${TMPDIR:-/tmp}/tenbyo-test"
CXX="${CXX:-g++}"
I="-Iextras/test/mock -Isrc"
$CXX -std=c++17 -Wall -Wextra -O1 -g -fsanitize=address,undefined -fno-sanitize-recover $I src/*.cpp extras/test/test.cpp -o "$B"
"$B" "$@"
if [ $# -eq 0 ]; then
  sh extras/test/report.sh extras/test/test.cpp extras/test/golden.txt
  $CXX -std=c++17 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -fno-sanitize-recover $I src/*.cpp extras/test/spec.cpp -o "$B-spec"
  "$B-spec"
  for s in HelloMenu Gallery HotPlate Station RotaryEncoder OneButton Stopwatch SpiPanel RemoteScreen WithU8g2 WithAdafruit; do   # sketches must at least compile
    $CXX -std=c++17 -Wall -Wextra -fsyntax-only $I -include Arduino.h -x c++ examples/$s/$s.ino
    $CXX -std=gnu++11 -w -fsyntax-only $I -include Arduino.h -x c++ examples/$s/$s.ino
    echo "syntax ok: $s"
  done
  awk '/^## /{s = $0 == "## See your screens on a PC"} s && /^```/{if (f) exit; f = $0 == "```cpp"; next} f' README.md > "$B-preview.cpp"
  $CXX -std=c++17 -Wall -Wextra -Werror -O1 -Isrc src/*.cpp "$B-preview.cpp" -o "$B-preview"
  shots="$(mktemp -d)"
  (cd "$shots" && "$B-preview" && test -s settings.png && test -s volume.png)
  rm -r "$shots"
  echo "build and run ok: the PC example of the README"
  if [ "$(uname)" = Linux ]; then
    CORE="src/Tenbyo.cpp src/TenbyoEntry.cpp src/TenbyoQR.cpp src/TenbyoShell.cpp"
    W="-std=c++17 -Wall -Wextra -Werror -O1 -Isrc"
    $CXX $W -Iextras/test/mock -g -U_FORTIFY_SOURCE -fsanitize=address,undefined -fno-sanitize-recover \
      -Wl,--wrap=open,--wrap=close,--wrap=ioctl,--wrap=write $CORE extras/test/linux.cpp -o "$B-linux"
    "$B-linux"
    sh extras/test/report.sh extras/test/linux.cpp
    $CXX $W src/*.cpp extras/raspberry-pi/main.cpp -o "$B-pi"
    echo "build ok: raspberry-pi"
  fi
  sh extras/test/report.sh extras/test/run.sh
fi
