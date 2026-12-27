#!/bin/sh
# SPDX-License-Identifier: MIT
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
work=$(mktemp -d)
mkdir -p "$work/components" "$work/main"
ln -s "$root" "$work/components/Tenbyo"
cd "$work"
cat > CMakeLists.txt <<'END'
cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(tenbyo_font)
END
cat > main/CMakeLists.txt <<'END'
idf_component_register(SRCS "main.cpp" "text.cpp" REQUIRES Tenbyo)
tenbyo_extra_font(ExtraFont.h text.cpp)
END
cat > main/main.cpp <<'END'
#include <TenbyoIDF.h>
#include "ExtraFont.h"
extern const char* title;
extern "C" void app_main() {
  useExtraFont();
  static tenbyo::Canvas c;
  c.clear();
  tenbyo::header(c, title);
}
END
text() { printf 'extern const char* title;\nconst char* title = "%s";\n' "$1" > main/text.cpp; }
has() { grep -q "{$(python -c "print(ord('$1'))")," main/ExtraFont.h || { echo "no glyph for $1" >&2; exit 1; }; }
build() { idf.py build > build.log 2>&1 || { cat build.log; exit 1; }; }
main_object() { find build/esp-idf/main -name 'main.cpp.obj'; }

packages="pillow==12.3.0 fonttools==4.65.0 brotli==1.2.1"
python -m pip install -q $packages

text "設定"
idf.py set-target "${1:-esp32}" > build.log 2>&1 || { cat build.log; exit 1; }
build; has 設; has 定
echo "ok: when there is no header, the build makes it"

sleep 1; text "設定保存"
build; has 保; has 存
test "$(main_object)" -nt main/ExtraFont.h
echo "ok: when a text changes, one build rebuilds the header and compiles the file that includes it"

idf.py clean > build.log 2>&1
test -f main/ExtraFont.h
echo "ok: when the build is cleaned, the header stays"

python -m pip uninstall -q -y pillow fonttools brotli
build
echo "ok: when the header is up to date, the build needs no extra package"

sleep 1; text "設定保存削除"
if idf.py build > build.log 2>&1; then echo "the build passed with a stale header" >&2; exit 1; fi
grep -q "pip install pillow fonttools brotli" build.log || { cat build.log; exit 1; }
echo "ok: when the header is stale and the packages are missing, the build stops and says what to install"

sleep 1; python -m pip install -q $packages
sed -i 's#^tenbyo_extra_font(.*#tenbyo_extra_font(ExtraFont.h text.cpp RANGES kana jis1)#' main/CMakeLists.txt
build; has あ; has 亜
echo "ok: when ranges are asked for, the build adds their characters"
