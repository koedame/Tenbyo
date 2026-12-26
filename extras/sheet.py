#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Puts saved screens side by side in one picture, three to a row, each under its name.

  python3 extras/sheet.py FOLDER sheet.png                 every PNG file of FOLDER, by name
  python3 extras/sheet.py FOLDER sheet.png home settings   only these, in this order

The pictures are the ones savePNG and remote.py write, at any scale; the sheet shows each at twice the size of the
screen. Names are written in the font of the library, so a character it does not have is drawn as a box.
"""
import argparse, pathlib, re, struct, unicodedata, zlib

WIDTH, HEIGHT = 128, 64
COLUMNS = 3
SHEET_SCALE = 2
MARGIN = 4
LINE_HEIGHT, ASCENT_ABOVE_DIGITS = 13, 3
BACKGROUND, DARK, LIT = 64, 0, 255
FONT_HEADER = pathlib.Path(__file__).resolve().parent.parent / "src/TenbyoFont.h"
MISSING_GLYPH = 5, 8, 0, 1, 6, bytes([0xF8, 0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0xF8])


class Failed(Exception):
    pass


def screen(path):
    """The 64 rows of 128 pixels, True where lit, of a picture written by savePNG or remote.py."""
    data = path.read_bytes()
    chunks, at = {}, 8
    while data.startswith(b"\x89PNG\r\n\x1a\n") and at + 8 <= len(data):
        length, kind = struct.unpack_from(">I4s", data, at)
        chunks[kind] = chunks.get(kind, b"") + data[at + 8:at + 8 + length]
        at += 12 + length
    header = chunks.get(b"IHDR", b"")
    width, height = struct.unpack_from(">II", header) if len(header) == 13 else (0, 0)
    scale = width // WIDTH
    one_bit_grey = header[8:] == bytes([1, 0, 0, 0, 0])
    if one_bit_grey and 1 <= scale <= 16 and (width, height) == (WIDTH * scale, HEIGHT * scale):
        filter_byte_and_pixels = 1 + width // 8
        size = filter_byte_and_pixels * height
        try:
            raw = zlib.decompressobj().decompress(chunks.get(b"IDAT", b""), size)
        except zlib.error:
            raw = b""
        unfiltered = not any(raw[::filter_byte_and_pixels])
        if len(raw) == size and unfiltered:
            return [[bool(raw[y * scale * filter_byte_and_pixels + 1 + x * scale // 8] & 0x80 >> x * scale % 8)
                     for x in range(WIDTH)] for y in range(HEIGHT)]
    raise Failed(f"{path}: not a screen saved by savePNG or remote.py")


def is_screen(path):
    try:
        screen(path)
    except (Failed, OSError):
        return False
    return True


def files_to_show(folder, out, names):
    if names:
        return [folder / (name if name.lower().endswith(".png") else name + ".png") for name in names]
    earlier_sheet = out.resolve()
    pngs = (p for p in folder.iterdir() if p.suffix.lower() == ".png" and p.resolve() != earlier_sheet)
    return sorted(pngs, key=lambda p: p.stem)


def library_font():
    """{character: (width, height, x, y, advance, bits)} of the 10px font of the library."""
    code = FONT_HEADER.read_text("utf-8")
    bits = bytes(map(int, re.findall(r"\d+", re.search(r"body_bits\[\] = \{(.*?)\};", code, re.S)[1])))
    table = re.search(r"body_glyphs\[\] = \{(.*?)\};", code, re.S)[1]
    glyphs = {}
    for entry in re.findall(r"\{([^{}]+)\}", table):
        codepoint, width, height, x, y, advance, offset = map(int, entry.split(","))
        glyphs[chr(codepoint)] = width, height, x, y, advance, bits[offset:offset + (width + 7) // 8 * height]
    return glyphs


def wrap(name, glyphs):
    """The name, broken into lines no wider than a screen."""
    lines, used = [""], 0
    for c in name:
        advance = glyphs.get(c, MISSING_GLYPH)[4]
        if used + advance > WIDTH:
            lines.append("")
            used = 0
        lines[-1] += c
        used += advance
    return lines


def write(rows, left, top, line, glyphs):
    for c in line:
        width, height, x, y, advance, bits = glyphs.get(c, MISSING_GLYPH)
        for j in range(height):
            for i in range(width):
                if bits[j * ((width + 7) // 8) + i // 8] & 0x80 >> i % 8:
                    rows[top + y + j][left + x + i] = LIT
        left += advance


def sheet(pictures):
    """The rows of grey levels of the sheet for [(name, screen)], before SHEET_SCALE."""
    glyphs = library_font()
    labels = [wrap(unicodedata.normalize("NFC", name), glyphs) for name, _ in pictures]
    label_height = LINE_HEIGHT * max(map(len, labels))
    cell_width, cell_height = WIDTH + MARGIN, label_height + HEIGHT + MARGIN
    grid_rows = (len(pictures) + COLUMNS - 1) // COLUMNS
    rows = [bytearray([BACKGROUND]) * (COLUMNS * cell_width) for _ in range(grid_rows * cell_height)]
    for i, ((_, lit), lines) in enumerate(zip(pictures, labels)):
        left, top = i % COLUMNS * cell_width + MARGIN // 2, i // COLUMNS * cell_height
        for n, line in enumerate(lines):
            write(rows, left, top + n * LINE_HEIGHT + ASCENT_ABOVE_DIGITS, line, glyphs)
        for y, row in enumerate(lit):
            rows[top + label_height + y][left:left + WIDTH] = bytes(LIT if on else DARK for on in row)
    return rows


def png(rows):
    """An 8-bit grey PNG of `rows`, each pixel SHEET_SCALE times as large."""
    no_filter = b"\0"
    raw = b"".join((no_filter + bytes(v for v in row for _ in range(SHEET_SCALE))) * SHEET_SCALE for row in rows)
    chunk = lambda kind, body: struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    header = struct.pack(">IIBBBBB", len(rows[0]) * SHEET_SCALE, len(rows) * SHEET_SCALE, 8, 0, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b"")


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("folder", type=pathlib.Path)
    a.add_argument("out", type=pathlib.Path)
    a.add_argument("names", nargs="*", metavar="name", help="with or without .png")
    args = a.parse_args()
    try:
        if is_screen(args.out):
            raise Failed(f"{args.out}: this is a saved screen, not writing over it. Name the sheet after the folder")
        files = files_to_show(args.folder, args.out, args.names)
        if not files:
            raise Failed(f"{args.folder}: no PNG files")
        args.out.write_bytes(png(sheet([(p.stem, screen(p)) for p in files])))
    except (Failed, OSError) as e:
        raise SystemExit(str(e))
    print(f"saved {args.out}: {len(files)} screens")


if __name__ == "__main__":
    main()
