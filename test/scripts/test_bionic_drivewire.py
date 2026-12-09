#!/usr/bin/env python3
"""Pins scripts/bionic_drivewire.py, NitrOS-9's DriveWire channels over
the IP host: a board's operations in, against a second host.

    python3 -m unittest discover -s test/scripts
"""
import os
import socket
import struct
import sys
import threading
import time
import unittest

PROJ = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
sys.path.insert(0, os.path.join(PROJ, 'scripts'))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bionic_drivewire as dw  # noqa: E402
import bionic_ip as ip  # noqa: E402
from script_loader import load_script  # noqa: E402
from test_bionic_ip import A, B, Wire  # noqa: E402

bs = load_script('bs', os.path.join(PROJ, 'scripts', 'bionic-net.py'))


class Board:
    """NitrOS-9's side of the operations: dwio, scdwv and the
    programs on its channels."""
    def __init__(self, feed):
        self.feed = feed  # (bytes) -> the server's answer

    def open(self, port):
        self.feed(bytes([dw.OP_SERINIT, port, dw.OP_SERSETSTAT, port,
                         dw.SS_OPEN]))

    def close(self, port):
        self.feed(bytes([dw.OP_SERSETSTAT, port, dw.SS_CLOSE]))

    def write(self, port, data):
        if isinstance(data, str):
            data = data.encode()
        self.feed(b''.join(bytes([dw.OP_FASTWRITE + port, c]) for c in data))

    def read(self):
        """({port: bytes}, [hung-up port]) the polls bring."""
        data, hangups = {}, []
        while True:
            a, b = self.feed(bytes([dw.OP_SERREAD]))
            if a == 0:
                return data, hangups
            if a == 0x10:
                hangups.append(b)
            elif a & 0x10:
                port = (a & 15) - 1
                got = self.feed(bytes([dw.OP_SERREADM, port, b]))
                self.assert_size(got, b)
                data[port] = data.get(port, b'') + got
            else:
                data[a - 1] = data.get(a - 1, b'') + bytes([b])

    @staticmethod
    def assert_size(got, size):
        assert len(got) == size, (len(got), size)


class Channels(unittest.TestCase):
    def setUp(self):
        self.wire = Wire()
        self.server = dw.Server(self.wire.a, 'nitros9.home.arpa')
        self.board = Board(self.server.feed)
        self.assertEqual(self.server.feed(bytes([dw.OP_DWINIT, 1])), b'\x04')
        self.calls = []

    def listen(self, port=23):
        self.wire.b.tcp_listen(port, self.calls.append)

    def read(self, seconds=0.0):
        self.wire.run(seconds)
        return self.board.read()

    def test_quiet_until_dwinit(self):
        server = dw.Server(self.wire.a)
        # Polls and a time request left from before, then the boot.
        self.assertEqual(server.feed(bytes([dw.OP_SERREAD, dw.OP_TIME,
                                            dw.OP_SERINIT, 1])), b'\0\0')
        self.assertEqual(server.feed(bytes([dw.OP_DWINIT, 1,
                                            dw.OP_SERREAD])), b'\x04\0\0')

    def test_init_and_time(self):
        self.server.clock = lambda: time.struct_time(
            (2026, 12, 9, 12, 34, 56, 2, 343, 0))
        self.assertEqual(self.server.feed(bytes([dw.OP_TIME])),
                         bytes([126, 12, 9, 12, 34, 56]))

    def test_ops_split_and_skipped(self):
        self.board.open(1)
        # SS.ComSt brings the path options, which must not be taken as
        # operations; an operation may come in pieces.
        self.server.feed(bytes([dw.OP_SERSETSTAT, 1, dw.SS_COMST]) +
                         bytes([dw.OP_SERREAD] * dw.OPTCNT))
        self.assertEqual(self.server.feed(bytes([dw.OP_SETTIME, 126, 12])),
                         b'')
        self.assertEqual(self.server.feed(bytes([9, 12, 0, 0])), b'')
        self.assertEqual(self.server.feed(bytes([dw.OP_SERREAD])), b'\0\0')

    def test_connect(self):
        self.listen()
        self.board.open(1)
        self.board.write(1, 'tcp connect 10.211.0.7 23\r')
        data, _ = self.read()
        self.assertEqual(data, {1: b'OK connected to 10.211.0.7:23\r'})
        [peer] = self.calls
        self.board.write(1, 'hello')
        self.wire.run()
        self.assertEqual(peer.read(), b'hello')
        text = bytes(range(32, 127)) * 8
        peer.send(text)
        got = b''
        for _ in range(20):
            data, hangups = self.read()
            got += data.get(1, b'')
        self.assertEqual(got, text)
        peer.close()
        data, hangups = self.read()
        self.assertEqual((data, hangups), ({}, []))  # what it holds first
        data, hangups = self.read(1.0)
        self.assertEqual((data, hangups), ({}, [1]))
        self.board.close(1)
        self.wire.run(5)
        self.assertEqual(self.wire.a.conns, {})

    def test_refused_and_unknown(self):
        self.board.open(1)
        self.board.write(1, 'tcp connect 10.211.0.7 23\r')
        self.assertEqual(self.read()[0], {1: b'FAIL 220 refused\r'})
        self.board.write(1, 'tcp connect nowhere 23\r')
        self.assertEqual(self.read(10)[0],
                         {1: b'FAIL 216 unknown host nowhere\r'})
        self.board.write(1, 'tcp frobnicate\r')
        self.assertEqual(self.read()[0], {1: b'FAIL 208 unknown command\r'})

    def test_inetd(self):
        # inetd listens, a caller comes, and login joins it on another
        # channel.
        self.board.open(1)
        self.board.write(1, 'tcp listen 23 telnet protect banner\r')
        self.assertEqual(self.read()[0], {1: b'OK listening on 23\r'})
        events = []
        caller = self.wire.b.tcp_connect(A, 23, events.append)
        self.wire.run()
        self.assertEqual(caller.read(), dw.Telnet.START +
                         b'nitros9.home.arpa\r\n')
        data, _ = self.board.read()
        self.assertEqual(data, {1: b'1 23 10.211.0.7\r'})
        self.board.open(2)
        self.board.write(2, 'tcp join 1\r')
        caller.send(b'root\r\n' + bytes([dw.IAC, dw.DO, 24]) +
                    b'x\r\0y' + bytes([dw.IAC, dw.IAC]) + b'z\n')
        data, _ = self.read()
        self.assertEqual(data, {2: b'OK joined 1\rroot\rx\ry\xffz\r'})
        self.wire.run()
        self.assertEqual(caller.read(), bytes([dw.IAC, dw.WONT, 24]))
        self.board.write(2, b'\xff\r\n')
        self.wire.run()
        self.assertEqual(caller.read(), b'\xff\xff\r\n')
        self.board.close(2)  # logout
        self.wire.run()
        self.assertTrue(caller.eof)
        self.assertEqual(self.board.read(), ({}, []))
        # A second caller is sent away.
        caller = self.wire.b.tcp_connect(A, 23, None)
        data, _ = self.read()
        self.assertEqual(data, {1: b'2 23 10.211.0.7\r'})
        self.board.write(1, 'tcp kill 2\r')
        data, _ = self.read()
        self.assertEqual(data, {1: b'OK killed 2\r'})
        self.assertTrue(caller.eof)
        self.board.open(3)
        self.board.write(3, 'tcp join 2\r')
        self.assertEqual(self.read()[0], {3: b'FAIL 216 no such caller\r'})

    def test_port_in_use(self):
        self.board.open(1)
        self.board.write(1, 'tcp listen 23\r')
        self.board.open(2)
        self.board.write(2, 'tcp listen 23\r')
        self.assertEqual(self.read()[0][2][:9], b'FAIL 218 ')

    def test_reset_drops_all(self):
        self.listen()
        self.board.open(1)
        self.board.write(1, 'tcp connect 10.211.0.7 23\r')
        self.read()
        [peer] = self.calls
        self.server.feed(bytes([dw.OP_DWINIT, 1]))  # the board rebooted
        self.wire.run()
        self.assertEqual((peer.state, peer.error), ('CLOSED', 'reset'))

    def test_udp(self):
        got = []
        sock = self.wire.b.udp_bind(9, lambda *a: got.append(a))
        self.board.open(1)
        self.board.write(1, 'udp bind 0\r')
        data, _ = self.read()
        port = int(data[1].split()[2])
        self.board.write(1, socket.inet_aton(B) + struct.pack('!HH', 9, 5) +
                         b'hello')
        self.wire.run()
        self.assertEqual(got, [(A, port, b'hello')])
        sock.sendto(A, port, b'\r\0back')
        data, _ = self.read()
        self.assertEqual(data, {1: socket.inet_aton(B) +
                                struct.pack('!HH', 9, 6) + b'\r\0back'})

    def test_udp_connect(self):
        got = []
        self.wire.b.udp_bind(53, lambda *a: got.append(a))
        self.board.open(1)
        self.board.write(1, 'udp connect 10.211.0.7 53\r')
        data, _ = self.read()
        self.assertEqual(data[1][:9], b'OK bound ')
        self.board.write(1, bytes(4) + struct.pack('!HH', 0, 3) + b'abc')
        self.wire.run()
        self.assertEqual([g[2] for g in got], [b'abc'])


class DriveWireClient:
    """A board on a simulator's line, as the bridge connects to it."""
    def __init__(self):
        self.server = socket.create_server(('127.0.0.1', 0))
        self.port = '127.0.0.1:%d' % self.server.getsockname()[1]
        self.conn = None

    def connect(self):
        self.server.settimeout(5)
        self.conn, _ = self.server.accept()
        self.conn.settimeout(5)

    def feed(self, data):
        """Sends |data|, and reads the answer its operations want."""
        self.conn.sendall(data)
        want = 0
        i = 0
        while i < len(data):
            op = data[i]
            size = dw.Server.size(op, data[i:])
            want += {dw.OP_DWINIT: 1, dw.OP_TIME: 6, dw.OP_SERREAD: 2}.get(
                op, data[i + 2] if op == dw.OP_SERREADM else 0)
            i += size
        got = b''
        while len(got) < want:
            chunk = self.conn.recv(want - len(got))
            if not chunk:
                break
            got += chunk
        return got

    def close(self):
        if self.conn:
            self.conn.close()
        self.server.close()


def libslirp():
    try:
        return bs.load_libslirp()
    except SystemExit:
        return None


NITROS9 = '10.211.0.6'


@unittest.skipIf(libslirp() is None, 'libslirp not installed')
class LiveDriveWire(unittest.TestCase):
    """A board on a DriveWire line, through the bridge to the host."""
    def setUp(self):
        self.bridge = bs.Bridge(libslirp(), control=('127.0.0.1', 0))
        self.control = self.bridge.control.getsockname()
        self.thread = threading.Thread(target=self.bridge.run, daemon=True)
        self.thread.start()
        self.client = DriveWireClient()
        self.assertIn('attached', self.ask(
            'attach bench1 %s address=%s names=nitros9.home.arpa,nitros9 '
            'kind=drivewire' % (self.client.port, NITROS9)))
        self.client.connect()
        self.board = Board(self.client.feed)
        self.assertEqual(self.client.feed(bytes([dw.OP_DWINIT, 1])),
                         b'\x04')

    def tearDown(self):
        self.ask('stop')
        self.thread.join(5)
        self.client.close()

    def ask(self, text):
        with bs.request(text, control=self.control) as s:
            return s.makefile().read()

    def read(self, port, want, timeout=5):
        """What channel |port| brings until |want|(it) holds."""
        got = b''
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            data, hangups = self.board.read()
            got += data.get(port, b'')
            if want(got) or port in hangups:
                break
            time.sleep(0.02)
        return got

    def test_needs_an_address(self):
        self.assertIn('error', self.ask('attach bench2 127.0.0.1:1 '
                                        'kind=drivewire'))

    def test_ping_and_traceroute(self):
        self.assertIn('2 packets received', self.ask('ping nitros9 2'))
        self.assertIn(' 1  %s' % NITROS9, self.ask('trace nitros9 3'))

    def test_connect_to_the_host(self):
        with socket.create_server(('127.0.0.1', 0)) as server:
            port = server.getsockname()[1]
            server.settimeout(5)
            self.board.open(1)
            self.board.write(1, 'tcp connect host %d\r' % port)
            peer, _ = server.accept()
            with peer:
                self.assertEqual(self.read(1, lambda g: g.endswith(b'\r')),
                                 b'OK connected to 10.211.0.1:%d\r' % port)
                peer.sendall(b'Welcome to FICS\r\nlogin: ')
                self.assertEqual(self.read(1, lambda g: g.endswith(b': ')),
                                 b'Welcome to FICS\r\nlogin: ')
                self.board.write(1, 'guest\r\n')
                peer.settimeout(5)
                self.assertEqual(peer.recv(100), b'guest\r\n')
            hangups = []
            end = time.monotonic() + 5
            while not hangups and time.monotonic() < end:
                hangups = self.board.read()[1]
            self.assertEqual(hangups, [1])

    def test_telnet_in(self):
        self.board.open(1)
        self.board.write(1, 'tcp listen 23 telnet protect banner\r')
        self.assertEqual(self.read(1, lambda g: g.endswith(b'\r')),
                         b'OK listening on 23\r')
        with socket.socket() as s:
            s.bind(('127.0.0.1', 0))
            port = s.getsockname()[1]
        self.assertIn('->', self.ask('forward %d nitros9 23' % port))
        with socket.create_connection(('127.0.0.1', port), timeout=5) as c:
            line = self.read(1, lambda g: g.endswith(b'\r'))
            self.assertRegex(line, rb'^1 23 10\.211\.0\.\d+\r$')
            self.board.open(2)
            self.board.write(2, 'tcp join 1\r')
            self.assertEqual(self.read(2, lambda g: g.endswith(b'\r')),
                             b'OK joined 1\r')
            want = dw.Telnet.START + b'nitros9.home.arpa\r\n'
            got = b''
            while len(got) < len(want):
                got += c.recv(100)
            self.assertEqual(got, want)
            self.board.write(2, 'login: ')
            self.assertEqual(c.recv(100), b'login: ')
            c.sendall(b'root\r\n')
            self.assertEqual(self.read(2, lambda g: g.endswith(b'\r')),
                             b'root\r')
            self.board.close(2)
            self.assertEqual(c.recv(100), b'')

    def test_name_over_udp(self):
        self.board.open(1)
        self.board.write(1, 'udp connect ns 53\r')
        self.assertEqual(self.read(1, lambda g: g.endswith(b'\r'))[:9],
                         b'OK bound ')
        query = ip.dns_query(0x1234, 'nitros9')
        self.board.write(1, bytes(4) + struct.pack('!HH', 0, len(query)) +
                         query)
        reply = self.read(1, lambda g: len(g) >= 8 and
                          len(g) >= 8 + struct.unpack('!H', g[6:8])[0])
        self.assertEqual(reply[:6], socket.inet_aton(bs.NAMESERVER) +
                         struct.pack('!H', 53))
        self.assertEqual(ip.dns_addresses(reply[8:]), (0x1234, [NITROS9]))


if __name__ == '__main__':
    unittest.main()
