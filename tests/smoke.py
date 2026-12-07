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
import termios
import time

EXE = Path(__file__).resolve().parents[1] / "eye"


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


for termination in ("q", "signal"):
    master, slave = pty.openpty()
    saved = termios.tcgetattr(slave)
    fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", 40, 120, 0, 0))
    process = subprocess.Popen([str(EXE), "--fps", "240", "--stats"], stdin=slave, stdout=slave, stderr=slave)
    try:
        output = drain(master, .65)
        assert b"\x1b[?1049h" in output and b"\x1b[?2026h" in output
        assert b"\x1b[0;37;49m" in output  # Preserve the terminal's default background.
        assert b"\x1b[0;37;40m" not in output
        assert b"limit 240" in output
        assert b"\x00" not in output
        os.write(master, b" ")
        assert b"PAUSED" in drain(master, .12)
        os.write(master, b" +")
        assert b"limit 300" in drain(master, .12)
        fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", 25, 80, 0, 0))
        assert b"\x1b[25;1H" in drain(master, .12)
        if termination == "q":
            os.write(master, b"q")
        else:
            process.send_signal(signal.SIGINT)
        tail = drain(master, .15)
        assert process.wait(timeout=2) == 0
        assert b"\x1b[?25h" in tail and b"\x1b[?1049l" in tail
        assert termios.tcgetattr(slave) == saved
    finally:
        if process.poll() is None:
            process.kill()
            process.wait()
        os.close(master)
        os.close(slave)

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
print("PASS: gaze/blink frames; 240 FPS terminal loop; pause; FPS control; resize; Q and SIGINT exit; terminal restoration.")
