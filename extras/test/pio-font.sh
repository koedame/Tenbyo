#!/bin/sh
# SPDX-License-Identifier: MIT
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
bin=$(cd "$1" && pwd)
work=$(mktemp -d)
mkdir -p "$work/components" "$work/src"
ln -s "$root" "$work/components/Tenbyo"
cd "$work"
cat > platformio.ini <<'END'
[env:native]
platform = native@1.2.1
build_flags = -std=c++17 -Icomponents/Tenbyo/src
extra_scripts = pre:components/Tenbyo/extras/pio_font.py
custom_tenbyo_font = src/ExtraFont.h
custom_tenbyo_sources = src/*.cpp src/*.h
END
printf '#include "ExtraFont.h"\nint main() { return 0; }\n' > src/main.cpp
text() { printf 'const char* title = "%s";\n' "$1" > src/text.cpp; }
has() { grep -q "{$("$bin/python" -c "print(ord('$1'))")," src/ExtraFont.h || { echo "no glyph for $1" >&2; exit 1; }; }
build() { "$bin/pio" run "$@" > build.log 2>&1 || { cat build.log; exit 1; }; }
refused() { if "$bin/pio" run > build.log 2>&1; then echo "the build passed" >&2; exit 1; fi; grep -q "$1" build.log || { cat build.log; exit 1; }; }

text "設定"
refused "pip install pillow fonttools brotli"
echo "ok: when there is no header and the packages are missing, the build stops and says what to install"

"$bin/python" -m pip install -q -r "$root/extras/test/requirements.txt"
build; has 設; has 定
echo "ok: when the packages are there, the build makes the header"

text "設定保存"
build; has 保; has 存
echo "ok: when a text changes, the next build rebuilds the header"

build -t clean
test -f src/ExtraFont.h
echo "ok: when the build is cleaned, the header stays"

"$bin/python" -m pip uninstall -q -y pillow fonttools brotli
build
echo "ok: when the header is up to date, the build needs no extra package"

text "設定保存削除"
refused "no glyph for"
build -t compiledb
echo "ok: when the header is stale, only the build stops, not the data an editor asks for"

sed -i 's#^custom_tenbyo_sources = .*#custom_tenbyo_sources = scr/*.cpp#' platformio.ini
refused "matches no file to read"
echo "ok: when the patterns match no file, the build stops"

text "設定保存"
mkdir -p src/sub
sed -i 's#^custom_tenbyo_sources = .*#custom_tenbyo_sources = src/** scr/*.cpp#' platformio.ini
build
grep -q 'nothing matches scr/\*.cpp' build.log || { cat build.log; exit 1; }
echo "ok: when one pattern matches nothing and another takes a folder, the build passes and names the pattern"

echo 'custom_tenbyo_small_kanji = maybe' >> platformio.ini
refused "must be yes or no"
sed -i 's#^custom_tenbyo_small_kanji = .*#custom_tenbyo_small_kanji = True#' platformio.ini
refused "no glyph for"
echo "ok: when small kanji is asked for, True counts and an unknown word stops the build"

sed -i 's#^custom_tenbyo_small_kanji = .*#custom_tenbyo_small_kanji = no#' platformio.ini
"$bin/python" -m pip install -q -r "$root/extras/test/requirements.txt"
echo 'custom_tenbyo_ranges = kana jis1' >> platformio.ini
build; has あ; has 亜
echo "ok: when ranges are asked for, the build adds their characters"
