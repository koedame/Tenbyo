#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Saves pictures of the screen of a running board and presses its buttons, over its serial port.

  pip install pyserial
  python3 extras/remote.py /dev/ttyUSB0 home.png down ok settings.png

The sketch needs TenbyoRemote.h (see examples/RemoteScreen). The steps are done from left to right:

  NAME.png          save the screen, in the same form as savePNG
  up down ok back   press a button. ok:700 holds it for 700 ms
  turn:1 turn:-2    turn the rotary encoder
  ok,ok             press close together. With one button, this is a double tap
  wait:2000         wait, in ms. Needed when the sketch stops for more than 10 s after a press

Opening the port restarts some boards, so give all the steps in one command.
PORT can also be a URL that pyserial understands, such as socket://192.168.1.5:23.
"""
import argparse, pathlib, re, struct, sys, time, zlib

WIDTH, HEIGHT = 128, 64
FRAME_BYTES = WIDTH * HEIGHT // 8
PRESS_MS = 100
SETTLE_S = 0.5      # time for transitions to finish before the next step
BOOT_S = 10         # a board that restarts when the port opens answers within this
BUSY_S = 10         # the longest a sketch may stop, for a Wi-Fi scan for example, before it answers


def png(frame, scale):
    """The bytes savePNG writes for a Canvas holding `frame`."""
    width, height = WIDTH * scale, HEIGHT * scale
    rows = []
    for y in range(height):
        row = bytearray(1 + width // 8)
        for x in range(width):
            if frame[x // scale + y // scale // 8 * WIDTH] >> (y // scale % 8) & 1:
                row[1 + x // 8] |= 0x80 >> x % 8
        rows.append(bytes(row))
    stored = b"".join(struct.pack("<BHH", y == height - 1, len(row), len(row) ^ 0xFFFF) + row for y, row in enumerate(rows))
    data = b"\x78\x01" + stored + struct.pack(">I", zlib.adler32(b"".join(rows)))
    chunk = lambda kind, body: struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 1, 0, 0, 0, 0))
            + chunk(b"IDAT", data) + chunk(b"IEND", b""))


class Failed(Exception):
    pass


class Board:
    def __init__(self, port, baud):
        self.port = port
        self.pending = b""
        self.patience = 1 + 10 * 2 * 2 * FRAME_BYTES / baud   # twice the time a screen takes on the wire

    def ask(self, request, wait=None):
        """Sends one request and returns the reply, or None when there is none."""
        self.port.reset_input_buffer()
        self.pending = b""
        self.port.write(f"\ntb {request}\n".encode())
        return self.reply(self.patience + BUSY_S if wait is None else wait)

    def reply(self, wait):
        """The next reply that arrives within `wait` seconds, or None. Other output of the sketch is skipped."""
        end = time.monotonic() + wait
        while True:
            *lines, rest = self.pending.split(b"\n", 1)
            self.pending = rest
            if lines:
                at = lines[0].find(b"tb:")
                if at >= 0:
                    return lines[0][at:].rstrip(b"\r").decode("ascii", "replace")
                continue
            if time.monotonic() >= end:
                return None
            self.pending += self.port.read(self.port.in_waiting or 1)

    def connect(self):
        end = time.monotonic() + BOOT_S
        while time.monotonic() < end:
            if (self.ask("shot", self.patience) or "").startswith("tb:shot "):
                while self.reply(self.patience):    # requests sent while the board started are answered in a row
                    pass
                return
        raise Failed("no answer. Does the sketch call remote.feed()? Is --baud the speed of its Serial.begin()?")

    def screen(self):
        for _ in range(3):                  # a line can be broken by other output of the sketch
            m = re.fullmatch(f"tb:shot ([0-9a-f]{{{2 * FRAME_BYTES}}})", self.ask("shot") or "")
            if m:
                return bytes.fromhex(m[1])
        raise Failed("the screen did not arrive whole")

    def until_ok(self, request):
        """Sends a press, a turn or "idle" again while the board is busy with the one before."""
        for _ in range(int(BOOT_S / 0.02)):
            reply = self.ask(request)
            if reply == "tb:ok":            # never repeated after a lost reply: that could press twice
                return
            if reply != "tb:busy":
                # repr: the line comes from the board, and control characters must not reach the terminal
                raise Failed(f"'{request}' was answered with {'nothing' if reply is None else repr(reply)}")
            time.sleep(0.02)
        raise Failed("the board stays busy. Does the sketch call remote.frame() in every frame?")


def step(word):
    """("save", path), ("wait", seconds) or ("press", [(request, seconds it lasts)])."""
    if word.lower().endswith(".png"):
        return "save", pathlib.Path(word)
    m = re.fullmatch(r"wait:(\d+)", word)
    if m:
        return "wait", int(m[1]) / 1000
    presses = []
    for part in word.split(","):
        key = re.fullmatch(r"(up|down|ok|back)(?::(\d+))?", part)
        turn = re.fullmatch(r"turn:(-?\d+)", part)
        ms = int(key[2] or PRESS_MS) if key else 0
        if key and 1 <= ms <= 10000:
            presses.append((f"key {key[1]} {ms}", ms / 1000))
        elif turn and 1 <= abs(int(turn[1])) <= 100:
            presses.append((f"turn {int(turn[1])}", 0))
        else:
            raise argparse.ArgumentTypeError(f"not a step: {word!r} (see --help)")
    return "press", presses


def run(board, steps, scale):
    board.connect()
    for kind, value in steps:
        if kind == "save":
            value.write_bytes(png(board.screen(), scale))
            print(f"saved {value}")
        elif kind == "wait":
            time.sleep(value)
        else:
            for request, seconds in value:
                board.until_ok(request)
                time.sleep(seconds)
            board.until_ok("idle")          # the board's clock decides when the button is released
            time.sleep(SETTLE_S)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("port")
    a.add_argument("steps", nargs="+", type=step, metavar="step")
    a.add_argument("--baud", type=int, default=115200)
    a.add_argument("--scale", type=int, default=4, choices=range(1, 17), metavar="1..16")
    args = a.parse_intermixed_args()
    try:
        import serial
    except ImportError:
        raise SystemExit("remote.py needs pyserial: pip install pyserial")
    try:
        with serial.serial_for_url(args.port, baudrate=args.baud, timeout=0.05) as port:
            run(Board(port, args.baud), args.steps, args.scale)
    except (Failed, OSError, ValueError) as e:      # pyserial's errors are OSError
        raise SystemExit(f"{args.port}: {e}")


if __name__ == "__main__":
    main()
