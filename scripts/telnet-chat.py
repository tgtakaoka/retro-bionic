#!/usr/bin/env python3
"""Drive a telnet session by prompts, like chat(8): wait for each EXPECT
on the last line the far end prints, then send its SEND as a line.

    scripts/telnet-chat.py [--tty] HOST PORT [EXPECT SEND]...

telnet's own output goes to stdout as it arrives, so a scenario's shell
directive shows the session as a person would see it. telnet reads a
pipe, not a terminal, so a password typed is not echoed. After the last
pair it waits for the far end to close. Exits 1 if a prompt does not
come within TIMEOUT seconds.

With --tty telnet has a terminal instead, a vt100 of 38400 baud, and shows
what is typed: some far ends, NetBSD's telnetd among them, hang up on the
speed 0 a pipe has.
"""
import os
import pty
import select
import subprocess
import sys
import termios
import time

TIMEOUT = 120.0
SETTLE = 1.0   # the silence that ends a prompt, as a person would leave


def terminal():
    """A terminal's two ends, ours and telnet's."""
    keys, line = pty.openpty()
    mode = termios.tcgetattr(line)
    mode[4] = mode[5] = termios.B38400
    termios.tcsetattr(line, termios.TCSANOW, mode)
    return keys, line


def main():
    argv = sys.argv[1:]
    tty = argv[:1] == ['--tty']
    argv = argv[tty:]
    if len(argv) < 2 or len(argv) % 2:
        sys.exit(__doc__)
    host, port, chat = argv[0], argv[1], argv[2:]
    if tty:
        keys, line = terminal()
        out = keys
        telnet = subprocess.Popen(['telnet', host, port], stdin=line,
                                  stdout=line,
                                  env=dict(os.environ, TERM='vt100'))
        os.close(line)
    else:
        telnet = subprocess.Popen(['telnet', host, port],
                                  stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE)
        keys = telnet.stdin.fileno()
        out = telnet.stdout.fileno()
    seen = b''

    def read(deadline):
        nonlocal seen
        ready, _, _ = select.select([out], [], [],
                                    max(0.0, deadline - time.monotonic()))
        if not ready:
            return False
        try:
            data = os.read(out, 4096)
        except OSError:     # a terminal nobody has open any more
            data = b''
        if not data:
            return False
        os.write(sys.stdout.fileno(), data)
        seen += data
        return True

    for expect, send in zip(chat[::2], chat[1::2]):
        deadline = time.monotonic() + TIMEOUT
        while True:
            while read(time.monotonic() + SETTLE):
                pass
            if expect.encode() in seen.rpartition(b'\n')[2]:
                break
            if time.monotonic() > deadline or not read(deadline):
                telnet.kill()
                sys.exit('telnet-chat: no %r' % expect)
        seen = b''
        os.write(keys, send.encode() + (b'\r' if tty else b'\n'))
    deadline = time.monotonic() + TIMEOUT
    while read(deadline):
        pass
    if tty:
        os.close(keys)
    else:
        telnet.stdin.close()
    try:
        telnet.wait(5)
    except subprocess.TimeoutExpired:
        telnet.kill()
        sys.exit('telnet-chat: %s:%s did not close' % (host, port))


if __name__ == '__main__':
    main()
