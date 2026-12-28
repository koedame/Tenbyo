# Contributing

Issues and pull requests are welcome. Reports from real hardware help most: say which board, which panel and which
bus you used, and add a photo if something looks wrong.

## Before you open a pull request

- Run `sh extras/test/run.sh`. It needs only a C++17 compiler.
- If you meant to change how something looks, update the reference with
  `sh extras/test/run.sh golden > extras/test/golden.txt` and say so in the pull request.
- If you changed `extras/mkfont.py`, `extras/mkimage.py`, `extras/remote.py`, `extras/sheet.py` or `extras/web/site.py`, also run `python3 extras/test/site_test.py`, and `pip install -r extras/test/requirements.txt` followed by `python3 extras/test/tools_test.py`. `site_test.py` needs Node.js.
- If you changed `extras/mkfont.py`, `extras/pio_font.py` or `project_include.cmake`, CI also builds with PlatformIO (`extras/test/pio-font.sh`) and ESP-IDF (`extras/test/idf-font.sh`).
- If you changed the website, run `python3 extras/web/site.py` and then `node --test extras/web/worker/test.mjs extras/web/sketch.test.mjs extras/web/highlight.test.mjs extras/web/page.test.mjs`. CI also builds the offered sketches on every board; `extras/web/boards.mjs` writes them.
- Do not edit generated files by hand: `src/TenbyoFont.h`, `ExtraFont.h`, `WebFont.h` and `extras/web/kit.js`.
- Do not add code, fonts or images copied from another project unless the license allows it. Say where they come from.
- Keep one change per pull request.

## License of your contribution

Your contribution is licensed under the same terms as the files it changes: [MIT](LICENSE) for the code, and the
SIL Open Font License 1.1 for glyphs derived from Fusion Pixel Font (see [NOTICE.md](NOTICE.md)). By opening a pull
request you agree to that. There is no contributor license agreement.

## Security problems

Report them privately as described in [SECURITY.md](SECURITY.md), not in an issue.
