#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""python3 extras/test/tools_test.py: what extras/mkfont.py and extras/mkimage.py refuse, warn about and write. Needs: pip install pillow fonttools brotli"""
import contextlib, io, pathlib, re, subprocess, sys, tempfile, unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "extras"))
import mkfont
from PIL import Image


def run(script, *args, cwd=None):
    return subprocess.run([sys.executable, str(ROOT / "extras" / script), *map(str, args)], cwd=cwd, capture_output=True, text=True)


class MkFont(unittest.TestCase):
    def setUp(self):
        self.dir = pathlib.Path(tempfile.mkdtemp(prefix="tenbyo-tools-"))

    def source(self, text):
        p = self.dir / "sketch.ino"; p.write_text(text, "utf-8"); return p

    def test_when_a_glyph_is_missing_from_the_font_the_character_is_named_in_a_warning_and_the_rest_are_still_made(self):
        out = io.StringIO()
        with contextlib.redirect_stdout(out): glyphs, _ = mkfont.ttf(8, ["a", "ሴ", "日"])
        self.assertIn("not in the 8px font: ሴ", out.getvalue())
        self.assertEqual([g[0] for g in glyphs], [ord("a"), ord("日")])

    def test_when_a_sketch_has_only_latin_text_nothing_is_written_and_the_tool_says_why(self):
        target = self.dir / "ExtraFont.h"
        r = run("mkfont.py", "-o", target, self.source('const char* s = "Hello, ¡hola! 50℃ …";'))
        self.assertNotEqual(r.returncode, 0); self.assertIn("nothing to do", r.stderr); self.assertFalse(target.exists())

    def test_when_a_sketch_has_japanese_text_a_header_is_written_with_a_glyph_for_each_character(self):
        target = self.dir / "ExtraFont.h"
        r = run("mkfont.py", "-o", target, self.source('const char* s = "目標温度ア";'))
        self.assertEqual(r.returncode, 0, r.stderr); self.assertIn("5 characters", r.stdout)
        code = target.read_text("utf-8")
        for c in "目標温度ア": self.assertRegex(code, rf"\{{{ord(c)},")
        self.assertIn("inline void useExtraFont()", code)

    def test_when_a_kanji_is_asked_for_it_is_made_at_10px_only_unless_small_kanji_is_given(self):
        def counts(*flags):
            target = self.dir / "F.h"
            r = run("mkfont.py", "-o", target, *flags, self.source('"目ア"')); self.assertEqual(r.returncode, 0, r.stderr)
            code = target.read_text("utf-8")
            return [len(re.findall(r"\{(\d+),\d+,\d+,-?\d+,-?\d+,\d+,\d+\}", code.split(f"{n}_glyphs[]")[1].split("};")[0])) for n in ("small", "body")]
        self.assertEqual(counts(), [1, 2]); self.assertEqual(counts("--small-kanji"), [2, 2])

    def test_when_a_character_is_not_in_the_font_the_header_is_still_written_without_it(self):
        target = self.dir / "F.h"
        r = run("mkfont.py", "-o", target, self.source('"ሴア"'))
        self.assertEqual(r.returncode, 0, r.stderr); self.assertIn("not in the 8px font: ሴ", r.stdout)
        self.assertNotIn(f"{{{ord('ሴ')},", target.read_text("utf-8"))

    def test_when_the_output_file_is_also_a_source_its_own_characters_are_not_read_again(self):
        target = self.dir / "F.h"; target.write_text('// "イ"\n', "utf-8")
        r = run("mkfont.py", "-o", target, self.source('"ア"'), target)
        self.assertEqual(r.returncode, 0, r.stderr); self.assertIn("1 characters", r.stdout)

    def test_when_the_glyph_bits_reach_65536_bytes_the_tool_refuses_and_one_byte_less_is_accepted(self):
        glyph = lambda n: (65, 8, n, 0, 0, 8, [0] * n)
        lines, _ = mkfont.emit("f", [glyph(65535)], 8, "const Font f")
        self.assertTrue(lines[0].startswith("static const uint8_t f_bits[]"))
        with self.assertRaisesRegex(AssertionError, "too many glyphs"): mkfont.emit("f", [glyph(65536)], 8, "const Font f")

    def test_when_the_tool_is_run_without_files_or_without_an_output_it_prints_the_usage(self):
        for args in ([], ["-o", str(self.dir / "x.h")], [str(self.source('"a"'))]):
            r = run("mkfont.py", *args); self.assertNotEqual(r.returncode, 0); self.assertIn("usage: mkfont.py", r.stderr)

    def test_when_string_literals_are_read_each_character_is_taken_once_and_control_and_astral_ones_are_left_out(self):
        got = mkfont.literals([self.source('a = "ab日" "日\t😀"; b = 5;')])
        self.assertEqual(got, {"a", "b", "日"})

    def test_when_a_comment_holds_a_single_quote_mark_the_strings_after_it_are_still_read(self):
        got = mkfont.literals([self.source('int w = 128; // 0.96" panel\nconst char* a = "設定"; const char* b = "保存";')])
        self.assertEqual(got, {"設", "定", "保", "存"})

    def test_when_a_block_comment_holds_a_single_quote_mark_the_strings_after_it_are_still_read(self):
        got = mkfont.literals([self.source('/* 0.96" panel\n   and 1.3" panel */ const char* a = "設定";')])
        self.assertEqual(got, {"設", "定"})

    def test_when_a_comment_holds_a_quoted_text_its_characters_are_not_collected(self):
        got = mkfont.literals([self.source('// "削除" is not shown\n/* "取消" neither */ const char* a = "設定";')])
        self.assertEqual(got, {"設", "定"})

    def test_when_a_string_holds_slashes_it_is_not_cut_at_them(self):
        got = mkfont.literals([self.source('const char* u = "http://例.jp/*開*/"; const char* v = "保存";')])
        self.assertTrue({"例", "開", "保", "存"} <= got)

    def test_when_a_char_constant_is_a_double_quote_it_does_not_open_a_string(self):
        got = mkfont.literals([self.source("char q = '\"'; const char* a = \"設定\"; char r = '\\\\'; // \"取\"")])
        self.assertEqual(got, {"設", "定"})

    def test_when_a_string_holds_an_escaped_quote_mark_it_goes_on_to_the_closing_one(self):
        got = mkfont.literals([self.source('const char* a = "言\\"設\\"定"; // "x"')])
        self.assertEqual(got, {"言", "設", "定", "\\", '"'})

    def test_when_a_comment_ends_at_a_line_end_the_next_line_is_code(self):
        got = mkfont.literals([self.source('// note\nconst char* a = "設定";')])
        self.assertEqual(got, {"設", "定"})

    def test_when_a_string_is_never_closed_it_ends_at_the_line_end_and_the_next_line_is_still_read(self):
        got = mkfont.literals([self.source('const char* a = "設定;\nconst char* b = "保存";')])
        self.assertTrue({"保", "存"} <= got)

    def test_when_a_character_is_at_the_edge_of_the_basic_plane_it_is_kept_and_the_next_one_is_dropped_without_a_message(self):
        out = io.StringIO()
        with contextlib.redirect_stdout(out): got = mkfont.literals([self.source('"\uffff\U00010000"')])
        self.assertEqual(got, {"\uffff"}); self.assertEqual(out.getvalue(), "")

    def test_when_an_icon_is_in_tenbyo_h_it_is_drawn_in_mkfont_in_the_same_order(self):
        enum = re.search(r"enum class Icon[^{]*\{([^}]*)\}", (ROOT / "src/Tenbyo.h").read_text("utf-8"))[1]
        names = [n.strip().upper() for n in enum.replace("\n", " ").split(",")]
        self.assertEqual(names, mkfont.ICONS[::2] + ["COUNT"])
        for rows in mkfont.ICONS[1::2]: self.assertRegex(rows, r"([.#]{8}\|){7}[.#]{8}")

    def test_when_the_glyphs_are_packed_each_row_is_padded_to_whole_bytes_with_the_leftmost_dot_in_the_top_bit(self):
        im = Image.new("1", (9, 2)); im.putpixel((0, 0), 1); im.putpixel((8, 0), 1); im.putpixel((8, 1), 1)
        self.assertEqual(mkfont.pack(im), [0b10000000, 0b10000000, 0, 0b10000000])


class MkImage(unittest.TestCase):
    def setUp(self):
        self.dir = pathlib.Path(tempfile.mkdtemp(prefix="tenbyo-tools-"))

    def picture(self, size, left=255, right=0, mode="L"):
        im = Image.new(mode, size, right)
        for x in range(size[0] // 2):
            for y in range(size[1]): im.putpixel((x, y), left)
        p = self.dir / "in.png"; im.save(p); return p

    def make(self, picture, *flags, name="Logo.h"):
        r = run("mkimage.py", picture, "-o", self.dir / name, *flags)
        return r, (self.dir / name)

    def numbers(self, header, name):
        return [int(v) for v in re.search(rf"{name}\[\] = \{{(.*?)\}};", header.read_text("utf-8"), re.S)[1].replace("\n", "").split(",")]

    def test_when_the_picture_is_wider_than_the_panel_the_tool_refuses_and_names_the_panel(self):
        r, out = self.make(self.picture((200, 20)), "--width", 129)
        self.assertNotEqual(r.returncode, 0); self.assertIn("128x64", r.stderr); self.assertFalse(out.exists())

    def test_when_the_picture_is_taller_than_the_panel_the_tool_refuses(self):
        r, out = self.make(self.picture((20, 200)), "--height", 65)
        self.assertNotEqual(r.returncode, 0); self.assertIn("128x64", r.stderr); self.assertFalse(out.exists())

    def test_when_the_picture_is_exactly_128_by_64_it_is_accepted_at_that_size(self):
        r, out = self.make(self.picture((128, 64)), "--threshold", 128)
        self.assertEqual(r.returncode, 0, r.stderr); self.assertIn("128x64, 1024 bytes", r.stdout)
        text = out.read_text("utf-8"); self.assertIn("LOGO_W = 128, LOGO_H = 64", text)

    def test_when_no_size_is_given_a_large_picture_is_scaled_down_to_fit_with_its_proportions(self):
        r, out = self.make(self.picture((512, 128)), "--threshold", 128)
        self.assertEqual(r.returncode, 0, r.stderr); self.assertIn("128x32", r.stdout)

    def test_when_a_tall_picture_has_no_size_it_is_scaled_to_the_height_of_the_panel_and_a_small_one_is_not_enlarged(self):
        r, _ = self.make(self.picture((64, 256)), "--threshold", 128); self.assertEqual(r.returncode, 0, r.stderr); self.assertIn("16x64", r.stdout)
        r, _ = self.make(self.picture((20, 10)), "--threshold", 128); self.assertEqual(r.returncode, 0, r.stderr); self.assertIn("20x10", r.stdout)

    def test_when_only_a_width_is_given_the_height_follows_the_proportions(self):
        r, _ = self.make(self.picture((100, 50)), "--width", 40, "--threshold", 128)
        self.assertEqual(r.returncode, 0, r.stderr); self.assertIn("40x20", r.stdout)

    def test_when_the_left_half_is_bright_its_bits_are_lit_from_the_top_bit_and_the_padding_of_each_row_is_not(self):
        r, out = self.make(self.picture((10, 2)), "--threshold", 128)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(self.numbers(out, "LOGO"), [0b11111000, 0, 0b11111000, 0])

    def test_when_invert_is_given_the_dark_pixels_are_the_lit_ones(self):
        r, out = self.make(self.picture((10, 2)), "--threshold", 128, "--invert")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(self.numbers(out, "LOGO"), [0b00000111, 0b11000000, 0b00000111, 0b11000000])

    def test_when_the_picture_is_transparent_the_transparent_pixels_are_dark(self):
        im = Image.new("RGBA", (8, 1), (255, 255, 255, 0)); im.putpixel((0, 0), (255, 255, 255, 255))
        p = self.dir / "t.png"; im.save(p)
        r, out = self.make(p, "--threshold", 128); self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(self.numbers(out, "LOGO"), [0b10000000])

    def test_when_a_name_is_given_or_not_the_symbols_are_named_from_it_or_from_the_file_with_odd_characters_replaced(self):
        p = self.picture((8, 1))
        r, out = self.make(p, "--threshold", 1, name="my-logo.h"); self.assertEqual(r.returncode, 0, r.stderr)
        self.assertIn("MY_LOGO_W", out.read_text("utf-8"))
        r, out = self.make(p, "--threshold", 1, "--name", "Splash"); self.assertIn("SPLASH_H", out.read_text("utf-8"))

    def test_when_the_header_is_written_it_says_which_picture_it_came_from_and_is_a_valid_c_header(self):
        r, out = self.make(self.picture((16, 8)), "--threshold", 128); self.assertEqual(r.returncode, 0, r.stderr)
        text = out.read_text("utf-8")
        self.assertTrue(text.startswith("// Generated by extras/mkimage.py from in.png")); self.assertIn("#pragma once", text)
        self.assertEqual(len(self.numbers(out, "LOGO")), 2 * 8)


if __name__ == "__main__": unittest.main()
