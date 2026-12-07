#!/usr/bin/env python3
"""Pins scripts/telnet-chat.py: each line goes only after its prompt,
however late the prompt comes.

    python3 -m unittest discover -s test/scripts
"""
import os
import shutil
import socket
import subprocess
import threading
import time
import unittest

PROJ = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
CHAT = os.path.join(PROJ, 'scripts', 'telnet-chat.py')


def slow_login(server, heard):
    """A far end whose login: comes late and which drops what was typed
    before it, as getty does."""
    conn, _ = server.accept()
    with conn:
        conn.sendall(b'\r\nbanner\r\n')
        time.sleep(1.5)
        conn.setblocking(False)
        try:
            conn.recv(4096)
        except BlockingIOError:
            pass
        conn.setblocking(True)
        f = conn.makefile('rb')
        for prompt in (b'login: ', b'Password:', b'# ', b'# '):
            conn.sendall(prompt)
            line = f.readline().strip()
            heard.append(line)
            if line == b'exit':
                return


@unittest.skipUnless(shutil.which('telnet'), 'no telnet')
class TelnetChatTest(unittest.TestCase):
    def test_waits_for_each_prompt(self):
        server = socket.create_server(('127.0.0.1', 0))
        heard = []
        t = threading.Thread(target=slow_login, args=(server, heard))
        t.start()
        run = subprocess.run(
            [CHAT, '127.0.0.1', str(server.getsockname()[1]),
             'login:', 'root', 'Password:', 'secret', '# ', 'who', '# ',
             'exit'], capture_output=True, timeout=60)
        t.join(5)
        server.close()
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assertEqual(heard, [b'root', b'secret', b'who', b'exit'])
        self.assertIn(b'banner', run.stdout)
        self.assertNotIn(b'secret', run.stdout)


if __name__ == '__main__':
    unittest.main()
