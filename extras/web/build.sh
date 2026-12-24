#!/bin/sh
# Builds extras/web/index.html. Needs: pip install ziglang pillow fonttools brotli; npm i -g binaryen
set -e; cd "$(dirname "$0")/../.."
W="${TMPDIR:-/tmp}/tenbyo.wasm"
python3 extras/mkfont.py -o extras/web/WebFont.h examples/HotPlate/App.h examples/Gallery/Demos.h examples/Station/App.h
python3 -m ziglang c++ -target wasm32-wasi -mcpu=mvp -mexec-model=reactor -Oz -std=c++17 -Isrc -fno-exceptions -fno-rtti -Wl,--strip-all src/*.cpp extras/web/web.cpp -o "$W"
wasm2js "$W" -O -o "$W.js"
python3 - "$W.js" <<'P'
import sys, pathlib
d = pathlib.Path("extras/web")
js = pathlib.Path(sys.argv[1]).read_text().split("export var memory")[0]
(d / "index.html").write_text((d / "page.html").read_text("utf-8").replace("/*KIT*/", js), "utf-8")
P
