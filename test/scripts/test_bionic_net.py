#!/usr/bin/env python3
"""Pins scripts/bionic-net.py's routing between guests, its name
answers, and lines attaching and detaching on a running bridge.

    python3 -m unittest discover -s test/scripts
"""
import os
import queue
import socket
import struct
import sys
import tempfile
import threading
import time
import unittest

PROJ = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
sys.path.insert(0, os.path.join(PROJ, 'scripts'))
from script_loader import load_script  # noqa: E402
import bionic_ip as ip  # noqa: E402

bs = load_script('bs', os.path.join(PROJ, 'scripts', 'bionic-net.py'))

BSD, MINIX = '10.211.0.2', '10.211.0.4'
BSD_NAMES = ('live-free-or-die.unix', 'pdp11')
MINIX_NAMES = ('linux-is-obsolete.by.minix', 'minix')
GUESTS = dict(bs.NAMES, **{BSD: BSD_NAMES, MINIX: MINIX_NAMES})


def echo(src, dst, seq=1, ttl=64):
    icmp = struct.pack('!BBHHH', 8, 0, 0, 0x1234, seq) + b'hello'
    icmp = icmp[:2] + struct.pack('!H', bs.checksum(icmp)) + icmp[4:]
    return bs.ip_packet(src, dst, 1, icmp, ttl=ttl)


def query(name, qtype=1, ident=0x4242):
    return struct.pack('!HHHHHH', ident, 0x0100, 1, 0, 0, 0) + \
        bs.encode_name(name) + struct.pack('!HH', qtype, 1)


def answers(reply):
    """(rcode, [rdata]) of a DNS |reply| to one question."""
    rcode = struct.unpack('!H', reply[2:4])[0] & 15
    count = struct.unpack('!H', reply[6:8])[0]
    i = 12
    while reply[i]:
        i += 1 + reply[i]
    i += 5
    found = []
    for _ in range(count):
        size = struct.unpack('!H', reply[i + 10:i + 12])[0]
        found.append(reply[i + 12:i + 12 + size])
        i += 12 + size
    return rcode, found


def dns_packet(src, name, qtype=1):
    return bs.udp_packet(src, 1053, bs.NAMESERVER, 53, query(name, qtype))


class Names(unittest.TestCase):
    def test_lookup(self):
        for name in ('pdp11', 'live-free-or-die.unix', 'pdp11.unix',
                     'PDP11.by.minix.', 'pdp11.home.arpa'):
            self.assertEqual(bs.lookup(name, GUESTS), BSD, name)
        for name in ('minix', 'minix.unix', 'linux-is-obsolete.by.minix'):
            self.assertEqual(bs.lookup(name, GUESTS), MINIX, name)
        self.assertEqual(bs.lookup('host.unix', GUESTS), bs.GATEWAY)
        self.assertIsNone(bs.lookup('freechess.org', GUESTS))
        self.assertIsNone(bs.lookup('pdp11.example.com', GUESTS))
        self.assertIsNone(bs.lookup('live-free-or-die.by.minix', GUESTS))

    def test_only_the_guests_given(self):
        self.assertIsNone(bs.lookup('pdp11'))
        self.assertIsNone(bs.lookup('host.unix'))
        self.assertEqual(bs.lookup('host'), bs.GATEWAY)

    def test_a(self):
        rcode, found = answers(bs.dns_answer(query('minix.unix'), GUESTS))
        self.assertEqual((rcode, found), (0, [socket.inet_aton(MINIX)]))

    def test_ptr(self):
        rcode, found = answers(bs.dns_answer(
            query('2.0.211.10.in-addr.arpa', 12), GUESTS))
        self.assertEqual((rcode, found),
                         (0, [bs.encode_name('live-free-or-die.unix')]))
        rcode, found = answers(bs.dns_answer(
            query('4.0.211.10.in-addr.arpa', 12), GUESTS))
        self.assertEqual((rcode, found),
                         (0, [bs.encode_name('linux-is-obsolete.by.minix')]))

    def test_unknown_guest_address(self):
        rcode, found = answers(bs.dns_answer(
            query('9.0.211.10.in-addr.arpa', 12), GUESTS))
        self.assertEqual((rcode, found), (3, []))

    def test_other_type_of_a_guest(self):
        self.assertEqual(answers(bs.dns_answer(query('pdp11', 28), GUESTS)),
                         (0, []))

    def test_others_go_to_the_host(self):
        self.assertIsNone(bs.dns_answer(query('freechess.org'), GUESTS))
        self.assertIsNone(bs.dns_answer(query('8.8.8.8.in-addr.arpa', 12),
                                        GUESTS))


class Routing(unittest.TestCase):
    def setUp(self):
        self.router = bs.Router()
        self.bsd = self.router.attach('bench2', '127.0.0.1:1',
                                      names=BSD_NAMES)
        self.minix = self.router.attach('bench1', '127.0.0.1:2',
                                        names=MINIX_NAMES)
        for line in (self.bsd, self.minix):  # open, as far as routing goes
            line.fd = os.open(os.devnull, os.O_RDWR)

    def tearDown(self):
        for line in self.router.lines.values():
            line.close('done')

    def test_learns_addresses(self):
        self.router.from_line(self.bsd, echo(BSD, '8.8.8.8'))
        self.assertEqual(self.bsd.address, BSD)
        self.assertIsNone(self.minix.address)

    def test_guest_to_guest(self):
        self.router.from_line(self.minix, echo(MINIX, '8.8.8.8'))
        [(peer, packet)] = self.router.from_line(self.bsd, echo(BSD, MINIX))
        self.assertIs(peer, self.minix)
        self.assertEqual(packet[8], 63)
        self.assertEqual(bs.checksum(packet[:20]), 0)
        self.assertEqual(packet[20:], echo(BSD, MINIX)[20:])

    def test_ttl_runs_out(self):
        self.router.from_line(self.minix, echo(MINIX, '8.8.8.8'))
        [(peer, packet)] = self.router.from_line(self.bsd,
                                                 echo(BSD, MINIX, ttl=1))
        self.assertIs(peer, self.bsd)
        self.assertEqual(packet[20], 11)

    def test_internet_and_gateway_go_to_libslirp(self):
        for dest in ('8.8.8.8', bs.GATEWAY):
            self.assertEqual(self.router.from_line(self.bsd,
                                                   echo(BSD, dest)),
                             [(None, echo(BSD, dest))])

    def test_guest_not_on_a_line(self):
        [(peer, packet)] = self.router.from_line(self.bsd, echo(BSD, MINIX))
        self.assertIs(peer, self.bsd)
        self.assertEqual((packet[20], packet[21]), (3, 1))
        self.assertEqual(packet[16:20], socket.inet_aton(BSD))

    def test_guest_line_down(self):
        self.router.from_line(self.minix, echo(MINIX, '8.8.8.8'))
        self.minix.fd = None
        [(peer, packet)] = self.router.from_line(self.bsd, echo(BSD, MINIX))
        self.assertEqual((peer, packet[20]), (self.bsd, 3))

    def test_names_answered_on_the_line(self):
        self.router.from_line(self.minix, echo(MINIX, '8.8.8.8'))
        [(peer, packet)] = self.router.from_line(self.bsd,
                                                 dns_packet(BSD, 'minix'))
        self.assertIs(peer, self.bsd)
        self.assertEqual(packet[12:16], socket.inet_aton(bs.NAMESERVER))
        self.assertEqual(struct.unpack('!HH', packet[20:24]), (53, 1053))
        pseudo = packet[12:20] + struct.pack('!BBH', 0, 17, len(packet) - 20)
        self.assertEqual(bs.checksum(pseudo + packet[20:]), 0)
        self.assertEqual(answers(packet[28:]),
                         (0, [socket.inet_aton(MINIX)]))

    def test_a_name_waits_for_its_address(self):
        packet = dns_packet(BSD, 'minix')
        self.assertEqual(self.router.from_line(self.bsd, packet),
                         [(None, packet)])

    def test_a_detached_guest_has_no_name(self):
        self.router.from_line(self.minix, echo(MINIX, '8.8.8.8'))
        self.router.detach('bench1')
        self.assertIsNone(bs.lookup('minix', self.router.names()))

    def test_attach_gives_the_address(self):
        line = self.router.attach('bench3', '127.0.0.1:3', MINIX,
                                  MINIX_NAMES)
        self.assertIs(self.router.by_address(MINIX), line)
        self.assertEqual(bs.lookup('minix', self.router.names()), MINIX)
        self.router.from_line(line, echo('10.211.0.5', '8.8.8.8'))
        self.assertEqual(bs.lookup('minix', self.router.names()),
                         '10.211.0.5')

    def test_other_names_go_to_libslirp(self):
        packet = dns_packet(BSD, 'freechess.org')
        self.assertEqual(self.router.from_line(self.bsd, packet),
                         [(None, packet)])

    def test_reattach_keeps_the_address(self):
        self.router.from_line(self.bsd, echo(BSD, '8.8.8.8'))
        self.router.detach('bench2')
        self.assertIsNone(self.router.by_address(BSD))
        line = self.router.attach('bench2', '127.0.0.1:1')
        self.assertEqual(line.address, BSD)
        self.assertIs(self.router.by_address(BSD), line)

    def test_a_new_bridge_keeps_the_address(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, 'guests.json')
            router = bs.Router(path)
            line = router.attach('bench2', '127.0.0.1:1')
            router.from_line(line, echo(BSD, '8.8.8.8'))
            line.close('test')
            line = bs.Router(path).attach('bench2', '127.0.0.1:1')
            self.assertEqual(line.address, BSD)

    def test_detach_leaves_the_other(self):
        self.router.from_line(self.minix, echo(MINIX, '8.8.8.8'))
        self.router.detach('bench2')
        self.assertIs(self.router.by_address(MINIX), self.minix)
        self.assertIsNotNone(self.minix.fd)

    def test_guest_moves_bench(self):
        self.router.from_line(self.bsd, echo(BSD, '8.8.8.8'))
        self.router.from_line(self.minix, echo(BSD, '8.8.8.8'))
        self.assertIsNone(self.bsd.address)
        self.assertIs(self.router.by_address(BSD), self.minix)

    def test_attach_by_port_replaces(self):
        line = self.router.attach('other', '127.0.0.1:1')
        self.assertEqual(sorted(self.router.lines), ['bench1', 'other'])
        self.assertIs(self.router.find('127.0.0.1:1'), line)


def frame(packet):
    body = packet.replace(bytes([bs.ESC]), bytes([bs.ESC, bs.ESC_ESC]))
    body = body.replace(bytes([bs.END]), bytes([bs.ESC, bs.ESC_END]))
    return bytes([bs.END]) + body + bytes([bs.END])


class FakeGuest:
    """A simulator's line: the bridge connects to it."""
    def __init__(self):
        self.server = socket.create_server(('127.0.0.1', 0))
        self.port = '127.0.0.1:%d' % self.server.getsockname()[1]
        self.line = bs.SlipLine('fake', self.port)
        self.conn = None

    def connect(self):
        self.server.settimeout(5)
        self.conn, _ = self.server.accept()
        self.conn.settimeout(5)

    def send(self, packet):
        self.conn.sendall(frame(packet))

    def receive(self, want, timeout=5):
        """The first packet |want| takes."""
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            self.conn.settimeout(max(0.01, end - time.monotonic()))
            try:
                data = self.conn.recv(4096)
            except socket.timeout:
                break
            if not data:
                break
            for packet in self.line.receive(data):
                if want(packet):
                    return packet
        return None

    def close(self):
        if self.conn:
            self.conn.close()
        self.server.close()


def libslirp():
    try:
        return bs.load_libslirp()
    except SystemExit:
        return None


@unittest.skipIf(libslirp() is None, 'libslirp not installed')
class LiveBridge(unittest.TestCase):
    def setUp(self):
        self.bridge = bs.Bridge(libslirp(), control=('127.0.0.1', 0))
        self.control = self.bridge.control.getsockname()
        self.thread = threading.Thread(target=self.bridge.run, daemon=True)
        self.thread.start()
        self.guests = []

    def tearDown(self):
        self.ask('stop')
        self.thread.join(5)
        for guest in self.guests:
            guest.close()

    def ask(self, text):
        with bs.request(text, control=self.control) as s:
            return s.makefile().read()

    def attach(self, name, options=''):
        guest = FakeGuest()
        self.guests.append(guest)
        self.assertIn('attached', self.ask('attach %s %s %s' % (
            name, guest.port, options)))
        guest.connect()
        return guest

    def test_two_guests(self):
        bsd = self.attach('bench2', 'address=%s names=%s' % (
            BSD, ','.join(BSD_NAMES)))
        minix = self.attach('bench1', 'names=' + ','.join(MINIX_NAMES))
        # Minix asks a name, which the bridge answers and learns its
        # address by.
        minix.send(dns_packet(MINIX, 'pdp11'))
        reply = minix.receive(lambda p: p[9] == 17)
        self.assertEqual(answers(reply[28:]), (0, [socket.inet_aton(BSD)]))
        # 2.11BSD pings Minix through the bridge.
        bsd.send(echo(BSD, MINIX, seq=7))
        got = minix.receive(lambda p: p[9] == 1)
        self.assertEqual(got[12:20], socket.inet_aton(BSD) +
                         socket.inet_aton(MINIX))
        self.assertIn('guest 10.211.0.4 (minix)', self.ask('status'))
        # 2.11BSD's line leaves; Minix hears the host unreachable.
        self.assertIn('detached', self.ask('detach bench2'))
        minix.send(echo(MINIX, BSD))
        got = minix.receive(lambda p: p[9] == 1)
        self.assertEqual((got[20], got[21]), (3, 1))
        # It comes back at its old address, before 2.11BSD has spoken.
        bsd2 = FakeGuest()
        self.guests.append(bsd2)
        self.ask('attach bench2 %s names=pdp11' % bsd2.port)
        bsd2.connect()
        minix.send(echo(MINIX, BSD, seq=9))
        got = bsd2.receive(lambda p: p[9] == 1)
        self.assertEqual(struct.unpack('!H', got[26:28])[0], 9)

    def test_line_that_goes_away_comes_back(self):
        guest = self.attach('bench1')
        guest.conn.close()  # a reflash
        guest.connect()
        guest.send(dns_packet(MINIX, 'minix'))
        self.assertIsNotNone(guest.receive(lambda p: p[9] == 17))

    def test_ping_from_the_host(self):
        guest = self.attach('bench1', 'names=minix')
        guest.send(dns_packet(MINIX, 'pdp11'))
        guest.receive(lambda p: p[9] == 17)
        s = bs.request('ping minix 1', control=self.control)
        request = guest.receive(lambda p: p[9] == 1)
        self.assertEqual(request[20], 8)
        icmp = b'\0' + request[21:22] + b'\0\0' + request[24:]
        icmp = icmp[:2] + struct.pack('!H', bs.checksum(icmp)) + icmp[4:]
        guest.send(bs.ip_packet(MINIX, bs.GATEWAY, 1, icmp))
        with s:
            text = s.makefile().read()
        self.assertIn('1 packets received', text)

    def test_ping_without_the_guest(self):
        self.assertIn('error', self.ask('ping pdp11 1'))

    def test_bad_attach(self):
        self.assertIn('error', self.ask('attach bench1 127.0.0.1:1 '
                                        'address=10.211.0.1'))
        self.assertIn('error', self.ask('attach bench1 127.0.0.1:1 x=y'))
        self.assertIn('error', self.ask('attach bench1 127.0.0.1:1 '
                                        'kind=ppp'))

    def test_forward_by_name(self):
        self.attach('bench2', 'address=%s names=pdp11' % BSD)
        with socket.socket() as s:
            s.bind(('127.0.0.1', 0))
            port = s.getsockname()[1]
        want = '127.0.0.1:%d -> %s:23' % (port, BSD)
        self.assertEqual(self.ask('forward %d pdp11 23' % port).strip(), want)
        # Again on the next attach, and elsewhere after that.
        self.assertEqual(self.ask('forward %d pdp11 23' % port).strip(), want)
        self.assertEqual(self.ask('forward %d %s 21' % (port, MINIX)).strip(),
                         '127.0.0.1:%d -> %s:21' % (port, MINIX))
        self.assertIn('error', self.ask('forward %d minix 23' % port))


class HostLine(bs.Line):
    """A line whose guest is an IP host in the bridge, as a DriveWire
    line's is; |calls| run in the bridge's thread."""
    kind = 'host'

    def __init__(self, name, port, address=None, names=()):
        super().__init__(name, port, address, names)
        self.host = ip.Host(NITROS9, bs.NAMESERVER)
        self.calls = queue.Queue()

    def open(self):
        self.peer, line = socket.socketpair()
        self.fd = line.detach()

    def send(self, packet):
        self.host.input(packet)

    def receive(self, data):
        return []

    def tick(self):
        while not self.calls.empty():
            self.calls.get()()
        return self.host.take()

    def deadline(self):
        return 0 if not self.calls.empty() else self.host.deadline()


NITROS9 = '10.211.0.6'


@unittest.skipIf(libslirp() is None, 'libslirp not installed')
class LiveHost(unittest.TestCase):
    """The host in the bridge, as the network sees it."""
    def setUp(self):
        bs.LINES['host'] = HostLine
        self.bridge = bs.Bridge(libslirp(), control=('127.0.0.1', 0))
        self.control = self.bridge.control.getsockname()
        self.thread = threading.Thread(target=self.bridge.run, daemon=True)
        self.thread.start()
        self.assertIn('attached', self.ask(
            'attach bench1 host:1 address=%s names=nitros9 kind=host' %
            NITROS9))
        self.line = self.bridge.router.lines['bench1']

    def tearDown(self):
        self.ask('stop')
        self.thread.join(5)
        del bs.LINES['host']

    def ask(self, text):
        with bs.request(text, control=self.control) as s:
            return s.makefile().read()

    def call(self, fn):
        """|fn|() in the bridge's thread, its result."""
        result = queue.Queue()
        self.line.calls.put(lambda: result.put(fn()))
        return result.get(timeout=5)

    def wait(self, test, timeout=5):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if self.call(test):
                return True
            time.sleep(0.02)
        return False

    def test_ping_and_traceroute(self):
        self.assertIn('2 packets received', self.ask('ping nitros9 2'))
        text = self.ask('trace nitros9 3')
        self.assertIn(' 1  %s' % NITROS9, text)
        self.assertNotIn(' 2 ', text)

    def test_names(self):
        got = queue.Queue()
        self.call(lambda: self.line.host.resolve('nitros9', got.put))
        self.assertEqual(got.get(timeout=10), NITROS9)

    def test_telnet_to_the_host(self):
        def accept(conn):
            def echo(c):
                c.send(c.read().upper())
                if c.eof:
                    c.close()
            conn.notify = echo
            conn.send(b'login: ')
        self.call(lambda: self.line.host.tcp_listen(23, accept))
        with socket.socket() as s:
            s.bind(('127.0.0.1', 0))
            port = s.getsockname()[1]
        self.assertIn('->', self.ask('forward %d nitros9 23' % port))
        with socket.create_connection(('127.0.0.1', port), timeout=5) as c:
            self.assertEqual(c.recv(100), b'login: ')
            data = bytes(range(97, 123)) * 400
            c.sendall(data)
            c.shutdown(socket.SHUT_WR)
            got = b''
            while True:
                chunk = c.recv(65536)
                if not chunk:
                    break
                got += chunk
        self.assertEqual(got, data.upper())
        self.assertTrue(self.wait(lambda: not self.line.host.conns, 10))

    def test_host_connects_out(self):
        with socket.create_server(('127.0.0.1', 0)) as server:
            port = server.getsockname()[1]
            server.settimeout(5)
            events = queue.Queue()
            conn = self.call(lambda: self.line.host.tcp_connect(
                bs.GATEWAY, port, lambda c: events.put(c.state)))
            peer, _ = server.accept()
            with peer:
                self.assertEqual(events.get(timeout=5), 'ESTABLISHED')
                peer.sendall(b'Welcome to FICS\r\n')
                self.assertTrue(self.wait(lambda: len(conn.data) == 17))
                self.assertEqual(self.call(conn.read),
                                 b'Welcome to FICS\r\n')
                self.call(lambda: conn.send(b'guest\r\n'))
                peer.settimeout(5)
                self.assertEqual(peer.recv(100), b'guest\r\n')
                self.call(conn.close)
                self.assertEqual(peer.recv(100), b'')
        self.assertTrue(self.wait(lambda: conn.state == 'TIME_WAIT'))

    def test_connection_refused(self):
        with socket.socket() as s:
            s.bind(('127.0.0.1', 0))
            port = s.getsockname()[1]
        conn = self.call(lambda: self.line.host.tcp_connect(
            bs.GATEWAY, port, None))
        self.assertTrue(self.wait(lambda: conn.state == 'CLOSED'))
        self.assertEqual(conn.error, 'refused')


if __name__ == '__main__':
    unittest.main()
