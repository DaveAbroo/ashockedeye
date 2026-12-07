#!/usr/bin/env python3
"""Exercise the real terminal loop, resize handling, controls and cleanup."""
from pathlib import Path
import fcntl
import os
import pty
import select
import signal
import struct
import subprocess
import sys
import termios
import time

EXE = Path(__file__).resolve().parents[1] / "eye"
TERM_ENV = {**os.environ, "TERM_PROGRAM": "", "COLORTERM": ""}


def drain(fd, seconds):
    result = bytearray()
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        ready, _, _ = select.select([fd], [], [], min(.03, max(0, deadline-time.monotonic())))
        if ready:
            try:
                result.extend(os.read(fd, 65536))
            except OSError:
                break
    return bytes(result)


def wait_for(fd, expected, timeout=2):
    output = bytearray()
    deadline = time.monotonic() + timeout
    while expected not in output and time.monotonic() < deadline:
        output.extend(drain(fd, .05))
    assert expected in output, (expected, len(output), bytes(output[-320:]))
    return output


for termination in ("q", "signal"):
    master, slave = pty.openpty()
    saved = termios.tcgetattr(slave)
    fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", 40, 120, 0, 0))
    process = subprocess.Popen([str(EXE), "--fps", "240", "--stats"], stdin=slave, stdout=slave, stderr=slave, env=TERM_ENV)
    try:
        output = wait_for(master, b"limit 240")
        assert b"\x1b[?1049h" in output and b"\x1b[?2026h" in output
        assert b"\x1b[0;37;49m" in output  # Preserve the terminal's default background.
        assert b"\x1b[0;37;40m" not in output
        assert b"\x00" not in output
        os.write(master, b" ")
        wait_for(master, b"PAUSED")
        os.write(master, b" +")
        wait_for(master, b"limit 300")
        fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", 25, 80, 0, 0))
        wait_for(master, b"\x1b[25;1H")
        if termination == "q":
            os.write(master, b"q")
        else:
            process.send_signal(signal.SIGINT)
        tail = drain(master, .15)
        assert process.wait(timeout=2) == 0
        assert b"\x1b[?25h" in tail and b"\x1b[?1049l" in tail
        restored = termios.tcgetattr(slave)
        if sys.platform == "darwin":
            # The kernel sets PENDIN when returning to canonical input mode.
            saved[3] &= ~termios.PENDIN
            restored[3] &= ~termios.PENDIN
        assert restored == saved, (termination, saved, restored)
    finally:
        if process.poll() is None:
            process.kill()
            process.wait()
        os.close(master)
        os.close(slave)

def capture_short_session(env, flags):
    master, slave = pty.openpty()
    try:
        fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", 25, 80, 0, 0))
        with subprocess.Popen([str(EXE), *flags, "--duration", ".1"],
                              stdin=slave, stdout=slave, stderr=slave, env=env) as process:
            output = wait_for(master, b"\x1b[?1049l")
            assert process.wait(timeout=2) == 0
            return output
    finally:
        os.close(master)
        os.close(slave)


def check_colors(env, colors):
    for flags, color in colors:
        output = capture_short_session(env, flags)
        assert b"\x1b[" + color + b"m" in output, flags
        assert b"FPS " not in output


rgb = [
    ([], b"0;37;49"),
    (["-b"], b"0;38;2;235;235;235;48;2;0;0;0"),
    (["-w"], b"0;38;2;0;0;0;48;2;255;255;255"),
    (["-g"], b"0;38;2;0;0;0;48;2;128;128;128"),
]
check_colors(TERM_ENV, rgb)
assert b"limit 240" in capture_short_session(TERM_ENV, ["--stats"])
if sys.platform == "darwin":
    apple_terminal = {**TERM_ENV, "TERM_PROGRAM": "Apple_Terminal"}
    assert b"limit 60" in capture_short_session(apple_terminal, ["--stats"])
    assert b"limit 240" in capture_short_session(apple_terminal, ["--stats", "--fps", "240"])
    check_colors(apple_terminal, [
        ([], b"0;39;49"),
        (["-b"], b"0;38;5;255;48;5;16"),
        (["-w"], b"0;38;5;16;48;5;231"),
        (["-g"], b"0;38;5;16;48;5;244"),
    ])
    check_colors({**apple_terminal, "COLORTERM": "truecolor"}, rgb[1:])

frames = []
for moment in (0, 2, 5, 3.245, 8.295, 24.1):
    frame = subprocess.check_output([str(EXE), "--snapshot", "--time", str(moment), "--width", "160", "--height", "50"])
    assert len(frame.splitlines()) == 50
    assert all(len(row) == 160 for row in frame.splitlines())
    assert frame.isascii()
    frames.append(frame)
assert len(set(frames[:4])) == 4
assert frames[3] == frames[4]  # Fully closed lids hide the pupil and gaze.
assert frames[5] != frames[0]
invalid = subprocess.run([str(EXE), "--fps", "-1"], capture_output=True)
assert invalid.returncode == 1
print("PASS: gaze/blink frames; background modes; pause; FPS control; resize; Q and SIGINT exit; terminal restoration.")
