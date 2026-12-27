#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""python3 extras/test/tools_test.py: what extras/mkfont.py, extras/mkimage.py, extras/remote.py and extras/sheet.py refuse, warn about and write. Needs: pip install pillow fonttools brotli pyserial, and a C++17 compiler"""
import contextlib, io, os, pathlib, re, struct, subprocess, sys, tempfile, unittest, zlib

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "extras"))
import mkfont
import remote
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


class MkFontCheck(unittest.TestCase):
    def setUp(self):
        self.dir = pathlib.Path(tempfile.mkdtemp(prefix="tenbyo-tools-"))
        self.header = self.dir / "ExtraFont.h"

    def source(self, text):
        p = self.dir / "sketch.ino"; p.write_text(text, "utf-8"); return p

    def build(self, text, *flags):
        r = run("mkfont.py", "-o", self.header, *flags, self.source(text)); self.assertEqual(r.returncode, 0, r.stderr)

    def bare(self, mode, *flags):
        """Runs mkfont.py with no installed packages at all (-S)."""
        return subprocess.run([sys.executable, "-S", str(ROOT / "extras/mkfont.py"), mode, "-o", str(self.header), *flags, str(self.dir / "sketch.ino")],
                              capture_output=True, text=True, encoding="utf-8", env={**os.environ, "PYTHONIOENCODING": "utf-8"})

    def test_when_the_header_holds_every_character_the_check_passes_without_any_package(self):
        self.build('"設定ア"')
        r = self.bare("--check")
        self.assertEqual(r.returncode, 0, r.stderr); self.assertIn("up to date", r.stdout)

    def test_when_a_text_gains_a_character_the_check_fails_names_it_and_writes_nothing(self):
        self.build('"設定"'); before = self.header.read_bytes(); self.source('"設定保存"')
        r = self.bare("--check")
        self.assertNotEqual(r.returncode, 0); self.assertIn("no glyph for 保 存", r.stderr)
        self.assertEqual(self.header.read_bytes(), before)

    def test_when_a_new_text_is_a_raw_string_over_several_lines_the_check_names_its_characters(self):
        self.build('"設"'); self.source('auto a = R"(say "\n保)"; auto b = u8R"x(存)x";')
        r = self.bare("--check")
        self.assertNotEqual(r.returncode, 0); self.assertIn("no glyph for 保 存", r.stderr)

    def test_when_a_new_text_stands_between_a_digit_separator_and_a_character_literal_the_check_names_it(self):
        self.build('"設"'); self.source("int x = 10'000; const char* s = \"保\"; char q = 'q';")
        r = self.bare("--check")
        self.assertNotEqual(r.returncode, 0); self.assertIn("no glyph for 保", r.stderr)

    def test_when_there_is_no_header_and_no_text_needs_one_both_modes_pass_and_make_nothing(self):
        self.source('"hello"')
        for mode in ("--check", "--if-stale"):
            r = self.bare(mode)
            self.assertEqual(r.returncode, 0, r.stderr); self.assertFalse(self.header.exists())

    def test_when_a_text_loses_a_character_the_header_still_passes(self):
        self.build('"設定"'); self.source('"設"')
        self.assertEqual(self.bare("--check").returncode, 0)

    def test_when_there_is_no_header_the_check_fails_and_does_not_make_one(self):
        self.source('"設定"')
        r = self.bare("--check")
        self.assertNotEqual(r.returncode, 0); self.assertIn("does not exist", r.stderr); self.assertFalse(self.header.exists())

    def test_when_a_character_is_in_no_font_the_header_that_was_built_for_it_is_not_stale(self):
        self.build('"ሴア"')
        self.assertIn("U+1234", self.header.read_text("utf-8"))
        r = self.bare("--check"); self.assertEqual(r.returncode, 0, r.stderr)

    def test_when_small_kanji_is_newly_asked_for_the_header_made_without_it_is_stale(self):
        self.build('"目ア"')
        r = self.bare("--check", "--small-kanji")
        self.assertNotEqual(r.returncode, 0); self.assertIn("no glyph for 目", r.stderr)
        self.build('"目ア"', "--small-kanji")
        self.assertEqual(self.bare("--check", "--small-kanji").returncode, 0)

    def test_when_the_header_is_up_to_date_if_stale_leaves_it_alone_without_any_package(self):
        self.build('"設定"'); before = self.header.stat().st_mtime_ns
        r = self.bare("--if-stale")
        self.assertEqual((r.returncode, r.stdout, r.stderr), (0, "", "")); self.assertEqual(self.header.stat().st_mtime_ns, before)

    def test_when_the_header_is_stale_if_stale_rebuilds_it(self):
        self.build('"設定"')
        r = run("mkfont.py", "--if-stale", "-o", self.header, self.source('"設定保存"'))
        self.assertEqual(r.returncode, 0, r.stderr); self.assertIn("4 characters", r.stdout)
        self.assertIn(f"{{{ord('保')},", self.header.read_text("utf-8"))

    def test_when_the_header_is_stale_and_the_packages_are_missing_if_stale_fails_says_what_to_install_and_keeps_it(self):
        self.build('"設定"'); before = self.header.read_bytes(); self.source('"設定保存"')
        r = self.bare("--if-stale")
        self.assertNotEqual(r.returncode, 0); self.assertNotIn("Traceback", r.stderr)
        self.assertIn("no glyph for 保 存", r.stderr); self.assertIn("-m pip install pillow fonttools brotli", r.stderr)
        self.assertEqual(self.header.read_bytes(), before)

    def test_when_check_and_if_stale_are_given_together_the_tool_refuses(self):
        self.source('"設定"')
        r = self.bare("--check", "--if-stale")
        self.assertNotEqual(r.returncode, 0); self.assertIn("not allowed with", r.stderr)


class MkFontRange(unittest.TestCase):
    def setUp(self):
        self.dir = pathlib.Path(tempfile.mkdtemp(prefix="tenbyo-tools-"))
        self.header = self.dir / "ExtraFont.h"

    source, build, bare = MkFontCheck.source, MkFontCheck.build, MkFontCheck.bare

    def glyphs(self, table):
        code = self.header.read_text("utf-8")
        return {chr(int(n)) for n in re.findall(r"\{(\d+),", re.search(rf"{table}_glyphs\[\] = \{{(.*?)\}};", code, re.S)[1])}

    def test_when_the_kana_range_is_asked_for_characters_no_source_has_are_in_both_sizes(self):
        self.build('"hello"', "--range", "kana")
        for table in ("small", "body"): self.assertLessEqual(set("ぁんァヶー・、。「」Ａｚ０！ｱﾝﾟ￥々"), self.glyphs(table))

    def test_when_jis1_is_asked_for_its_2965_kanji_are_only_in_the_10px_font(self):
        self.build('"hello"', "--range", "jis1")
        body = self.glyphs("body")
        self.assertEqual(len(body), 2965); self.assertLessEqual(set("亜腕"), body)
        self.assertNotIn("弌", body)
        self.assertEqual(self.glyphs("small"), set())

    def test_when_every_range_is_asked_for_with_small_kanji_both_fonts_fit_and_keep_the_text_of_the_sources(self):
        self.build('"弌"', "--range", "kana", "--range", "jis1", "--small-kanji")
        for table in ("small", "body"): self.assertLessEqual(set("弌亜あ"), self.glyphs(table))

    def test_when_the_font_lacks_characters_of_a_range_only_the_ones_in_the_sources_are_warned_about(self):
        r = run("mkfont.py", "-o", self.header, "--range", "kana", self.source('"hello"'))
        self.assertEqual(r.returncode, 0, r.stderr); self.assertNotIn("warning", r.stdout)
        self.assertIn("Not in the 8px font", self.header.read_text("utf-8"))
        r = run("mkfont.py", "-o", self.header, "--range", "kana", self.source('"ゔ"'))
        self.assertIn("warning: not in the 8px font: ゔ\n", r.stdout)

    def test_when_the_header_was_made_with_the_same_ranges_the_check_passes_without_any_package(self):
        self.build('"設定"', "--range", "jis1", "--range", "kana")
        r = self.bare("--check", "--range", "kana", "--range", "jis1", "--range", "kana")
        self.assertEqual(r.returncode, 0, r.stderr)

    def test_when_a_range_is_newly_asked_for_the_check_fails_and_names_the_ranges_and_if_stale_rebuilds(self):
        self.build('"設定"')
        r = self.bare("--check", "--range", "kana")
        self.assertNotEqual(r.returncode, 0); self.assertIn("made with the ranges (none), now asked for kana", r.stderr)
        r = run("mkfont.py", "--if-stale", "-o", self.header, "--range", "kana", self.source('"設定"'))
        self.assertEqual(r.returncode, 0, r.stderr); self.assertIn("あ", self.glyphs("body"))

    def test_when_a_range_is_no_longer_asked_for_if_stale_drops_its_characters(self):
        self.build('"設定"', "--range", "kana")
        r = run("mkfont.py", "--if-stale", "-o", self.header, self.source('"設定"'))
        self.assertEqual(r.returncode, 0, r.stderr); self.assertEqual(self.glyphs("body"), set("設定"))

    def test_when_the_only_range_is_dropped_and_the_sources_are_latin_the_check_fails_and_if_stale_empties_the_fonts(self):
        self.build('"hello"', "--range", "kana")
        r = self.bare("--check")
        self.assertNotEqual(r.returncode, 0); self.assertIn("made with the ranges kana, now asked for (none)", r.stderr)
        r = run("mkfont.py", "--if-stale", "-o", self.header, self.source('"hello"'))
        self.assertEqual(r.returncode, 0, r.stderr); self.assertEqual(self.glyphs("small") | self.glyphs("body"), set())
        self.assertEqual(self.bare("--check").returncode, 0)

    def test_when_an_unknown_range_is_asked_for_the_tool_refuses_and_names_the_known_ones(self):
        r = run("mkfont.py", "-o", self.header, "--range", "jis2", self.source('"設定"'))
        self.assertNotEqual(r.returncode, 0); self.assertIn("jis1", r.stderr); self.assertIn("kana", r.stderr)
        self.assertFalse(self.header.exists())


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



@unittest.skipUnless(hasattr(os, "openpty"), "needs a pseudo-terminal")
class Remote(unittest.TestCase):
    """extras/remote.py against extras/test/remote_board.cpp, over a pseudo-terminal."""

    @classmethod
    def setUpClass(cls):
        cls.dir = pathlib.Path(tempfile.mkdtemp(prefix="tenbyo-remote-"))
        cls.board = cls.dir / "board"
        sources = [ROOT / "extras/test/remote_board.cpp", *sorted((ROOT / "src").glob("*.cpp"))]
        subprocess.run([os.environ.get("CXX", "g++"), "-std=c++17", "-Wall", "-Wextra", "-Werror", f"-I{ROOT / 'src'}",
                        *map(str, sources), "-o", str(cls.board)], check=True)
        cls.first, cls.after, cls.saved = (cls.dir / f"pc-{n}.png" for n in ("first", "after", "saved"))
        subprocess.run([str(cls.board), str(cls.first), str(cls.after), str(cls.saved)], check=True)

    def setUp(self):
        import tty
        self.master, self.slave = os.openpty()
        tty.setraw(self.slave)
        self.addCleanup(os.close, self.master); self.addCleanup(os.close, self.slave)

    def switch_on(self, *args):
        board = subprocess.Popen([str(self.board), *args], stdin=self.master, stdout=self.master)
        self.addCleanup(board.wait); self.addCleanup(board.kill)

    def tool(self, *args):
        return run("remote.py", os.ttyname(self.slave), *args, cwd=self.dir)

    def test_when_buttons_are_pressed_between_two_pictures_both_are_the_same_bytes_as_the_pictures_made_on_a_pc(self):
        self.switch_on()
        r = self.tool("first.png", "down", "ok", "up", "after.png")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual((self.dir / "first.png").read_bytes(), self.first.read_bytes())
        self.assertEqual((self.dir / "after.png").read_bytes(), self.after.read_bytes())
        self.assertNotEqual(self.first.read_bytes(), self.after.read_bytes())

    def test_when_a_scale_is_given_the_picture_has_that_size(self):
        self.switch_on()
        r = self.tool("--scale", "2", "small.png")
        self.assertEqual(r.returncode, 0, r.stderr)
        with Image.open(self.dir / "small.png") as im: self.assertEqual(im.size, (256, 128))

    def test_when_presses_are_joined_by_a_comma_they_are_accepted_one_after_the_other(self):
        self.switch_on()
        r = self.tool("down,ok,up", "wait:10", "joined.png")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual((self.dir / "joined.png").read_bytes(), self.after.read_bytes())

    def test_when_the_board_is_slower_than_the_pc_the_picture_after_a_long_press_is_still_taken_after_the_release(self):
        self.switch_on("slow")
        r = self.tool("down", "ok", "up", "ok:700", "held.png")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual((self.dir / "held.png").read_bytes(), self.saved.read_bytes())

    def test_when_a_step_is_not_understood_the_tool_stops_before_it_opens_the_port(self):
        for word in ("left", "ok:0", "ok:10001", "turn:0", "turn:101", "wait:x", "ok,shot.jpg", ""):
            r = self.tool("first.png", word)
            self.assertNotEqual(r.returncode, 0, word); self.assertIn("not a step", r.stderr, word)
        self.assertFalse((self.dir / "first.png").exists())

    def test_when_nothing_answers_the_tool_says_what_to_check(self):
        class Silent:
            in_waiting = 0
            def reset_input_buffer(self): pass
            def write(self, data): pass
            def read(self, n): return b""
        board = remote.Board(Silent(), 115200); board.patience = 0.01
        wait, remote.BOOT_S = remote.BOOT_S, 0.05
        self.addCleanup(setattr, remote, "BOOT_S", wait)
        with self.assertRaisesRegex(remote.Failed, "remote.feed"): board.connect()

    def test_when_the_board_answers_late_the_replies_left_over_from_its_start_are_not_taken_for_later_ones(self):
        class Slow:
            in_waiting = 0
            def __init__(self): self.out = []
            def reset_input_buffer(self): pass
            def write(self, data):
                if not self.out: self.out = [b"tb:shot 0\n", b"tb:shot 1\n", b"tb:shot 2\n"]
            def read(self, n): return self.out.pop(0) if self.out else b""
        port = Slow()
        board = remote.Board(port, 115200); board.patience = 0.01
        board.connect()
        self.assertEqual(port.out, []); self.assertEqual(board.pending, b"")

    def test_when_the_sketch_prints_its_own_lines_they_are_skipped(self):
        class Chatty:
            in_waiting = 0
            def __init__(self): self.out = [b"boot: hello\nwifi tb", b":ok\r\n"]
            def reset_input_buffer(self): pass
            def write(self, data): pass
            def read(self, n): return self.out.pop(0) if self.out else b""
        self.assertEqual(remote.Board(Chatty(), 115200).ask("key ok 100"), "tb:ok")

    def test_when_a_line_of_the_screen_is_broken_it_is_asked_for_again(self):
        board = remote.Board(None, 115200)
        answers = ["tb:shot 00ff", "tb:shot " + "a5" * 1024]
        board.ask = lambda request: answers.pop(0)
        self.assertEqual(board.screen(), b"\xa5" * 1024)

    def test_when_the_reply_to_a_press_is_lost_the_press_is_not_sent_again(self):
        board = remote.Board(None, 115200); sent = []
        board.ask = lambda request: sent.append(request)
        with self.assertRaisesRegex(remote.Failed, "nothing"): board.until_ok("key ok 100")
        self.assertEqual(sent, ["key ok 100"])

    def test_when_a_reply_holds_control_characters_the_error_shows_them_escaped(self):
        board = remote.Board(None, 115200)
        board.ask = lambda request: "tb:\x1b]0;x\x07"
        with self.assertRaises(remote.Failed) as raised: board.until_ok("key ok 100")
        self.assertTrue(str(raised.exception).isprintable(), ascii(str(raised.exception)))
        self.assertIn("\\x1b", str(raised.exception))


class Sheet(unittest.TestCase):
    def setUp(self):
        self.dir = pathlib.Path(tempfile.mkdtemp(prefix="tenbyo-sheet-"))
        self.out = self.dir / "out" / "sheet.png"; self.out.parent.mkdir()

    def screen(self, name, lit, scale=4):
        frame = bytearray(remote.FRAME_BYTES); frame[lit] = 0xFF
        (self.dir / f"{name}.png").write_bytes(remote.png(bytes(frame), scale))

    def sheet(self, *names, out=None):
        script = ROOT / "extras/sheet.py"
        return subprocess.run([sys.executable, "-S", str(script), str(self.dir), str(out or self.out), *names], capture_output=True, text=True)

    def assert_screen_at(self, name, column, row, lines=1):
        left, top = column * 132 + 2, row * (13 * lines + 68) + 13 * lines
        with Image.open(self.out) as sheet, Image.open(self.dir / f"{name}.png") as source:
            got = sheet.crop((2 * left, 2 * top, 2 * left + 256, 2 * top + 128))
            want = source.convert("L").resize((256, 128), Image.NEAREST)
            self.assertEqual(got.tobytes(), want.tobytes(), f"{name} is not at column {column}, row {row}")

    def label(self, column=0, lines=1):
        with Image.open(self.out) as sheet:
            return sheet.crop((column * 264 + 4, 0, column * 264 + 260, 26 * lines)).tobytes()

    def test_when_only_a_folder_is_given_every_screen_is_shown_three_to_a_row_by_name_without_any_package(self):
        for i, name in enumerate(("d", "b", "a", "c")): self.screen(name, i, scale=(1, 2, 4, 16)[i])
        r = self.sheet()
        self.assertEqual(r.returncode, 0, r.stderr); self.assertIn("4 screens", r.stdout)
        for i, name in enumerate(("a", "b", "c", "d")): self.assert_screen_at(name, i % 3, i // 3)
        with Image.open(self.out) as sheet: self.assertEqual(sheet.size, (3 * 264, 2 * 2 * (13 + 68)))

    def test_when_file_names_end_in_capital_png_they_are_shown_too_and_the_order_is_by_name_without_the_ending(self):
        self.screen("a-2", 1); self.screen("a", 0)
        (self.dir / "a-2.png").rename(self.dir / "a-2.PNG")
        r = self.sheet(); self.assertEqual(r.returncode, 0, r.stderr); self.assertIn("2 screens", r.stdout)
        with Image.open(self.out) as sheet:
            for column, lit in enumerate((0, 1)):
                self.assertEqual(sheet.getpixel((column * 264 + 4 + 2 * lit, 2 * 13)), 255)

    def test_when_the_output_is_left_out_and_a_saved_screen_takes_its_place_the_screen_is_kept_and_the_tool_stops(self):
        self.screen("a", 0); self.screen("b", 1); kept = (self.dir / "a.png").read_bytes()
        for names in ((), ("b",), ("a", "b")):
            with self.subTest(names):
                r = self.sheet(*names, out=self.dir / "a.png")
                self.assertNotEqual(r.returncode, 0); self.assertIn("a.png: this is a saved screen", r.stderr)
                self.assertEqual((self.dir / "a.png").read_bytes(), kept)

    def test_when_a_name_has_a_letter_and_its_accent_apart_it_is_drawn_as_the_one_letter(self):
        for name in ("\u00e9", "e\u0301"): self.screen(name, 0)
        r = self.sheet("\u00e9", "e\u0301"); self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(self.label(0), self.label(1))

    def test_when_names_are_given_with_or_without_png_only_those_screens_are_shown_in_that_order(self):
        for i, name in enumerate(("a", "b", "c")): self.screen(name, i)
        r = self.sheet("c.png", "a")
        self.assertEqual(r.returncode, 0, r.stderr); self.assertIn("2 screens", r.stdout)
        self.assert_screen_at("c", 0, 0); self.assert_screen_at("a", 1, 0)

    def test_when_the_sheet_is_written_into_the_folder_a_second_run_does_not_take_it_for_a_screen(self):
        self.screen("a", 0); out = self.dir / "sheet.png"
        self.assertEqual(self.sheet(out=out).returncode, 0)
        r = self.sheet(out=out); self.assertEqual(r.returncode, 0, r.stderr); self.assertIn("1 screens", r.stdout)

    def test_when_names_differ_the_labels_differ_and_a_character_the_font_lacks_is_drawn_as_a_box(self):
        for name in ("a", "b", "\u65e5", "\u672c"): self.screen(name, 0)
        r = self.sheet("a", "b", "\u65e5"); self.assertEqual(r.returncode, 0, r.stderr)
        a, b, box = self.label(0), self.label(1), self.label(2)
        self.assertNotEqual(a, b); self.assertIn(255, box)
        r = self.sheet("a", "b", "\u672c"); self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(self.label(2), box)

    def test_when_a_name_is_wider_than_its_screen_it_goes_on_the_next_line_and_every_screen_moves_down(self):
        long = "m" * 40
        self.screen(long, 1); self.screen("a", 2)
        r = self.sheet(); self.assertEqual(r.returncode, 0, r.stderr)
        with Image.open(self.out) as sheet: lines = (sheet.height // 2 - 68) // 13
        self.assertGreater(lines, 1)
        with Image.open(self.out) as sheet: self.assertIn(255, sheet.crop((268, 26, 524, 52)).tobytes())
        self.assert_screen_at("a", 0, 0, lines); self.assert_screen_at(long, 1, 0, lines)

    def test_when_a_file_is_not_a_screen_the_tool_names_it_and_writes_nothing(self):
        good = remote.png(bytes(remote.FRAME_BYTES), 1)
        cases = {"text": b"hello", "cut": good[:60], "empty": b""}
        for name, size, mode in (("colour", (128, 64), "RGB"), ("wide", (256, 64), "1"), ("huge", (128 * 17, 64 * 17), "1")):
            picture = io.BytesIO(); Image.new(mode, size).save(picture, "PNG"); cases[name] = picture.getvalue()
        rows = b"\x01" + bytes(16)
        chunk = lambda kind, body: struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
        cases["filtered"] = good[:8] + chunk(b"IHDR", struct.pack(">IIBBBBB", 128, 64, 1, 0, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows * 64)) + chunk(b"IEND", b"")
        for name, data in cases.items():
            with self.subTest(name):
                (self.dir / f"{name}.png").write_bytes(data)
                r = self.sheet(name)
                self.assertNotEqual(r.returncode, 0); self.assertIn(f"{name}.png: not a screen", r.stderr); self.assertFalse(self.out.exists())

    def test_when_a_named_screen_is_missing_or_the_folder_has_none_the_tool_says_which_and_writes_nothing(self):
        r = self.sheet(); self.assertNotEqual(r.returncode, 0); self.assertIn("no PNG files", r.stderr)
        r = self.sheet("home"); self.assertNotEqual(r.returncode, 0); self.assertIn("home.png", r.stderr)
        self.assertNotIn("Traceback", r.stderr); self.assertFalse(self.out.exists())


if __name__ == "__main__": unittest.main()
