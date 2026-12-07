#!/usr/bin/env python3
"""Drive a telnet session by prompts, like chat(8): wait for each EXPECT
in what the far end prints, then send its SEND as a line.

    scripts/telnet-chat.py HOST PORT [EXPECT SEND]...

telnet's own output goes to stdout as it arrives, so a scenario's shell
directive shows the session as a person would see it. telnet reads a
pipe, not a terminal, so a password typed is not echoed. After the last
pair it waits for the far end to close. Exits 1 if a prompt does not
come within TIMEOUT seconds.
"""
import os
import select
import subprocess
import sys
import time

TIMEOUT = 120.0
SETTLE = 1.0   # a pause after each prompt, as a person would leave


def main():
    if len(sys.argv) < 3 or len(sys.argv) % 2 == 0:
        sys.exit(__doc__)
    host, port, chat = sys.argv[1], sys.argv[2], sys.argv[3:]
    telnet = subprocess.Popen(['telnet', host, port], stdin=subprocess.PIPE,
                              stdout=subprocess.PIPE)
    out = telnet.stdout.fileno()
    seen = b''

    def read(deadline):
        nonlocal seen
        ready, _, _ = select.select([out], [], [],
                                    max(0.0, deadline - time.monotonic()))
        if not ready:
            return False
        data = os.read(out, 4096)
        if not data:
            return False
        os.write(sys.stdout.fileno(), data)
        seen += data
        return True

    for expect, send in zip(chat[::2], chat[1::2]):
        deadline = time.monotonic() + TIMEOUT
        while expect.encode() not in seen:
            if not read(deadline):
                telnet.kill()
                sys.exit('telnet-chat: no %r' % expect)
        seen = seen[seen.index(expect.encode()) + len(expect):]
        deadline = time.monotonic() + SETTLE
        while read(deadline):
            pass
        telnet.stdin.write(send.encode() + b'\n')
        telnet.stdin.flush()
    deadline = time.monotonic() + TIMEOUT
    while read(deadline):
        pass
    telnet.stdin.close()
    try:
        telnet.wait(5)
    except subprocess.TimeoutExpired:
        telnet.kill()
        sys.exit('telnet-chat: %s:%s did not close' % (host, port))


if __name__ == '__main__':
    main()
