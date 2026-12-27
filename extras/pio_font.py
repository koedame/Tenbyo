# SPDX-License-Identifier: MIT
"""PlatformIO: before each build, rebuild the extra font if it lacks a character. In platformio.ini:

  extra_scripts = pre:components/Tenbyo/extras/pio_font.py   ; wherever Tenbyo is
  custom_tenbyo_font = src/ExtraFont.h
  custom_tenbyo_sources = src/*.cpp src/*.h                  ; the files that hold the text
  ; custom_tenbyo_small_kanji = yes
  ; custom_tenbyo_ranges = kana jis1                         ; for text that arrives at run time
"""
import glob, inspect, os, subprocess
from SCons.Script import COMMAND_LINE_TARGETS

Import("env")


def fail(message):
    print("tenbyo: " + message)
    env.Exit(1)


def update_font():
    project = env.subst("$PROJECT_DIR")
    option = lambda name: env.GetProjectOption(name, "").split()
    font, patterns = option("custom_tenbyo_font"), option("custom_tenbyo_sources")
    if len(font) != 1 or not patterns:
        return fail("set custom_tenbyo_font (one header) and custom_tenbyo_sources in platformio.ini")
    header = os.path.join(project, font[0])
    sources = []
    for pattern in patterns:
        found = sorted(glob.glob(os.path.join(glob.escape(project), pattern), recursive=True))
        files = [path for path in found if os.path.isfile(path)]
        if not files and not glob.has_magic(pattern):
            return fail("custom_tenbyo_sources: no such file: " + pattern)
        if not files:
            print("tenbyo: warning: custom_tenbyo_sources: nothing matches " + pattern)
        sources += files
    if all(os.path.abspath(source) == os.path.abspath(header) for source in sources):
        return fail("custom_tenbyo_sources matches no file to read")
    mkfont = os.path.join(os.path.dirname(os.path.abspath(inspect.getfile(inspect.currentframe()))), "mkfont.py")
    small_kanji = " ".join(option("custom_tenbyo_small_kanji")).lower()
    if small_kanji not in ("", "yes", "true", "on", "1", "no", "false", "off", "0"):
        return fail("custom_tenbyo_small_kanji must be yes or no, not " + small_kanji)
    flags = ["--small-kanji"] if small_kanji in ("yes", "true", "on", "1") else []
    for name in option("custom_tenbyo_ranges"):
        flags += ["--range", name]
    command = [env.subst("$PYTHONEXE"), mkfont, "--if-stale", "-o", header]
    if subprocess.call(command + flags + sources):
        fail("the extra font is not up to date (see above)")


if not (env.IsCleanTarget() or env.IsIntegrationDump() or "compiledb" in COMMAND_LINE_TARGETS):
    update_font()
