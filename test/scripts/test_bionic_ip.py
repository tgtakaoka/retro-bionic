#!/usr/bin/env python3
"""Pins scripts/bionic_ip.py, the IP host a board without IP of its own
is: two of them back to back, on a clock the test turns.

    python3 -m unittest discover -s test/scripts
"""
import os
import socket
import struct
import sys
import unittest

PROJ = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
sys.path.insert(0, os.path.join(PROJ, 'scripts'))
import bionic_ip as ip  # noqa: E402

A, B, NS = '10.211.0.6', '10.211.0.7', '10.211.0.3'


class Clock:
    def __init__(self):
        self.now = 1000.0

    def __call__(self):
        return self.now


class Wire:
    """Hosts A and B, and what goes between them; |drop|(packet) loses
    a packet on the way."""
    def __init__(self):
        self.clock = Clock()
        self.a = ip.Host(A, NS, clock=self.clock)
        self.b = ip.Host(B, NS, clock=self.clock)
        self.drop = None
        self.seen = []

    def run(self, seconds=0.0, step=0.25):
        """Passes packets until none are left, turning the clock
        |seconds| on by |step|."""
        end = self.clock.now + seconds
        while True:
            moved = True
            while moved:
                moved = False
                for src, dst in ((self.a, self.b), (self.b, self.a)):
                    for packet in src.take():
                        self.seen.append(packet)
                        moved = True
                        if not (self.drop and self.drop(packet)):
                            dst.input(packet)
            if self.clock.now >= end:
                return
            self.clock.now = min(end, self.clock.now + step)


def icmp_echo(src, dst, seq=1):
    icmp = struct.pack('!BBHHH', 8, 0, 0, 0x1234, seq) + b'ping'
    icmp = icmp[:2] + struct.pack('!H', ip.checksum(icmp)) + icmp[4:]
    return ip.ip_packet(src, dst, ip.ICMP, icmp)


def tcp_flags(packet):
    hl = (packet[0] & 15) * 4
    return packet[hl + 13] if packet[9] == ip.TCP else None


class Packets(unittest.TestCase):
    def test_echo(self):
        host = ip.Host(A, NS)
        host.input(icmp_echo(B, A, 7))
        [reply] = host.take()
        self.assertEqual(ip.checksum(reply[:20]), 0)
        self.assertEqual(reply[12:20], socket.inet_aton(A) +
                         socket.inet_aton(B))
        self.assertEqual(reply[20], 0)  # echo reply
        self.assertEqual(ip.checksum(reply[20:]), 0)
        self.assertEqual(reply[24:], icmp_echo(B, A, 7)[24:])

    def test_not_ours(self):
        host = ip.Host(A, NS)
        host.input(icmp_echo(B, '10.211.0.8'))
        bad = bytearray(icmp_echo(B, A))
        bad[10] ^= 1  # header checksum
        host.input(bytes(bad))
        self.assertEqual(host.take(), [])

    def test_udp_port_unreachable(self):
        host = ip.Host(A, NS)
        probe = ip.udp_packet(B, 33434, A, 33435, bytes(12))
        host.input(probe)
        [reply] = host.take()
        self.assertEqual((reply[9], reply[20], reply[21]), (ip.ICMP, 3, 3))
        self.assertEqual(reply[28:], probe[:28])
        self.assertEqual(ip.checksum(reply[20:]), 0)

    def test_other_protocol_unreachable(self):
        host = ip.Host(A, NS)
        host.input(ip.ip_packet(B, A, 47, bytes(8)))
        [reply] = host.take()
        self.assertEqual((reply[20], reply[21]), (3, 2))

    def test_udp(self):
        host = ip.Host(A, NS)
        got = []
        sock = host.udp_bind(7, lambda *args: got.append(args))
        host.input(ip.udp_packet(B, 1234, A, 7, b'hello'))
        self.assertEqual(got, [(B, 1234, b'hello')])
        sock.sendto(B, 1234, b'back')
        [packet] = host.take()
        self.assertEqual(packet[20:28], struct.pack('!HHH', 7, 1234, 12) +
                         packet[26:28])
        self.assertEqual(ip.pseudo(A, B, ip.UDP, packet[20:]), 0)
        self.assertEqual(packet[28:], b'back')
        with self.assertRaises(OSError):
            host.udp_bind(7, None)
        sock.close()
        host.input(ip.udp_packet(B, 1234, A, 7, b'again'))
        self.assertEqual(host.take()[0][20], 3)

    def test_udp_bad_checksum(self):
        host = ip.Host(A, NS)
        got = []
        host.udp_bind(7, lambda *args: got.append(args))
        bad = bytearray(ip.udp_packet(B, 1234, A, 7, b'hello'))
        bad[-1] ^= 1
        host.input(bytes(bad))
        self.assertEqual(got, [])

    def test_tcp_closed_port(self):
        host = ip.Host(A, NS)
        syn = ip.ip_packet(B, A, ip.TCP, ip.tcp_segment(B, 1234, A, 23, 100,
                                                        0, ip.SYN, 8192))
        host.input(syn)
        [rst] = host.take()
        self.assertEqual(tcp_flags(rst), ip.RST | ip.ACK)
        self.assertEqual(struct.unpack('!I', rst[28:32])[0], 101)


class Conversation(unittest.TestCase):
    def setUp(self):
        self.wire = Wire()
        self.accepted = []
        self.events = []
        self.wire.b.tcp_listen(23, self.accept)

    def accept(self, conn):
        conn.notify = lambda c: self.events.append(('b', c.state))
        self.accepted.append(conn)

    def connect(self):
        conn = self.wire.a.tcp_connect(B, 23, lambda c: self.events.append(
            ('a', c.state)))
        self.wire.run()
        self.assertEqual(conn.state, 'ESTABLISHED')
        self.assertEqual(len(self.accepted), 1)
        return conn, self.accepted[0]

    def test_both_ways_and_close(self):
        a, b = self.connect()
        self.assertEqual(a.mss, 966)
        a.send(b'login: ')
        b.send(b'hello\r\n')
        self.wire.run()
        self.assertEqual(b.read(), b'login: ')
        self.assertEqual(a.read(), b'hello\r\n')
        a.close()
        self.wire.run()
        self.assertTrue(b.eof)
        self.assertEqual((a.state, b.state), ('FIN_WAIT_2', 'CLOSE_WAIT'))
        b.send(b'bye')
        b.close()
        self.wire.run()
        self.assertEqual(a.read(), b'bye')
        self.assertEqual((a.state, b.state), ('TIME_WAIT', 'CLOSED'))
        self.assertIsNone(b.error)
        self.wire.run(5)
        self.assertEqual(a.state, 'CLOSED')
        self.assertEqual(self.wire.a.conns, {})
        self.assertEqual(self.wire.b.conns, {})

    def test_refused(self):
        conn = self.wire.a.tcp_connect(B, 24, None)
        self.wire.run()
        self.assertEqual((conn.state, conn.error), ('CLOSED', 'refused'))

    def test_no_answer(self):
        self.wire.drop = lambda packet: True
        conn = self.wire.a.tcp_connect(B, 23, None)
        self.wire.run(300)
        self.assertEqual((conn.state, conn.error), ('CLOSED', 'timed out'))
        syns = [p for p in self.wire.seen if tcp_flags(p) == ip.SYN]
        self.assertEqual(len(syns), 1 + ip.Tcp.TRIES)

    def test_lost_syn_ack(self):
        lost = []

        def drop(packet):
            if tcp_flags(packet) == ip.SYN | ip.ACK and not lost:
                lost.append(packet)
                return True
            return False
        self.wire.drop = drop
        conn = self.wire.a.tcp_connect(B, 23, None)
        self.wire.run(5)
        self.assertEqual(conn.state, 'ESTABLISHED')
        self.assertEqual(len(self.accepted), 1)

    def test_bulk_with_losses(self):
        a, b = self.connect()
        data = bytes(i * 7 & 255 for i in range(100000))
        count = [0]

        def drop(packet):
            count[0] += 1
            return count[0] % 7 == 0
        self.wire.drop = drop
        a.send(data)
        got = bytearray()
        for _ in range(2000):
            self.wire.run(0.25)
            got += b.read()
            if len(got) == len(data):
                break
        self.assertEqual(bytes(got), data)
        self.assertEqual(a.out, bytearray())

    def test_shut_window(self):
        a, b = self.connect()
        a.send(bytes(10000))
        self.wire.run(60)
        self.assertEqual(len(b.data), ip.Tcp.RCVBUF)
        self.assertEqual(a.state, 'ESTABLISHED')  # probes, not a failure
        got = len(b.read())
        for _ in range(100):
            self.wire.run(1)
            got += len(b.read())
        self.assertEqual(got, 10000)

    def test_reset_by_peer(self):
        a, b = self.connect()
        b.abort()
        self.wire.run()
        self.assertEqual((a.state, a.error), ('CLOSED', 'reset'))

    def test_notified(self):
        a, b = self.connect()
        self.assertIn(('a', 'ESTABLISHED'), self.events)
        b.send(b'x')
        self.wire.run()
        self.assertEqual(self.events[-1], ('a', 'ESTABLISHED'))
        b.close()
        self.wire.run()
        self.assertEqual(self.events[-1], ('a', 'CLOSE_WAIT'))


class Names(unittest.TestCase):
    def test_resolve(self):
        clock = Clock()
        host = ip.Host(A, NS, clock=clock)
        got = []
        host.resolve('10.211.0.4', got.append)
        self.assertEqual(got, ['10.211.0.4'])
        host.resolve('minix', got.append)
        [query] = host.take()
        self.assertEqual(query[16:20], socket.inet_aton(NS))
        udp = query[20:]
        sport, dport = struct.unpack('!HH', udp[:4])
        self.assertEqual(dport, 53)
        q = udp[8:]
        self.assertEqual(q[12:], ip.encode_name('minix') + b'\0\1\0\1')
        answer = q[:2] + b'\x85\x80\0\1\0\2\0\0\0\0' + q[12:] + \
            struct.pack('!HHHIH', 0xc00c, 5, 1, 60, 2) + b'\xc0\x0c' + \
            struct.pack('!HHHIH', 0xc00c, 1, 1, 60, 4) + \
            socket.inet_aton('10.211.0.4')
        host.input(ip.udp_packet(NS, 53, A, sport, answer))
        self.assertEqual(got, ['10.211.0.4', '10.211.0.4'])

    def test_no_such_name(self):
        clock = Clock()
        host = ip.Host(A, NS, clock=clock)
        got = []
        host.resolve('nowhere', got.append)
        [query] = host.take()
        q = query[28:]
        sport = struct.unpack('!H', query[20:22])[0]
        host.input(ip.udp_packet(NS, 53, A, sport,
                                 q[:2] + b'\x81\x83' + q[4:]))
        self.assertEqual(got, [None])

    def test_no_name_server(self):
        clock = Clock()
        host = ip.Host(A, NS, clock=clock)
        got = []
        host.resolve('minix', got.append)
        tries = len(host.take())
        while not got and clock.now < 1100:
            clock.now += 0.5
            tries += len(host.take())
        self.assertEqual((got, tries), ([None], ip.Resolver.TRIES))


if __name__ == '__main__':
    unittest.main()
