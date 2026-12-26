// SPDX-License-Identifier: MIT
// A stand-in for a board, for tools_test.py: the screen code of the README example, fed from stdin.
//   remote_board                  runs like examples/RemoteScreen: serial on stdin and stdout
//   remote_board slow             the same, with its clock at a quarter of the speed of the PC's
//   remote_board a.png b.png c.png   what savePNG makes of the same screens on a PC: first, after Down, OK, Up, after OK
#include <TenbyoPNG.h>
#include <TenbyoRemote.h>
#include <TenbyoShell.h>
#include <poll.h>
#include <stdio.h>
#include <unistd.h>
using namespace tenbyo;

static bool light = true;
static int volume = 6;
static const Setting table[] = {Setting::flag("Light", Icon::Sun, &light), Setting::number("Volume", Icon::Speaker, &volume, 0, 10)};
static Form settings("Settings", table, 2);
static Shell shell(settings);
static Remote remote;

static void reply(const char* s) { if (write(1, s, strlen(s)) < 0) _exit(1); }
static void run(bool up, bool down, bool ok, bool back) {
  shell.keys.buttons(up, down, ok, back, 16);
  shell.frame(16);
}
static void press(bool up, bool down, bool ok) {
  run(up, down, ok, false);
  for (int i = 0; i < 30; i++) run(false, false, false, false);
}

int main(int argc, char** argv) {
  if (argc == 4) {
    press(false, false, false);
    bool saved = savePNG(shell.c, argv[1]);
    press(false, true, false); press(false, false, true); press(true, false, false);
    saved = savePNG(shell.c, argv[2]) && saved;
    press(false, false, true);
    return savePNG(shell.c, argv[3]) && saved ? 0 : 1;
  }
  const useconds_t frameTime = argc == 2 ? 64000 : 16000;
  for (;;) {
    pollfd in = {0, POLLIN, 0};
    while (poll(&in, 1, 0) > 0) {
      char ch;
      if (read(0, &ch, 1) != 1) return 0;
      remote.feed((unsigned char)ch, shell.c, reply);
    }
    usleep(frameTime);
    remote.frame(16);
    run(remote.up, remote.down, remote.ok, remote.back);
  }
}
