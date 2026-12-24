# Contributing

Issues and pull requests are welcome. Reports from real hardware help most: say which board, which panel and which
bus you used, and add a photo if something looks wrong.

## Before you open a pull request

- Run `sh extras/test/run.sh`. It needs only a C++17 compiler.
- If you meant to change how something looks, update the reference with
  `sh extras/test/run.sh golden > extras/test/golden.txt` and say so in the pull request.
- Do not edit generated files by hand: `src/TenbyoFont.h`, `ExtraFont.h`, `WebFont.h` and `extras/web/index.html`.
- Do not add code, fonts or images copied from another project unless the license allows it. Say where they come from.
- Keep one change per pull request.

## License of your contribution

Your contribution is licensed under the same terms as the files it changes: [MIT](LICENSE) for the code, and the
SIL Open Font License 1.1 for glyphs derived from Fusion Pixel Font (see [NOTICE.md](NOTICE.md)). By opening a pull
request you agree to that. There is no contributor license agreement.

## Security problems

Report them privately as described in [SECURITY.md](SECURITY.md), not in an issue.
