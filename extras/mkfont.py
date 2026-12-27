#!/usr/bin/env python3
"""Bitmap font generator for Tenbyo.

The library ships Latin only. For any other script, collect the characters your
sketch really uses and write them to a header next to it:

  pip install pillow fonttools brotli
  python3 extras/mkfont.py -o MySketch/ExtraFont.h MySketch/*.ino MySketch/*.h

Then, in the sketch:   #include "ExtraFont.h"   and   useExtraFont();  in setup().
Characters are taken from "string literals". Kanji are only generated at 10px,
because they are not legible at 8px on a 0.96" panel; pass --small-kanji to force it.

Text that arrives at run time, such as the name of a device, is not in the sources. Add a
whole set of characters for it with --range, as many times as needed:

  --range kana   hiragana, katakana, Japanese punctuation, full-width and half-width forms
  --range jis1   the 2965 kanji of JIS X 0208 level 1

The same command with --check writes nothing and fails when the header lacks a character of
the sources; with --if-stale it rebuilds the header only then. Neither needs the packages
while the header is up to date, so a build can run them every time.

  python3 extras/mkfont.py --builtin     (maintainers: rebuilds src/TenbyoFont.h)
"""
import argparse, io, pathlib, re, sys
R = pathlib.Path(__file__).resolve().parent.parent
CREDIT = "// Glyphs converted from Fusion Pixel Font (c) 2022 TakWolf, SIL OFL 1.1 (extras/fonts/OFL.txt)."

ICONS = """
NONE
........|........|........|........|........|........|........|........
FLAME
...#....|...##...|..####..|.##.###.|.#...##.|##....##|.#...##.|..####..
GEAR
...##...|.######.|.##..##.|##....##|##....##|.##..##.|.######.|...##...
BELL
...##...|..####..|.##..##.|.#....#.|.#....#.|.#....#.|########|...##...
CHECK
........|.......#|......##|.....##.|#...##..|##.##...|.###....|..#.....
CROSS
........|.##..##.|..####..|...##...|...##...|..####..|.##..##.|........
TARGET
...##...|.##..##.|.#....#.|#..##..#|#..##..#|.#....#.|.##..##.|...##...
CURVE
#.......|#...##..|#..#..#.|#..#...#|#.#.....|#.#.....|##......|########
INFO
..####..|.##..##.|.######.|###..###|###..###|###..###|.##..##.|..####..
SUN
...#....|.#...#..|...#....|..###..#|#..###..|....#...|..#...#.|....#...
LOCK
..####..|.##..##.|.#....#.|########|###..###|###..###|########|########
CLOCK
..####..|.#..#.#.|#...#..#|#...#..#|#...##.#|#......#|.#....#.|..####..
DRIFT
####....|#..#....|#..#.#..|####..#.|.....#..|..#.####|...##..#|....####
BOLT
....##..|...##...|..##....|.######.|....##..|...##...|..##....|.##.....
WARN
...##...|..####..|..#..#..|.##..##.|.##..##.|########|###..###|########
PLAY
.##.....|.####...|.######.|.#######|.#######|.######.|.####...|.##.....
STOP
........|.######.|.######.|.######.|.######.|.######.|.######.|........
RIGHT
..#.....|..##....|..###...|..####..|..####..|..###...|..##....|..#.....
LEFT
.....#..|....##..|...###..|..####..|..####..|...###..|....##..|.....#..
UP
........|........|...##...|..####..|.######.|########|........|........
DOWN
........|........|########|.######.|..####..|...##...|........|........
PLUS
........|...##...|...##...|.######.|.######.|...##...|...##...|........
MINUS
........|........|........|.######.|.######.|........|........|........
PAUSE
........|.##..##.|.##..##.|.##..##.|.##..##.|.##..##.|.##..##.|........
NEXT
#....##.|##...##.|###..##.|####.##.|####.##.|###..##.|##...##.|#....##.
PREV
.##....#|.##...##|.##..###|.##.####|.##.####|.##..###|.##...##|.##....#
RADIOON
..####..|.#....#.|#..##..#|#.####.#|#.####.#|#..##..#|.#....#.|..####..
RADIOOFF
..####..|.#....#.|#......#|#......#|#......#|#......#|.#....#.|..####..
BACKSPACE
........|..######|.#.....#|#..#.#.#|#...#..#|.#.#.#.#|..######|........
SHIFT
...##...|..####..|.######.|########|..####..|..####..|........|..####..
WIFI
.######.|#......#|..####..|.#....#.|........|...##...|...##...|........
BLUETOOTH
####....|#..#..#.|#..#...#|#..#.#.#|#..#.#.#|#..#...#|####..#.|####....
LINK
........|.##.....|#..#....|#.####..|..####.#|....#..#|.....##.|........
CLOUD
........|...##...|..#..#..|.#....#.|#......#|#......#|.######.|........
UPLOAD
...##...|..####..|.######.|...##...|...##...|#......#|#......#|########
DOWNLOAD
...##...|...##...|.######.|..####..|...##...|#......#|#......#|########
REFRESH
..####.#|.#....##|#....###|#.......|.......#|###....#|##....#.|#.####..
HOME
...##...|..####..|.######.|########|.######.|.##..##.|.##..##.|........
USER
...##...|..####..|..####..|...##...|.######.|########|########|........
KEY
........|.###....|#...#...|#...####|#...#.#.|.###..#.|........|........
EYE
........|..####..|.#....#.|#..##..#|#..##..#|.#....#.|..####..|........
TRASH
..####..|########|.#....#.|.#.##.#.|.#.##.#.|.#.##.#.|.#....#.|.######.
FILE
#####...|#...##..|#....##.|#.....#.|#.###.#.|#.....#.|#.###.#.|#######.
FOLDER
###.....|#..#####|#......#|########|#......#|#......#|########|........
SAVE
#######.|#.###.##|#.###..#|#......#|#.####.#|#.#..#.#|#.####.#|########
MAIL
########|##....##|#.#..#.#|#..##..#|#......#|#......#|########|........
CALENDAR
.#....#.|########|########|#......#|#.#.#..#|#......#|#.#.#..#|########
ALARM
.#....#.|#.####.#|.#....#.|#..#...#|#..##..#|#......#|.#....#.|#.####.#
TEMP
...##...|..#..#..|..#..#..|..#..#..|..####..|.######.|.######.|..####..
DROP
...##...|...##...|..####..|.######.|########|########|.######.|..####..
FAN
.###....|.###..##|..##.###|...##.##|##.##...|###.##..|##..###.|....###.
PLUG
.#....#.|.#....#.|########|########|.######.|..####..|...##...|...##...
BULB
..####..|.######.|.######.|.######.|..####..|..####..|........|..####..
MOON
..###...|.###....|###.....|###.....|###....#|.###..##|.######.|..####..
SPEAKER
...#....|..##..#.|####...#|####.#.#|####.#.#|####...#|..##..#.|...#....
MUTE
...#....|..##....|####.#.#|####..#.|####..#.|####.#.#|..##....|...#....
MIC
..###...|..###...|..###...|#.###.#.|#.....#.|.#####..|...#....|.#####..
CAMERA
..###...|########|#..##..#|#.#..#.#|#.#..#.#|#..##..#|########|........
HEART
.##..##.|########|########|########|.######.|..####..|...##...|........
STAR
...##...|...##...|########|.######.|..####..|.######.|.##..##.|#......#
MUSIC
..######|..#....#|..######|..#....#|..#....#|.##...##|###..###|.#....#.
UNLOCK
..####..|.##..##.|.#......|########|###..###|###..###|########|########
WRENCH
....##..|...##...|...##..#|...#####|..#####.|.###....|###.....|##......
PIN
..####..|.######.|.##..##.|.##..##.|.######.|..####..|...##...|...##...
CHIP
..#..#..|.######.|##....##|.#.##.#.|.#.##.#.|##....##|.######.|..#..#..
CHART
......##|......##|...##.##|...##.##|##.##.##|##.##.##|##.##.##|........
MENU
#.######|........|#.######|........|#.######|........|#.######|........
SHIELD
########|#......#|#......#|#......#|.#....#.|.#....#.|..#..#..|...##...
LEAF
.....###|..######|.######.|.#####..|.####...|.###....|.#......|#.......
POWER
...##...|.#.##.#.|#..##..#|#..##..#|#......#|#......#|.#....#.|..####..
CHECKON
########|######.#|#####..#|#.##..##|#....###|##..####|########|########
CHECKOFF
########|#......#|#......#|#......#|#......#|#......#|#......#|########
SEARCH
.####...|#....#..|#....#..|#....#..|#....#..|.####...|.....##.|......##
EDIT
......##|.....###|....###.|...###..|..###...|#.##....|##......|###.....
COPY
..######|..#....#|######.#|#....#.#|#....###|#....#..|#....#..|######..
UNDO
........|..#.....|.##.....|######..|.##...#.|..#....#|.......#|...####.
REDO
........|.....#..|.....##.|..######|.#...##.|#....#..|#.......|.####...
ENTER
.......#|.......#|..#....#|.##....#|########|.##.....|..#.....|........
EXIT
####....|#.......|#....##.|#.######|#.######|#....##.|#.......|####....
FILTER
########|.######.|..####..|...##...|...##...|...##...|...##...|........
SORT
########|........|######..|........|####....|........|##......|........
MORE
........|........|........|##.##.##|##.##.##|........|........|........
HELP
..####..|.##..##.|.....##.|....##..|...##...|...##...|........|...##...
BAN
..####..|.#....#.|#.#....#|#..#...#|#...#..#|#....#.#|.#....#.|..####..
RECORD
........|..####..|.######.|.######.|.######.|.######.|..####..|........
EJECT
...##...|..####..|.######.|########|........|########|########|........
FORWARD
#...#...|##..##..|###.###.|########|########|###.###.|##..##..|#...#...
REWIND
...#...#|..##..##|.###.###|########|########|.###.###|..##..##|...#...#
REPEAT
.....#..|.######.|#....#.#|#......#|#......#|#.#....#|.######.|..#.....
SHUFFLE
......#.|##...###|..#.#.#.|...#....|..#.#.#.|##...###|......#.|........
FLAG
.##.....|.#######|.#######|.#######|.#######|.#......|.#......|.#......
TAG
........|..######|.#.....#|#.##...#|#.##...#|.#.....#|..######|........
BOOKMARK
.######.|.######.|.######.|.######.|.######.|.######.|.##..##.|.#....#.
SEND
##......|####....|.#####..|.##.####|.##.####|.#####..|####....|##......
SHARE
.....##.|.....##.|...##...|.##.....|.##.....|...##...|.....##.|.....##.
PRINTER
..####..|..#..#..|########|######.#|########|##....##|..#..#..|..####..
IMAGE
########|#......#|#.#....#|#...#..#|#..###.#|#.######|########|########
BOOK
........|.##..##.|#..##..#|#..##..#|#..##..#|#..##..#|########|........
PHONE
.##.....|###.....|###.....|.##.....|..##....|...##.##|....####|.....###
CHAT
.######.|#......#|#......#|#......#|#......#|.######.|..##....|.#......
GLOBE
..####..|.#.##.#.|#.#..#.#|########|########|#.#..#.#|.#.##.#.|..####..
BATTERY
........|#######.|#.....##|#.###.##|#.###.##|#.....##|#######.|........
USB
........|#####...|########|#####..#|#####..#|########|#####...|........
SDCARD
..######|.##.#.##|###.#.##|########|########|########|########|########
ANTENNA
.#....#.|#..##..#|#.####.#|#..##..#|.#.##.#.|...##...|..####..|.##..##.
SERVER
########|#.#....#|########|........|########|#.#....#|########|........
TERMINAL
........|##......|.##.....|..##....|.##.....|##......|....####|........
BUG
#......#|.#.##.#.|..####..|########|..####..|.######.|#.####.#|...##...
HOURGLASS
########|.######.|..####..|...##...|...##...|..#..#..|.#.##.#.|########
STOPWATCH
..####..|...##...|..####..|.#..#.#.|.#.#..#.|.#....#.|.#....#.|..####..
GAUGE
........|..####..|.#....#.|#....#.#|#...#..#|#..##..#|########|........
WEIGHT
..####..|..#..#..|..####..|.######.|.######.|########|########|########
RULER
........|########|#.#..#.#|#.#..#.#|#......#|#......#|########|........
WAVE
........|.##.....|#..#....|#..#....|....#..#|....#..#|.....##.|........
PULSE
...#....|...#....|..#.#...|..#.#...|##..#.##|....#.#.|.....#..|........
SLIDERS
........|..##....|########|..##....|.....##.|########|.....##.|........
COMPASS
..####..|.#....#.|#...##.#|#..###.#|#.###..#|#.##...#|.#....#.|..####..
SNOW
...#....|.#.#.#..|..###...|#######.|..###...|.#.#.#..|...#....|........
RAIN
..###...|.#####..|########|########|........|.#..#..#|#..#..#.|........
WIND
....##..|......#.|######..|........|#######.|.......#|.....##.|........
UMBRELLA
..####..|.######.|########|....#...|....#...|....#...|..#.#...|...#....
TREE
...##...|..####..|.######.|..####..|.######.|########|...##...|...##...
DOOR
.######.|.#....#.|.#....#.|.#....#.|.#..#.#.|.#....#.|.#....#.|########
CAR
........|..####..|.#....#.|########|#.####.#|########|.##..##.|........
CUP
.#..#...|.#..#...|........|######..|########|######.#|########|.####...
CART
##......|.#######|.#######|.######.|.######.|........|.##..##.|.##..##.
SMILE
..####..|.#....#.|#.#..#.#|#......#|#.#..#.#|#..##..#|.#....#.|..####..
SLEEP
.....###|......#.|.....###|#####...|...#....|..#.....|.#......|#####...
GRID
###..###|###..###|###..###|........|........|###..###|###..###|###..###
""".split()


LATIN = {chr(c) for r in (range(0x20, 0x7F), range(0xA1, 0x100)) for c in r} - {"\xad"} | set("℃℉→←↑↓▲▼…–—‘’“”•")

def jis_level1():
    """The kanji in rows 16 to 47 of JIS X 0208."""
    return set("".join(bytes((0xA0 + row, 0xA0 + cell)).decode("euc_jp", "ignore") for row in range(16, 48) for cell in range(1, 95)))

KANA = ((0x3000, 0x3003), (0x3005, 0x3005), (0x3008, 0x3011), (0x301C, 0x301C), (0x3041, 0x3096), (0x309B, 0x309E),
        (0x30A1, 0x30FE), (0xFF01, 0xFF9F), (0xFFE5, 0xFFE5))
RANGES = {"kana": lambda: {chr(c) for a, b in KANA for c in range(a, b + 1)}, "jis1": jis_level1}

COMMENT_OR_CHAR_OR_STRING = re.compile(r"""//(?:\\\r?\n|[^\n])*|/\*.*?(?:\*/|\Z)|\b(?:u8|[uUL])?R"([^ ()\\\t\r\n]{0,16})\((.*?)\)\1"|\b\d(?:'?\w)*|'(?:\\.|[^'\\\n])*'|"((?:\\.|[^"\\\n])*)\"""", re.S)

def literals(files):
    s = set()
    for f in files:
        for m in COMMENT_OR_CHAR_OR_STRING.finditer(pathlib.Path(f).read_text("utf-8")):
            s |= set(m[2] or m[3] or "")
    return {c for c in s if c >= " " and ord(c) < 0x10000}

def pack(im):
    w, h = im.size; out = []
    for y in range(h):
        for x0 in range(0, w, 8):
            b = 0
            for i in range(8):
                if x0 + i < w and im.getpixel((x0 + i, y)): b |= 128 >> i
            out.append(b)
    return out

def ttf(size, cs, named=None):
    """The glyphs of cs. Warns about the characters the font lacks; with named, only about those in it."""
    from fontTools.ttLib import TTFont
    from PIL import Image, ImageDraw, ImageFont
    t = TTFont(R / f"extras/fonts/fp{size}.woff2"); t.flavor = None
    cm = t.getBestCmap(); b = io.BytesIO(); t.save(b); b.seek(0)
    F = ImageFont.truetype(b, size)
    miss = [c for c in cs if ord(c) not in cm and (named is None or c in named)]
    if miss: print(f"warning: not in the {size}px font:", " ".join(miss))
    def draw(c):
        im = Image.new("1", (40, 40)); d = ImageDraw.Draw(im); d.fontmode = "1"
        d.text((10, 20), c, 1, font=F, anchor="ls"); return im
    top = min(draw(c).getbbox()[1] for c in "目標温度開")   # y=0 is the top of a kanji
    gs = []
    for c in cs:
        if ord(c) not in cm: continue
        im = draw(c); bb = im.getbbox(); adv = round(F.getlength(c))
        gs.append((ord(c), 0, 0, 0, 0, adv, []) if not bb else
                  (ord(c), bb[2]-bb[0], bb[3]-bb[1], bb[0]-10, bb[1]-top, adv, pack(im.crop(bb))))
    return gs, size

def numerals(w, h, s):
    """Numerals drawn for this kit: stroke s, outer corners chamfered."""
    from PIL import Image, ImageDraw
    m = (h - s) // 2; r = w - s; gs = []
    seg = dict(T=(0,0,w,s), M=(0,m,w,s), B=(0,h-s,w,s), L=(0,0,s,m+s), l=(0,m,s,h-m), R=(r,0,s,m+s), r=(r,m,s,h-m))
    use = {'0':"TBLlRr",'2':"TRMlB",'3':"TMBRr",'4':"LMRr",'5':"TLMrB",'6':"TLlMrB",'7':"TRr",'8':"TMBLlRr",'9':"TLMRrB"}
    k = max(1, s // 2)
    cut = {'0':"abcd",'2':"b",'3':"bd",'4':"",'5':"d",'6':"acd",'7':"b",'8':"abcd",'9':"abd"}
    def add(c, im, adv, y=0): gs.append((ord(c), *im.size, 0, y, adv, pack(im)))
    for c in "0123456789":
        im = Image.new("1", (w, h)); d = ImageDraw.Draw(im)
        if c == '1':
            im = Image.new("1", (s*2, h)); d = ImageDraw.Draw(im)
            d.rectangle((s, 0, 2*s-1, h-1), fill=1); d.rectangle((0, s, s, 2*s-1), fill=1)
            for i in range(k): d.line((s, i, s+k-1-i, i), fill=0)
            add(c, im, s*2 + max(2, s-1)); continue
        for q in use[c]: x, y, a, b = seg[q]; d.rectangle((x, y, x+a-1, y+b-1), fill=1)
        if c == '3': d.rectangle((0, m, s//2, m+s-1), fill=0)
        for q in cut[c]:
            for i in range(k):
                n = k - i; y = i if q in "ab" else h-1-i
                d.line((0, y, n-1, y) if q in "ac" else (w-n, y, w-1, y), fill=0)
        add(c, im, w + max(2, s-1))
    add('-', Image.new("1", (w-2, s), 1), w-2 + max(2, s-1), m)
    add('.', Image.new("1", (s, s), 1), s + max(2, s-1), h-s)
    im = Image.new("1", (s, h)); d = ImageDraw.Draw(im)
    for y in (h//4, h*3//4 - s//2): d.rectangle((0, y, s-1, y+s-1), fill=1)
    add(':', im, s + max(2, s-1))
    return sorted(gs), h

def emit(name, gs, ht, decl):
    bits, tab = [], []
    for cp, w, h, x, y, adv, b in gs: tab.append(f"{{{cp},{w},{h},{x},{y},{adv},{len(bits)}}}"); bits += b
    assert len(bits) < 65536, "too many glyphs: one font holds 65535 bytes of bitmaps, so ask for fewer ranges or less text"
    wrap = lambda a, n: ",\n".join(",".join(a[i:i+n]) for i in range(0, len(a), n))
    return [f"static const uint8_t {name}_bits[] = {{\n{wrap([str(b) for b in bits] or ['0'], 32)}}};",
            f"static const Glyph {name}_glyphs[] = {{\n{wrap(tab, 6)}}};",
            f"{decl} = {{{name}_glyphs, {len(gs)}, {name}_bits, {ht}}};"], len(bits) + 10 * len(gs)

def ranges_of(path):
    """The names given with --range when the header at path was made."""
    line = re.search(r"^// Ranges: (.*)$", path.read_text("utf-8"), re.M)
    return line[1].split() if line else []

def missing(path, small, body):
    """The wanted characters that the header at path has no glyph for, leaving out those the font lacks."""
    code = path.read_text("utf-8")
    out = set()
    for name, px, want in (("small", 8, small), ("body", 10, body)):
        table = re.search(rf"{name}_glyphs\[\] = \{{(.*?)\}};", code, re.S)
        have = {int(n) for n in re.findall(r"\{(\d+),", table[1])} if table else set()
        lacks = re.search(rf"^// Not in the {px}px font, drawn as a box:(.*)$", code, re.M)
        if lacks: have |= {int(n, 16) for n in re.findall(r"U\+([0-9A-F]{4})", lacks[1])}
        out |= {c for c in want if ord(c) not in have}
    return sorted(out)

def main():
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, "reconfigure"): stream.reconfigure(errors="backslashreplace")
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("files", nargs="*"); a.add_argument("-o", "--out")
    mode = a.add_mutually_exclusive_group(); mode.add_argument("--builtin", action="store_true")
    mode.add_argument("--check", action="store_true", help="write nothing; fail if the header lacks a character")
    mode.add_argument("--if-stale", action="store_true", help="rebuild the header only if it lacks a character")
    a.add_argument("--range", action="append", choices=sorted(RANGES), default=[], help="add a whole set of characters; may be repeated")
    a.add_argument("--small-kanji", action="store_true"); a = a.parse_args()
    out = ["// Generated by extras/mkfont.py. Do not edit.", CREDIT, "#pragma once"]; total = 0
    if a.builtin:
        cs = sorted(LATIN); out.append("namespace tenbyo {")
        fonts = dict(small=ttf(8, cs), body=ttf(10, cs), numM=numerals(9, 17, 3), numL=numerals(14, 27, 4))
        for n, (gs, ht) in fonts.items():
            l, t = emit(n, gs, ht, f"const Font font::{n}"); out += l; total += t
        names = re.search(r"enum class Icon[^{]*\{([^}]*)\}", (R / "src/Tenbyo.h").read_text("utf-8"))[1]
        names = [n.strip().upper() for n in names.replace("\n", " ").split(",")]
        assert names == ICONS[::2] + ["COUNT"], "enum Icon in Tenbyo.h and ICONS differ"
        assert all(re.fullmatch(r"([.#]{8}\|){7}[.#]{8}", x) for x in ICONS[1::2])
        rows = ["{" + ",".join(str(int(r.replace("#", "1").replace(".", "0"), 2)) for r in x.split("|")) + "}" for x in ICONS[1::2]]
        out += ["static const uint8_t ICONS[(int)Icon::Count][8] = {\n" + ",\n".join(rows) + "};", "}"]
        path = R / "src/TenbyoFont.h"
    else:
        if not a.files or not a.out: raise SystemExit("usage: mkfont.py -o ExtraFont.h <sources...>")
        out_p = pathlib.Path(a.out).resolve()
        named = literals(f for f in a.files if pathlib.Path(f).resolve() != out_p)
        ranges = sorted(set(a.range))
        cs = sorted(named.union(*(RANGES[r]() for r in ranges)) - LATIN)
        small = [c for c in cs if a.small_kanji or not ("\u3400" <= c <= "\u9fff")]
        path = pathlib.Path(a.out); stale = ""
        nothing = not cs and not (path.exists() and ranges_of(path))
        if (a.check or a.if_stale) and nothing:
            if a.check: print(f"{path}: not needed, the built-in Latin font covers every string")
            return
        if a.check or a.if_stale:
            if not path.exists(): stale = f"{path} is out of date: it does not exist"
            elif (made := ranges_of(path)) != ranges:
                stale = f"{path} is out of date: made with the ranges {' '.join(made) or '(none)'}, now asked for {' '.join(ranges) or '(none)'}"
            elif lost := missing(path, small, cs): stale = f"{path} is out of date: no glyph for {' '.join(lost)}"
            if not stale:
                if a.check: print(f"{path}: up to date")
                return
            if a.check: raise SystemExit(f"{stale}\nRun the same command without --check to rebuild it.")
        if nothing: raise SystemExit("nothing to do: the built-in Latin font covers every string")
        try: fonts = dict(small=ttf(8, small, named), body=ttf(10, cs, named))
        except ImportError as e:
            raise SystemExit((stale + "\n" if stale else "") + f"Building the font needs three packages ({e}):\n"
                             f'  "{sys.executable}" -m pip install pillow fonttools brotli')
        if ranges: out.append("// Ranges: " + " ".join(ranges))
        for px, want, (gs, _) in ((8, small, fonts["small"]), (10, cs, fonts["body"])):
            lacks = sorted(set(map(ord, want)) - {g[0] for g in gs})
            if lacks: out.append(f"// Not in the {px}px font, drawn as a box: " + " ".join(f"U+{c:04X}" for c in lacks))
        out += ["#include <Tenbyo.h>", "namespace tenbyo_extra {", "using tenbyo::Glyph; using tenbyo::Font;"]
        for n, (gs, ht) in fonts.items():
            l, t = emit(n, gs, ht, f"static const Font {n}"); out += l; total += t
        out += ["}", "inline void useExtraFont() { tenbyo::setExtraFonts(&tenbyo_extra::small, &tenbyo_extra::body); }"]
    path.write_text("\n".join(out) + "\n", "utf-8")
    print(f"{path}: {len(cs)} characters, about {total} bytes of flash")
if __name__ == "__main__": main()
