#!/usr/bin/env python3
"""The boards' lines to the network, and to each other, through
libslirp.

    scripts/bionic-net.py [--attach] [BENCH|PORT] [--name NAME[,ALIAS]...]
                          [--address ADDRESS] [-f HOSTPORT:GUEST:GUESTPORT]...
                          [--drivewire]
    scripts/bionic-net.py --detach [BENCH|PORT]
    scripts/bionic-net.py --status | --stop | --serve
    scripts/bionic-net.py --ping GUEST [COUNT]
    scripts/bionic-net.py --traceroute GUEST [COUNT]

libslirp (Debian/Ubuntu libslirp0, Homebrew libslirp) is QEMU's
user-mode NAT: no root, no kernel interface, no firewall rules. One
bridge, started by the first --attach and left running, serves every
board's line on 10.211.0.0/24: it is the gateway 10.211.0.1 and the
name server 10.211.0.3, the host's resolver. A guest's address is the
one its disk gives it, learned from what it sends, or from --address
until it speaks. Packets between guests go from line to line, and the
bridge answers the guests' names itself: --name gives the guest's full
name and its aliases, which also go with the domain of any guest's full
name or home.arpa. Each -f forwards 127.0.0.1:HOSTPORT to GUESTPORT of
GUEST, a name or an address, and stays until another -f takes HOSTPORT.

--attach, the default, joins a line to the bridge, starting the bridge
if none runs; --detach takes it away again. A line comes and goes on
its own, as on a reflash, and the others carry on. The bridge logs to
/tmp/bionic-net/bridge.log; --serve runs it in the foreground.

A line carries SLIP, the guest's own IP, or with --drivewire DriveWire
to NitrOS-9, for which the bridge is the IP host at --address and
NitrOS-9's virtual channels its sockets (bionic_drivewire.py).

PORT is the Teensy's third USB serial, the board's line:
BIONIC_SLIP_PORT, else that of the bench the bench tools pick
(BIONIC_BENCH, the one the caller holds, or the only one on USB).
HOST:TCPPORT instead is a simulator's line. BENCH names a bench
(scripts/bionic-bench.py).

The host has no route to the guests, which are behind libslirp's NAT,
so the system's ping and traceroute cannot reach them. --ping and
--traceroute ask the running bridge to put ICMP echoes or UDP probes on
the guest's line from 10.211.0.1 and print its answers.
"""
import argparse
import errno
import ctypes
import ctypes.util
import itertools
import json
import os
import select
import socket
import struct
import subprocess
import sys
import termios
import time
import tty

import bionic_drivewire
from bionic_ip import Host, checksum, encode_name, ip_packet, udp_packet

NETWORK, NETMASK = '10.211.0.0', '255.255.255.0'
GATEWAY, NAMESERVER = '10.211.0.1', '10.211.0.3'
BROADCAST = '10.211.0.255'
# The bridge's own names, the first a reverse lookup gives; a guest's
# come with its line.
NAMES = {
    GATEWAY: ('host.home.arpa', 'host'),
    NAMESERVER: ('ns.home.arpa', 'ns'),
}
MTU = 1006  # 2.11BSD's SLMTU, the smallest guest's
MRU = 1500  # what a line may bring
CONTROL = ('127.0.0.1', 2370)
LOG = '/tmp/bionic-net/bridge.log'
GUESTS = '/tmp/bionic-net/guests.json'  # the addresses learned, by line
PROBE_PORT = 33434  # traceroute's first UDP port

END, ESC, ESC_END, ESC_ESC = 0o300, 0o333, 0o334, 0o335
ETH_P_IP, ETH_P_ARP = 0x0800, 0x0806
SLIRP_POLL_IN, SLIRP_POLL_OUT, SLIRP_POLL_PRI = 1, 2, 4
SLIRP_POLL_ERR, SLIRP_POLL_HUP = 8, 16


def load_libslirp():
    names = [ctypes.util.find_library('slirp'), 'libslirp.so.0',
             '/opt/homebrew/lib/libslirp.dylib',
             '/usr/local/lib/libslirp.dylib']
    for name in names:
        if name:
            try:
                return ctypes.CDLL(name)
            except OSError:
                pass
    sys.exit('bionic-net: libslirp not found (apt install libslirp0, '
             'brew install libslirp)')


class InAddr(ctypes.Structure):
    _fields_ = [('s_addr', ctypes.c_uint32)]  # network order


def in_addr(dotted):
    return InAddr(struct.unpack('=I', socket.inet_aton(dotted))[0])


In6Addr = ctypes.c_uint32 * 4


class SlirpConfig(ctypes.Structure):
    """libslirp.h's, through version 4."""
    _fields_ = [
        ('version', ctypes.c_uint32),
        ('restricted', ctypes.c_int),
        ('in_enabled', ctypes.c_bool),
        ('vnetwork', InAddr),
        ('vnetmask', InAddr),
        ('vhost', InAddr),
        ('in6_enabled', ctypes.c_bool),
        ('vprefix_addr6', In6Addr),
        ('vprefix_len', ctypes.c_uint8),
        ('vhost6', In6Addr),
        ('vhostname', ctypes.c_char_p),
        ('tftp_server_name', ctypes.c_char_p),
        ('tftp_path', ctypes.c_char_p),
        ('bootfile', ctypes.c_char_p),
        ('vdhcp_start', InAddr),
        ('vnameserver', InAddr),
        ('vnameserver6', In6Addr),
        ('vdnssearch', ctypes.POINTER(ctypes.c_char_p)),
        ('vdomainname', ctypes.c_char_p),
        ('if_mtu', ctypes.c_size_t),
        ('if_mru', ctypes.c_size_t),
        ('disable_host_loopback', ctypes.c_bool),
        ('enable_emu', ctypes.c_bool),
        ('outbound_addr', ctypes.c_void_p),
        ('outbound_addr6', ctypes.c_void_p),
        ('disable_dns', ctypes.c_bool),
        ('disable_dhcp', ctypes.c_bool),
    ]


WRITE_CB = ctypes.CFUNCTYPE(ctypes.c_ssize_t, ctypes.c_void_p, ctypes.c_size_t,
                            ctypes.c_void_p)
ERROR_CB = ctypes.CFUNCTYPE(None, ctypes.c_char_p, ctypes.c_void_p)
CLOCK_CB = ctypes.CFUNCTYPE(ctypes.c_int64, ctypes.c_void_p)
TIMER_CB = ctypes.CFUNCTYPE(None, ctypes.c_void_p)
TIMER_NEW_CB = ctypes.CFUNCTYPE(ctypes.c_void_p, TIMER_CB, ctypes.c_void_p,
                                ctypes.c_void_p)
TIMER_FREE_CB = ctypes.CFUNCTYPE(None, ctypes.c_void_p, ctypes.c_void_p)
TIMER_MOD_CB = ctypes.CFUNCTYPE(None, ctypes.c_void_p, ctypes.c_int64,
                                ctypes.c_void_p)
FD_CB = ctypes.CFUNCTYPE(None, ctypes.c_int, ctypes.c_void_p)
NOTIFY_CB = ctypes.CFUNCTYPE(None, ctypes.c_void_p)
INIT_CB = ctypes.CFUNCTYPE(None, ctypes.c_void_p, ctypes.c_void_p)
TIMER_NEW_OPAQUE_CB = ctypes.CFUNCTYPE(ctypes.c_void_p, ctypes.c_int,
                                       ctypes.c_void_p, ctypes.c_void_p)
ADD_POLL_CB = ctypes.CFUNCTYPE(ctypes.c_int, ctypes.c_int, ctypes.c_int,
                               ctypes.c_void_p)
GET_REVENTS_CB = ctypes.CFUNCTYPE(ctypes.c_int, ctypes.c_int, ctypes.c_void_p)


class SlirpCb(ctypes.Structure):
    _fields_ = [
        ('send_packet', WRITE_CB),
        ('guest_error', ERROR_CB),
        ('clock_get_ns', CLOCK_CB),
        ('timer_new', TIMER_NEW_CB),
        ('timer_free', TIMER_FREE_CB),
        ('timer_mod', TIMER_MOD_CB),
        ('register_poll_fd', FD_CB),
        ('unregister_poll_fd', FD_CB),
        ('notify', NOTIFY_CB),
        ('init_completed', INIT_CB),
        ('timer_new_opaque', TIMER_NEW_OPAQUE_CB),
        ('register_poll_socket', FD_CB),
        ('unregister_poll_socket', FD_CB),
    ]


def icmp_error(packet, kind, code):
    """ICMP |kind|/|code| from the gateway about |packet|."""
    hl = (packet[0] & 15) * 4
    icmp = struct.pack('!BBHI', kind, code, 0, 0) + packet[:hl + 8]
    icmp = icmp[:2] + struct.pack('!H', checksum(icmp)) + icmp[4:]
    return ip_packet(GATEWAY, socket.inet_ntoa(packet[12:16]), 1, icmp)


def in_network(address):
    return socket.inet_aton(address)[:3] == socket.inet_aton(NETWORK)[:3]


def guest_address(address):
    """Whether |address| is one a guest may have."""
    try:
        socket.inet_aton(address)
    except OSError:
        return False
    return address.count('.') == 3 and in_network(address) and \
        address not in (GATEWAY, NAMESERVER, BROADCAST, NETWORK)


def guest_mac(address):
    return bytes.fromhex('52540011') + socket.inet_aton(address)[2:]


def lookup(name, names=NAMES):
    """The address |names|, address -> (full name, alias...), gives
    |name|, or None. An alias also goes with the domain of any full name."""
    name = name.lower().rstrip('.')
    short, _, domain = name.partition('.')
    domains = {full.partition('.')[2] for full, *_ in names.values()}
    for address, (full, *aliases) in names.items():
        if name == full or name in aliases or \
                (short in aliases and domain in domains):
            return address
    return None


def reverse(name):
    """The address an in-addr.arpa |name| asks about, or None."""
    labels = name.lower().rstrip('.').split('.')
    if len(labels) != 6 or labels[4:] != ['in-addr', 'arpa']:
        return None
    try:
        return socket.inet_ntoa(bytes(int(n) for n in reversed(labels[:4])))
    except (ValueError, OSError):
        return None


def dns_answer(query, names=NAMES):
    """The bridge's answer to DNS |query| about a guest of |names|, or
    None for one the host's resolver should answer."""
    if len(query) < 12:
        return None
    ident, flags, qd = struct.unpack('!HHH', query[:6])
    if flags & 0xf800 or qd != 1:  # an answer, or not a standard query
        return None
    labels, i = [], 12
    while i < len(query) and query[i]:
        n = query[i]
        if n & 0xc0 or i + 1 + n > len(query):
            return None
        labels.append(query[i + 1:i + 1 + n].decode('ascii', 'replace'))
        i += 1 + n
    if i + 5 > len(query):
        return None
    qtype, qclass = struct.unpack('!HH', query[i + 1:i + 5])
    question = query[12:i + 5]
    name = '.'.join(labels)
    address = lookup(name, names)
    rcode, answers = 0, b''
    if address:
        if qtype in (1, 255) and qclass == 1:  # A
            answers = struct.pack('!HHHIH', 0xc00c, 1, 1, 60, 4) + \
                socket.inet_aton(address)
    else:
        address = reverse(name)
        if address is None or not in_network(address):
            return None
        if address not in names:
            rcode = 3  # NXDOMAIN
        elif qtype in (12, 255) and qclass == 1:  # PTR
            target = encode_name(names[address][0])
            answers = struct.pack('!HHHIH', 0xc00c, 12, 1, 60,
                                  len(target)) + target
    flags = 0x8400 | (flags & 0x0100) | 0x0080 | rcode  # QR AA RD RA
    return struct.pack('!HHHHHH', ident, flags, 1, 1 if answers else 0,
                       0, 0) + question + answers


class Line:
    """A board's line, by its bench's name: open while its port is
    there, its guest's address once known, and the guest's names. Its
    kind puts IP packets on the port and takes them off it."""
    kind = None

    def __init__(self, name, port, address=None, names=()):
        self.name, self.port, self.address = name, port, address
        self.names = tuple(names)  # (full name, alias...)
        self.fd = None
        self.out = bytearray()  # what the port has yet to take
        self.retry = 0.0  # when to try opening the port again
        self.why = None  # why it last closed
        self.reset()

    def open(self):
        if not self.port.startswith('/'):
            host, tcp = self.port.rsplit(':', 1)
            s = socket.create_connection((host, int(tcp)), timeout=1)
            s.setblocking(False)
            self.fd = s.detach()
            return
        fd = os.open(self.port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        try:
            tty.setraw(fd)
            attrs = termios.tcgetattr(fd)
            attrs[4] = attrs[5] = termios.B115200
            termios.tcsetattr(fd, termios.TCSANOW, attrs)
        except termios.error:
            os.close(fd)
            raise OSError(errno.ENOTTY, 'not a terminal')
        self.fd = fd

    def close(self, why):
        if self.fd is not None:
            os.close(self.fd)
        self.fd, self.why = None, why
        self.out.clear()
        self.reset()
        self.retry = time.monotonic() + 1

    def reset(self):
        """Forgets what the port brought part of."""

    def write(self, data):
        if self.fd is None or len(self.out) > 64 * 1024:
            return  # TCP sends it again; the line is behind
        self.out += data

    def send(self, packet):
        """Puts IP |packet| on the line to the guest."""
        raise NotImplementedError

    def receive(self, data):
        """The IP packets from the guest that |data| completes."""
        raise NotImplementedError

    def tick(self):
        """The IP packets from the guest that come of their own."""
        return []

    def deadline(self):
        """When tick has packets next, or None."""
        return None


class SlipLine(Line):
    """A line of SLIP frames, the guest's own IP."""
    kind = 'slip'

    def reset(self):
        self.rx = bytearray()
        self.esc = False

    def send(self, packet):
        body = packet.replace(bytes([ESC]), bytes([ESC, ESC_ESC]))
        body = body.replace(bytes([END]), bytes([ESC, ESC_END]))
        self.write(bytes([END]) + body + bytes([END]))

    def receive(self, data):
        packets = []
        for c in data:
            if c == END:
                packet, self.rx, self.esc = bytes(self.rx), bytearray(), False
                if 20 <= len(packet) <= MRU and packet[0] >> 4 == 4:
                    packets.append(packet)
            elif self.esc:
                self.rx.append({ESC_END: END, ESC_ESC: ESC}.get(c, c))
                self.esc = False
            elif c == ESC:
                self.esc = True
            elif len(self.rx) <= MRU:
                self.rx.append(c)
        return packets


class DriveWireLine(Line):
    """A line of DriveWire to NitrOS-9, which has no IP of its own: the
    guest is an IP host here, its sockets the board's virtual channels."""
    kind = 'drivewire'

    def __init__(self, name, port, address=None, names=()):
        if not address:
            raise ValueError('a DriveWire line wants --address')
        self.host = Host(address, NAMESERVER, MTU)
        self.server = bionic_drivewire.Server(
            self.host, names[0] if names else None,
            log=lambda text: log('%s: %s' % (name, text)))
        super().__init__(name, port, address, names)

    def open(self):
        super().open()
        try:
            termios.tcflush(self.fd, termios.TCIOFLUSH)  # what came before
        except termios.error:
            pass  # a simulator's socket

    def reset(self):
        self.server.reset()

    def send(self, packet):
        if self.fd is not None:
            self.host.input(packet)

    def receive(self, data):
        self.write(self.server.feed(data))
        return []

    def tick(self):
        return self.host.take() if self.fd is not None else []

    def deadline(self):
        return self.host.deadline() if self.fd is not None else None


LINES = {kind.kind: kind for kind in (SlipLine, DriveWireLine)}


class Router:
    """Where each packet goes: the lines by their guests' addresses."""
    def __init__(self, path=None):
        self.lines = {}  # name -> Line
        self.known = {}  # name -> the address its guest last had
        self.path = path  # where |known| outlives the bridge
        try:
            with open(path) as f:
                self.known = json.load(f)
        except (TypeError, OSError, ValueError):
            pass

    def attach(self, name, port, address=None, names=(), kind='slip'):
        """The new line |name| of |kind| on |port|, its guest |names| at
        |address|, or where it last was, replacing any line of that name
        or port; the one it replaces, closed, or None."""
        line = LINES[kind](name, port, address or self.known.get(name),
                           names)
        old = self.lines.pop(name, None)
        for other in [l for l in self.lines.values() if l.port == port]:
            del self.lines[other.name]
            old = old or other
        if old:
            old.close('replaced')
        self.lines[name] = line
        if address:
            self.place(line, address)
        return line

    def detach(self, name):
        line = self.find(name)
        if line:
            del self.lines[line.name]
            line.close('detached')
        return line

    def find(self, name):
        line = self.lines.get(name)
        if line is None:
            line = next((l for l in self.lines.values() if l.port == name),
                        None)
        return line

    def by_address(self, address):
        return next((l for l in self.lines.values() if l.address == address),
                    None)

    def names(self):
        """address -> (full name, alias...), the bridge's and the
        guests' whose addresses are known."""
        names = dict(NAMES)
        for line in self.lines.values():
            if line.address and line.names:
                names[line.address] = line.names
        return names

    def place(self, line, address):
        """Puts |line|'s guest at |address|, which no other line keeps."""
        for other in self.lines.values():
            if other is not line and other.address == address:
                other.address = None  # the guest moved to this line
        line.address = self.known[line.name] = address
        if self.path:
            with open(self.path, 'w') as f:
                json.dump(self.known, f)

    def learn(self, line, packet):
        """Takes the source of |packet| as |line|'s guest's address."""
        source = socket.inet_ntoa(packet[12:16])
        if source == line.address or not in_network(source) or \
                source in (GATEWAY, NAMESERVER, BROADCAST, NETWORK):
            return False
        self.place(line, source)
        return True

    def from_line(self, line, packet):
        """[(line, packet)] to send, None meaning libslirp."""
        self.learn(line, packet)
        dest = socket.inet_ntoa(packet[16:20])
        hl = (packet[0] & 15) * 4
        if dest == NAMESERVER and packet[9] == 17 and len(packet) >= hl + 8 \
                and not struct.unpack('!H', packet[6:8])[0] & 0x3fff and \
                struct.unpack('!H', packet[hl + 2:hl + 4])[0] == 53:
            reply = dns_answer(packet[hl + 8:], self.names())
            if reply is not None:
                sport = struct.unpack('!H', packet[hl:hl + 2])[0]
                return [(line, udp_packet(NAMESERVER, 53,
                                          socket.inet_ntoa(packet[12:16]),
                                          sport, reply))]
        if not in_network(dest) or dest in (GATEWAY, NAMESERVER):
            return [(None, packet)]
        if dest in (BROADCAST, NETWORK) or dest == line.address:
            return []
        peer = self.by_address(dest)
        if peer is None or peer.fd is None:
            if packet[9] == 1 and len(packet) > hl and packet[hl] in \
                    (3, 4, 5, 11, 12):
                return []  # no error about an error
            return [(line, icmp_error(packet, 3, 1))]  # host unreachable
        ttl = packet[8]
        if ttl <= 1:
            return [(line, icmp_error(packet, 11, 0))]
        head = packet[:8] + bytes([ttl - 1]) + packet[9:10] + b'\0\0' + \
            packet[12:hl]
        head = head[:10] + struct.pack('!H', checksum(head)) + head[12:]
        return [(peer, head + packet[hl:])]

    def to_guest(self, packet):
        """The line of |packet|'s destination, or None."""
        return self.by_address(socket.inet_ntoa(packet[16:20]))


class Probe:
    """A --ping or --traceroute a client asked for: one probe out at a
    time, its answer or its timeout reported to the client."""
    ICMP_ID = 0xb10c
    WAIT = 5  # seconds for an answer

    def __init__(self, bridge, client, kind, target, count):
        self.bridge, self.client, self.kind = bridge, client, kind
        self.target = target
        self.count = count  # pings, or traceroute's most hops
        self.out = None  # (key, time sent) of the probe awaiting an answer
        self.seq = 0
        self.next_at = time.monotonic()
        self.done = False
        self.rtts = []
        self.ttl, self.hop = 1, []  # traceroute's hop and its answers
        self.reached = False
        if kind == 'ping':
            self.say('PING %s from %s: 56 data bytes' % (target, GATEWAY))
        else:
            self.say('traceroute to %s from %s, %d hops max' %
                     (target, GATEWAY, count))

    def say(self, text):
        try:
            self.client.sendall(text.encode() + b'\n')
        except OSError:
            self.done = True

    def send(self, proto, payload, ttl=64, ident=0):
        line = self.bridge.router.by_address(self.target)
        if line:
            line.send(ip_packet(GATEWAY, self.target, proto, payload, ttl,
                                ident))

    def tick(self, now):
        if self.done:
            return
        if self.out and now - self.out[1] > self.WAIT:
            self.out = None
            if self.kind == 'trace':
                self.trace_result('*')
            else:
                self.say('Request timeout for icmp_seq %d' % (self.seq - 1))
        if self.out or self.done or now < self.next_at:
            return
        if self.kind == 'ping':
            if self.seq >= self.count:
                self.finish()
                return
            icmp = struct.pack('!BBHHH', 8, 0, 0, self.ICMP_ID,
                               self.seq) + bytes(range(56))
            icmp = icmp[:2] + struct.pack('!H', checksum(icmp)) + icmp[4:]
            self.out = (self.seq, now)
            self.send(1, icmp, ident=self.seq)
            self.seq += 1
            self.next_at = now + 1
        else:
            port = PROBE_PORT + self.seq
            udp = struct.pack('!HHHH', PROBE_PORT, port, 20, 0) + bytes(12)
            self.out = (port, now)
            self.send(17, udp, ttl=self.ttl, ident=port)
            self.seq += 1

    def trace_result(self, text):
        self.hop.append(text)
        if len(self.hop) < 3:
            return
        self.say('%2d  %s' % (self.ttl, '  '.join(self.hop)))
        self.ttl, self.hop = self.ttl + 1, []
        if self.reached or self.ttl > self.count:
            self.finish()

    def answer(self, packet):
        """Whether |packet|, from the line, answers the probe out."""
        hl = (packet[0] & 15) * 4
        if self.out is None or packet[9] != 1 or len(packet) < hl + 8 or \
                packet[16:20] != socket.inet_aton(GATEWAY):
            return False
        icmp = packet[hl:]
        ms = (time.monotonic() - self.out[1]) * 1000
        source = socket.inet_ntoa(packet[12:16])
        if self.kind == 'ping' and icmp[0] == 0:
            ident, seq = struct.unpack('!HH', icmp[4:8])
            if ident != self.ICMP_ID or seq != self.out[0] or \
                    source != self.target:
                return False
            self.out = None
            self.rtts.append(ms)
            self.say('%d bytes from %s: icmp_seq=%d ttl=%d time=%.1f ms' %
                     (len(icmp), source, seq, packet[8], ms))
            return True
        if self.kind == 'trace' and icmp[0] in (3, 11) and len(icmp) >= 36:
            inner = icmp[8:]
            ihl = (inner[0] & 15) * 4
            if inner[9] != 17 or len(inner) < ihl + 4 or \
                    struct.unpack('!H', inner[ihl + 2:ihl + 4])[0] != \
                    self.out[0]:
                return False
            self.out = None
            text = '%.1f ms' % ms
            if not self.hop:
                text = '%s  %s' % (source, text)
            if icmp[0] == 3:  # unreachable: the guest itself answered
                self.reached = True
                if icmp[1] != 3:
                    text += ' !%d' % icmp[1]
            self.trace_result(text)
            return True
        return False

    def finish(self):
        if self.kind == 'ping':
            got = len(self.rtts)
            self.say('--- %s ping statistics ---' % self.target)
            self.say('%d packets transmitted, %d packets received, '
                     '%d%% packet loss' % (self.seq, got,
                                           100 * (self.seq - got) //
                                           max(self.seq, 1)))
            if self.rtts:
                self.say('round-trip min/avg/max = %.1f/%.1f/%.1f ms' % (
                    min(self.rtts), sum(self.rtts) / got, max(self.rtts)))
        self.done = True


def log(*args):
    print(time.strftime('%H:%M:%S'), 'bionic-net:', *args, file=sys.stderr,
          flush=True)


def guest_of(line):
    if line.address and line.names:
        return '%s (%s)' % (line.address, line.names[-1])
    return line.address or 'not yet heard'


def describe(line):
    state = 'up' if line.fd is not None else \
        'down: %s' % line.why if line.why else 'waiting'
    where = line.name if line.name == line.port else '%s %s' % (line.name,
                                                                line.port)
    text = '%s, %s, guest %s' % (where, state, guest_of(line))
    if isinstance(line, DriveWireLine):
        text += '\n  ' + line.server.describe()
    return text


class Bridge:
    def __init__(self, lib, control=CONTROL, guests=None):
        self.lib = lib
        self.router = Router(guests)
        self.forwards = {}  # host port -> (guest address, guest port)
        self.slirp_mac = bytes(6)
        self.timers = {}  # id -> [callback, opaque, expiry in ms or None]
        self.timer_ids = itertools.count(1)
        self.pollfds = []
        self.probes = []
        self.running = True
        self.control = socket.socket()
        self.control.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        try:
            self.control.bind(control)
        except OSError as e:
            sys.exit('bionic-net: %s:%d: %s' % (control + (e.strerror,)))
        self.control.listen()
        self.control.setblocking(False)

        def send_packet(buf, size, _):
            self.from_slirp(ctypes.string_at(buf, size))
            return size

        def timer_new(cb, cb_opaque, _):
            key = next(self.timer_ids)
            self.timers[key] = [cb, cb_opaque, None]
            return key

        def timer_mod(key, expire_ms, _):
            self.timers[key][2] = expire_ms

        def add_poll(fd, events, _):
            self.pollfds.append((fd, events))
            return len(self.pollfds) - 1

        def get_revents(idx, _):
            return self.revents.get(idx, 0)

        # ctypes keeps no reference of its own: each callback lives here.
        self.cb = SlirpCb(
            send_packet=WRITE_CB(send_packet),
            guest_error=ERROR_CB(lambda m, _: log('guest error:', m.decode())),
            clock_get_ns=CLOCK_CB(lambda _: time.monotonic_ns()),
            timer_new=TIMER_NEW_CB(timer_new),
            timer_free=TIMER_FREE_CB(lambda k, _: self.timers.pop(k, None)),
            timer_mod=TIMER_MOD_CB(timer_mod),
            register_poll_fd=FD_CB(lambda fd, _: None),
            unregister_poll_fd=FD_CB(lambda fd, _: None),
            notify=NOTIFY_CB(lambda _: None),
            init_completed=INIT_CB(lambda s, _: None),
            timer_new_opaque=TIMER_NEW_OPAQUE_CB(),
            register_poll_socket=FD_CB(lambda fd, _: None),
            unregister_poll_socket=FD_CB(lambda fd, _: None))
        self.add_poll = ADD_POLL_CB(add_poll)
        self.get_revents = GET_REVENTS_CB(get_revents)
        self.revents = {}

        cfg = SlirpConfig(version=4, in_enabled=True,
                          vnetwork=in_addr(NETWORK), vnetmask=in_addr(NETMASK),
                          vhost=in_addr(GATEWAY),
                          vnameserver=in_addr(NAMESERVER),
                          vdhcp_start=in_addr('10.211.0.15'),
                          if_mtu=MTU, if_mru=MRU, disable_dhcp=True)
        lib.slirp_new.restype = ctypes.c_void_p
        lib.slirp_new.argtypes = [ctypes.POINTER(SlirpConfig),
                                  ctypes.POINTER(SlirpCb), ctypes.c_void_p]
        lib.slirp_input.argtypes = [ctypes.c_void_p, ctypes.c_char_p,
                                    ctypes.c_int]
        lib.slirp_pollfds_fill_socket.argtypes = [
            ctypes.c_void_p, ctypes.POINTER(ctypes.c_uint32), ADD_POLL_CB,
            ctypes.c_void_p]
        lib.slirp_pollfds_poll.argtypes = [ctypes.c_void_p, ctypes.c_int,
                                           GET_REVENTS_CB, ctypes.c_void_p]
        lib.slirp_add_hostfwd.argtypes = [ctypes.c_void_p, ctypes.c_int,
                                          InAddr, ctypes.c_int, InAddr,
                                          ctypes.c_int]
        lib.slirp_remove_hostfwd.argtypes = [ctypes.c_void_p, ctypes.c_int,
                                             InAddr, ctypes.c_int]
        self.cfg = cfg
        self.slirp = lib.slirp_new(ctypes.byref(cfg), ctypes.byref(self.cb),
                                   None)
        if not self.slirp:
            sys.exit('bionic-net: slirp_new failed')

    def forward(self, host_port, guest, guest_port):
        """Forwards |host_port| to |guest_port| of |guest|, in place of
        what it forwarded to before."""
        text = '127.0.0.1:%d -> %s:%d' % (host_port, guest, guest_port)
        if self.forwards.get(host_port) == (guest, guest_port):
            return text
        if host_port in self.forwards:
            self.lib.slirp_remove_hostfwd(self.slirp, 0, in_addr('127.0.0.1'),
                                          host_port)
            del self.forwards[host_port]
        if self.lib.slirp_add_hostfwd(self.slirp, 0, in_addr('127.0.0.1'),
                                      host_port, in_addr(guest),
                                      guest_port) < 0:
            return 'error: cannot forward port %d' % host_port
        self.forwards[host_port] = (guest, guest_port)
        return text

    # ------------------------------------------------------------ slirp
    def from_slirp(self, frame):
        """An Ethernet frame from libslirp: an IP packet goes out on its
        guest's line; an ARP request for a guest, which SLIP has not, is
        answered here."""
        if len(frame) < 14:
            return
        self.slirp_mac = frame[6:12]
        kind = struct.unpack('!H', frame[12:14])[0]
        if kind == ETH_P_IP and len(frame) >= 34:
            # Without the padding of a short frame, which Minix takes
            # as the packet's.
            size = struct.unpack('!H', frame[16:18])[0]
            packet = frame[14:14 + size]
            line = self.router.to_guest(packet)
            if line:
                line.send(packet)
        elif kind == ETH_P_ARP and len(frame) >= 42 and frame[20:22] == b'\0\1':
            arp = frame[14:42]
            target = socket.inet_ntoa(arp[24:28])
            if self.router.by_address(target) is None:
                return
            mac = guest_mac(target)
            reply = arp[:6] + b'\0\2' + mac + arp[24:28] + arp[8:18]
            self.to_slirp(frame[6:12] + mac + struct.pack('!H', ETH_P_ARP) +
                          reply)

    def to_slirp(self, frame):
        self.lib.slirp_input(self.slirp, frame, len(frame))

    # ------------------------------------------------------------ lines
    def from_line(self, line, packet):
        if self.router.learn(line, packet):
            log('%s: guest %s' % (line.name, guest_of(line)))
        if any(p.answer(packet) for p in self.probes):
            return
        for peer, out in self.router.from_line(line, packet):
            if peer is None:
                self.to_slirp(self.slirp_mac + guest_mac(
                    socket.inet_ntoa(out[12:16])) +
                    struct.pack('!H', ETH_P_IP) + out)
            else:
                peer.send(out)

    def service(self, line, ev):
        """Reads and writes |line| as poll found it, closing it if it
        went away."""
        if ev & select.POLLIN:
            try:
                data = os.read(line.fd, 4096)
            except OSError as e:
                return self.lose(line, e.strerror)
            if not data:
                return self.lose(line, 'closed')
            for packet in line.receive(data):
                self.from_line(line, packet)
        elif ev & (select.POLLERR | select.POLLHUP | select.POLLNVAL):
            return self.lose(line, 'gone')
        if line.out and ev & select.POLLOUT:
            try:
                n = os.write(line.fd, line.out)
            except BlockingIOError:
                return
            except OSError as e:
                return self.lose(line, e.strerror)
            del line.out[:n]

    def lose(self, line, why):
        log('%s: %s: %s' % (line.name, line.port, why))
        line.close(why)

    # ------------------------------------------------------------- loop
    def run(self):
        while self.running:
            self.step()
        for line in list(self.router.lines.values()):
            line.close('stopped')
        self.control.close()

    def step(self):
        now = time.monotonic()
        timeout = ctypes.c_uint32(1000)
        for line in self.router.lines.values():
            if line.fd is None and now >= line.retry:
                try:
                    line.open()
                    line.why = None
                    log('%s: %s up' % (line.name, line.port))
                except OSError:
                    line.retry = now + 1
            if line.fd is None:
                timeout.value = min(timeout.value,
                                    max(0, int((line.retry - now) * 1000)))
            deadline = line.deadline()
            if deadline is not None:
                timeout.value = min(timeout.value,
                                    max(0, int((deadline - now) * 1000)))
        self.pollfds = []
        self.lib.slirp_pollfds_fill_socket(
            self.slirp, ctypes.byref(timeout), self.add_poll, None)
        ms = time.monotonic_ns() // 1000000
        for _, _, expiry in self.timers.values():
            if expiry is not None:
                timeout.value = max(0, min(timeout.value, expiry - ms))
        poller = select.poll()
        for fd, events in self.pollfds:
            poller.register(fd, (select.POLLIN if events & SLIRP_POLL_IN
                                 else 0) |
                            (select.POLLOUT if events & SLIRP_POLL_OUT
                             else 0) |
                            (select.POLLPRI if events & SLIRP_POLL_PRI
                             else 0))
        lines = [l for l in self.router.lines.values() if l.fd is not None]
        for line in lines:
            poller.register(line.fd, select.POLLIN |
                            (select.POLLOUT if line.out else 0))
        poller.register(self.control, select.POLLIN)
        if self.probes:
            timeout.value = min(timeout.value, 100)
        ready = dict(poller.poll(timeout.value))
        self.revents = {}
        for idx, (fd, _) in enumerate(self.pollfds):
            ev = ready.get(fd, 0)
            self.revents[idx] = (
                (SLIRP_POLL_IN if ev & select.POLLIN else 0) |
                (SLIRP_POLL_OUT if ev & select.POLLOUT else 0) |
                (SLIRP_POLL_PRI if ev & select.POLLPRI else 0) |
                (SLIRP_POLL_ERR if ev & select.POLLERR else 0) |
                (SLIRP_POLL_HUP if ev & select.POLLHUP else 0))
        self.lib.slirp_pollfds_poll(self.slirp, 0, self.get_revents, None)
        ms = time.monotonic_ns() // 1000000
        for timer in list(self.timers.values()):
            if timer[2] is not None and ms >= timer[2]:
                timer[2] = None
                timer[0](timer[1])
        for line in lines:
            if line.fd is not None:  # not detached on the way
                self.service(line, ready.get(line.fd, 0))
        for line in list(self.router.lines.values()):
            for packet in line.tick():
                self.from_line(line, packet)
        if ready.get(self.control.fileno(), 0):
            self.accept()
        for probe in self.probes:
            probe.tick(time.monotonic())
        for probe in [p for p in self.probes if p.done]:
            probe.client.close()
            self.probes.remove(probe)

    # ---------------------------------------------------------- control
    def accept(self):
        """A request from a client, one line: attach NAME PORT
        [address=ADDRESS] [names=NAME,ALIAS...] [kind=KIND], detach NAME,
        forward HOSTPORT GUEST GUESTPORT, status, stop, or ping or trace GUEST
        COUNT, whose answers follow as they come."""
        try:
            client, _ = self.control.accept()
        except OSError:
            return
        client.settimeout(2)
        try:
            words = client.makefile().readline().split()
        except OSError:
            words = []
        client.settimeout(None)
        if len(words) == 3 and words[0] in ('ping', 'trace') and \
                words[2].isdigit():
            target = lookup(words[1], self.router.names()) or words[1]
            if self.router.by_address(target) is None:
                self.reply(client, 'error: no guest %s on a line' % words[1])
            else:
                self.probes.append(Probe(self, client, words[0], target,
                                         int(words[2])))
            return
        self.reply(client, self.command(words))

    def reply(self, client, text):
        try:
            client.sendall(text.encode() + b'\n')
        except OSError:
            pass
        client.close()

    def command(self, words):
        if len(words) >= 3 and words[0] == 'attach':
            options = dict(w.partition('=')[::2] for w in words[3:])
            address = options.pop('address', None)
            names = [n for n in options.pop('names', '').lower().split(',')
                     if n]
            kind = options.pop('kind', 'slip')
            if options or kind not in LINES or \
                    (address and not guest_address(address)):
                return 'error: %s' % ' '.join(words)
            try:
                line = self.router.attach(words[1], words[2], address, names,
                                          kind)
            except ValueError as e:
                return 'error: %s' % e
            log('%s: attached %s' % (line.name, line.port))
            return 'attached ' + describe(line)
        if len(words) == 2 and words[0] == 'detach':
            line = self.router.detach(words[1])
            if line is None:
                return 'error: %s not attached' % words[1]
            log('%s: detached %s' % (line.name, line.port))
            return 'detached %s %s' % (line.name, line.port)
        if len(words) == 4 and words[0] == 'forward' and \
                words[1].isdigit() and words[3].isdigit():
            guest = lookup(words[2], self.router.names()) or words[2]
            if not guest_address(guest):
                return 'error: no guest %s' % words[2]
            text = self.forward(int(words[1]), guest, int(words[3]))
            log(text)
            return text
        if words == ['status']:
            return '\n'.join([describe(l) for l in self.router.lines.values()]
                             or ['no line attached'])
        if words == ['stop']:
            self.running = False
            log('stopped')
            return 'stopped'
        return 'error: %s' % ' '.join(words)


def request(text, start=False, control=CONTROL):
    """Sends |text| to the running bridge, starting one if |start|; the
    socket to read its answer from."""
    for tries in range(50):
        try:
            s = socket.create_connection(control)
            s.sendall(text.encode() + b'\n')
            return s
        except OSError as e:
            if e.errno != errno.ECONNREFUSED:
                raise
            if not start:
                sys.exit('bionic-net: no bridge running (%s:%d)' % control)
        if tries == 0:
            os.makedirs(os.path.dirname(LOG), exist_ok=True)
            with open(LOG, 'a') as out:
                subprocess.Popen([sys.executable, os.path.abspath(__file__),
                                  '--serve'], stdin=subprocess.DEVNULL,
                                 stdout=out, stderr=out,
                                 start_new_session=True)
        time.sleep(0.1)
    sys.exit('bionic-net: the bridge did not start (%s)' % LOG)


def ask(text, start=False):
    """Prints the running bridge's answer to |text|; whether it was no
    error."""
    s = request(text, start)
    ok = True
    with s:
        for line in s.makefile():
            ok = ok and not line.startswith('error:')
            sys.stdout.write(line)
            sys.stdout.flush()
    return ok


def line_of(target):
    """(name, port) of the line |target| names: a port, a bench, or with
    none the bench the bench tools pick."""
    import bionic_benches
    if target and (target.startswith('/') or ':' in target):
        return target, target
    if target:
        port = bionic_benches.port(target, bionic_benches.SLIP)
        if port is None:
            sys.exit('bionic-net: %s is not on USB' % target)
        return target, port
    name, port = bionic_benches.select_slip()
    return name or port, port


def main():
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('-f', dest='forwards', action='append', default=[],
                   metavar='HOSTPORT:GUEST:GUESTPORT')
    p.add_argument('--name', metavar='NAME[,ALIAS]...')
    p.add_argument('--address')
    p.add_argument('--drivewire', action='store_true')
    p.add_argument('--attach', action='store_true')
    p.add_argument('--detach', action='store_true')
    p.add_argument('--status', action='store_true')
    p.add_argument('--stop', action='store_true')
    p.add_argument('--serve', action='store_true')
    p.add_argument('--ping', action='store_true')
    p.add_argument('--traceroute', action='store_true')
    p.add_argument('args', nargs='*', metavar='BENCH|PORT|GUEST|COUNT')
    a = p.parse_args()
    if a.ping or a.traceroute:
        guest, count = None, 4 if a.ping else 8
        for arg in a.args:
            if arg.isdigit():
                count = int(arg)
            else:
                guest = arg
        if guest is None:
            sys.exit('bionic-net: name the guest')
        return 0 if ask('%s %s %d' % ('ping' if a.ping else 'trace', guest,
                                      count)) else 1
    if a.status:
        return 0 if ask('status') else 1
    if a.stop:
        return 0 if ask('stop') else 1
    if a.serve:
        try:
            Bridge(load_libslirp(), guests=GUESTS).run()
        except KeyboardInterrupt:
            pass
        return
    if len(a.args) > 1:
        p.error('one BENCH or PORT')
    name, port = line_of(a.args[0] if a.args else None)
    if a.detach:
        return 0 if ask('detach %s' % name) else 1
    text = 'attach %s %s' % (name, port)
    if a.address:
        text += ' address=' + a.address
    if a.name:
        text += ' names=' + a.name
    if a.drivewire:
        text += ' kind=drivewire'
    ok = ask(text, start=True)
    for f in a.forwards:
        host_port, guest, guest_port = f.split(':')
        ok = ask('forward %s %s %s' % (host_port, guest, guest_port)) and ok
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
