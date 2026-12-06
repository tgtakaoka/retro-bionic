#!/usr/bin/env python3
"""The DCJ11's SLIP line to the network through libslirp.

    scripts/bionic-slirp.py [-f HOSTPORT:GUESTPORT]... [PORT]
    scripts/bionic-slirp.py --ping [COUNT]
    scripts/bionic-slirp.py --traceroute

libslirp (Debian/Ubuntu libslirp0, Homebrew libslirp) is QEMU's
user-mode NAT: no root, no kernel interface, no firewall rules. The
PDP-11 is 10.211.0.2, its gateway 10.211.0.1 and its name server
10.211.0.3, the host's resolver. Each -f forwards 127.0.0.1:HOSTPORT to
the PDP-11's TCP GUESTPORT; without any, 2323 goes to telnet (23).

PORT is the Teensy's third USB serial, the board's second DL11: on
Linux the one /dev/serial/by-id/*Triple_Serial*-if04 by default, or
with several the one of the bench the caller holds, on
macOS the third /dev/cu.usbmodem* of the Teensy. HOST:TCPPORT instead
is a simulator's line. A port that goes away, as on a reflash, is
opened again when it comes back.

The host has no route to the PDP-11, which is behind libslirp's NAT, so
the system's ping and traceroute cannot reach it. --ping and
--traceroute ask the running bridge, through 127.0.0.1:2370, to put ICMP
echoes or UDP probes on the line from 10.211.0.1 and print the
PDP-11's answers.
"""
import argparse
import errno
import ctypes
import ctypes.util
import glob
import os
import select
import socket
import struct
import sys
import termios
import time
import tty

GUEST = '10.211.0.2'
NETWORK, NETMASK = '10.211.0.0', '255.255.255.0'
GATEWAY, NAMESERVER = '10.211.0.1', '10.211.0.3'
MTU = 1006  # 2.11BSD's SLMTU
CONTROL = ('127.0.0.1', 2370)
PROBE_PORT = 33434  # traceroute's first UDP port
LINUX_PORT = '/dev/serial/by-id/usb-Teensyduino_Triple_Serial_*-if04'

END, ESC, ESC_END, ESC_ESC = 0o300, 0o333, 0o334, 0o335
ETH_P_IP, ETH_P_ARP = 0x0800, 0x0806
GUEST_MAC = bytes.fromhex('525400110002')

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
    sys.exit('bionic-slirp: libslirp not found (apt install libslirp0, '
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


def checksum(data):
    if len(data) & 1:
        data += b'\0'
    total = sum(struct.unpack('!%dH' % (len(data) // 2), data))
    while total >> 16:
        total = (total & 0xffff) + (total >> 16)
    return ~total & 0xffff


def ip_packet(proto, payload, ttl=64, ident=0):
    """An IP packet from the gateway to the PDP-11."""
    head = struct.pack('!BBHHHBBH4s4s', 0x45, 0, 20 + len(payload), ident, 0,
                       ttl, proto, 0, socket.inet_aton(GATEWAY),
                       socket.inet_aton(GUEST))
    return (head[:10] + struct.pack('!H', checksum(head)) + head[12:] +
            payload)


class Probe:
    """A --ping or --traceroute a client asked for: one probe out at a
    time, its answer or its timeout reported to the client."""
    ICMP_ID = 0xb10c
    WAIT = 5  # seconds for an answer

    def __init__(self, bridge, client, kind, count):
        self.bridge, self.client, self.kind = bridge, client, kind
        self.count = count  # pings, or traceroute's most hops
        self.out = None  # (key, time sent) of the probe awaiting an answer
        self.seq = 0
        self.next_at = time.monotonic()
        self.done = False
        self.rtts = []
        self.ttl, self.hop = 1, []  # traceroute's hop and its answers
        self.reached = False
        if kind == 'ping':
            self.say('PING %s from %s: 56 data bytes' % (GUEST, GATEWAY))
        else:
            self.say('traceroute to %s from %s, %d hops max' %
                     (GUEST, GATEWAY, count))

    def say(self, text):
        try:
            self.client.sendall(text.encode() + b'\n')
        except OSError:
            self.done = True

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
            self.bridge.slip_send(ip_packet(1, icmp, ident=self.seq))
            self.seq += 1
            self.next_at = now + 1
        else:
            port = PROBE_PORT + self.seq
            udp = struct.pack('!HHHH', PROBE_PORT, port, 20, 0) + bytes(12)
            self.out = (port, now)
            self.bridge.slip_send(ip_packet(17, udp, ttl=self.ttl,
                                            ident=port))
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
        if self.out is None or packet[9] != 1 or len(packet) < hl + 8:
            return False
        icmp = packet[hl:]
        ms = (time.monotonic() - self.out[1]) * 1000
        source = socket.inet_ntoa(packet[12:16])
        if self.kind == 'ping' and icmp[0] == 0:
            ident, seq = struct.unpack('!HH', icmp[4:8])
            if ident != self.ICMP_ID or seq != self.out[0]:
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
            if icmp[0] == 3:  # unreachable: the PDP-11 itself answered
                self.reached = True
                if icmp[1] != 3:
                    text += ' !%d' % icmp[1]
            self.trace_result(text)
            return True
        return False

    def finish(self):
        if self.kind == 'ping':
            got = len(self.rtts)
            self.say('--- %s ping statistics ---' % GUEST)
            self.say('%d packets transmitted, %d packets received, '
                     '%d%% packet loss' % (self.seq, got,
                                           100 * (self.seq - got) //
                                           max(self.seq, 1)))
            if self.rtts:
                self.say('round-trip min/avg/max = %.1f/%.1f/%.1f ms' % (
                    min(self.rtts), sum(self.rtts) / got, max(self.rtts)))
        self.done = True


def log(*args):
    print('bionic-slirp:', *args, file=sys.stderr, flush=True)


class Bridge:
    def __init__(self, lib, port, forwards):
        self.lib = lib
        self.port = port
        self.line = None
        self.out = bytearray()  # SLIP frames the line has yet to take
        self.rx = bytearray()
        self.esc = False
        self.slirp_mac = bytes(6)
        self.timers = {}  # id -> [callback, opaque, expiry in ms or None]
        self.pollfds = []
        self.probes = []
        self.control = socket.socket()
        self.control.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        try:
            self.control.bind(CONTROL)
        except OSError as e:
            sys.exit('bionic-slirp: %s:%d: %s' % (CONTROL + (e.strerror,)))
        self.control.listen()
        self.control.setblocking(False)

        def send_packet(buf, size, _):
            self.from_slirp(ctypes.string_at(buf, size))
            return size

        def timer_new(cb, cb_opaque, _):
            key = len(self.timers) + 1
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
                          if_mtu=MTU, if_mru=MTU, disable_dhcp=True)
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
        self.cfg = cfg
        self.slirp = lib.slirp_new(ctypes.byref(cfg), ctypes.byref(self.cb),
                                   None)
        if not self.slirp:
            sys.exit('bionic-slirp: slirp_new failed')
        for host_port, guest_port in forwards:
            if lib.slirp_add_hostfwd(self.slirp, 0, in_addr('127.0.0.1'),
                                     host_port, in_addr(GUEST),
                                     guest_port) < 0:
                sys.exit('bionic-slirp: cannot forward port %d' % host_port)
            log('127.0.0.1:%d -> %s:%d' % (host_port, GUEST, guest_port))

    # ------------------------------------------------------------ slirp
    def from_slirp(self, frame):
        """An Ethernet frame from libslirp: an IP packet goes out on the
        line; an ARP request for the PDP-11, which SLIP has not, is
        answered here."""
        if len(frame) < 14:
            return
        self.slirp_mac = frame[6:12]
        kind = struct.unpack('!H', frame[12:14])[0]
        if kind == ETH_P_IP and len(frame) >= 34:
            # Without the padding of a short frame, which Minix takes
            # as the packet's.
            size = struct.unpack('!H', frame[16:18])[0]
            self.slip_send(frame[14:14 + size])
        elif kind == ETH_P_ARP and len(frame) >= 42 and frame[20:22] == b'\0\1':
            arp = frame[14:42]
            reply = (arp[:6] + b'\0\2' + GUEST_MAC + arp[24:28] +
                     arp[8:18])
            self.to_slirp(frame[6:12] + GUEST_MAC +
                          struct.pack('!H', ETH_P_ARP) + reply)

    def to_slirp(self, frame):
        self.lib.slirp_input(self.slirp, frame, len(frame))

    # ------------------------------------------------------------- line
    def slip_send(self, packet):
        if self.line is None or len(self.out) > 64 * 1024:
            return  # TCP sends it again; the line is behind
        body = packet.replace(bytes([ESC]), bytes([ESC, ESC_ESC]))
        body = body.replace(bytes([END]), bytes([ESC, ESC_END]))
        self.out += bytes([END]) + body + bytes([END])

    def slip_receive(self, data):
        for c in data:
            if c == END:
                packet, self.rx, self.esc = bytes(self.rx), bytearray(), False
                if 20 <= len(packet) <= MTU and packet[0] >> 4 == 4 and \
                        not any(p.answer(packet) for p in self.probes):
                    self.to_slirp(self.slirp_mac + GUEST_MAC +
                                  struct.pack('!H', ETH_P_IP) + packet)
            elif self.esc:
                self.rx.append({ESC_END: END, ESC_ESC: ESC}.get(c, c))
                self.esc = False
            elif c == ESC:
                self.esc = True
            elif len(self.rx) <= MTU:
                self.rx.append(c)

    def open_line(self):
        if not self.port.startswith('/'):
            host, tcp = self.port.rsplit(':', 1)
            s = socket.create_connection((host, int(tcp)))
            s.setblocking(False)
            return s.detach()
        fd = os.open(self.port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        tty.setraw(fd)
        attrs = termios.tcgetattr(fd)
        attrs[4] = attrs[5] = termios.B115200
        termios.tcsetattr(fd, termios.TCSANOW, attrs)
        return fd

    def close_line(self, why):
        log('%s: %s' % (self.port, why))
        os.close(self.line)
        self.line = None
        self.out.clear()

    # ------------------------------------------------------------- loop
    def run(self):
        while True:
            if self.line is None:
                try:
                    self.line = self.open_line()
                except OSError:
                    time.sleep(1)
                    continue
                log('%s: %s via %s' % (self.port, GUEST, GATEWAY))
            timeout = ctypes.c_uint32(1000)
            self.pollfds = []
            self.lib.slirp_pollfds_fill_socket(
                self.slirp, ctypes.byref(timeout), self.add_poll, None)
            now = time.monotonic_ns() // 1000000
            for _, _, expiry in self.timers.values():
                if expiry is not None:
                    timeout.value = max(0, min(timeout.value, expiry - now))
            poller = select.poll()
            for fd, events in self.pollfds:
                poller.register(fd, (select.POLLIN if events & SLIRP_POLL_IN
                                     else 0) |
                                (select.POLLOUT if events & SLIRP_POLL_OUT
                                 else 0) |
                                (select.POLLPRI if events & SLIRP_POLL_PRI
                                 else 0))
            poller.register(self.line, select.POLLIN |
                            (select.POLLOUT if self.out else 0))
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
            now = time.monotonic_ns() // 1000000
            for timer in list(self.timers.values()):
                if timer[2] is not None and now >= timer[2]:
                    timer[2] = None
                    timer[0](timer[1])
            if ready.get(self.control.fileno(), 0):
                self.accept()
            for probe in self.probes:
                probe.tick(time.monotonic())
            for probe in [p for p in self.probes if p.done]:
                probe.client.close()
                self.probes.remove(probe)
            ev = ready.get(self.line, 0)
            if ev & select.POLLIN:
                try:
                    data = os.read(self.line, 4096)
                except OSError as e:
                    self.close_line(e.strerror)
                    continue
                if not data:
                    self.close_line('closed')
                    continue
                self.slip_receive(data)
            elif ev & (select.POLLERR | select.POLLHUP | select.POLLNVAL):
                self.close_line('gone')
                continue
            if self.out and ev & select.POLLOUT:
                try:
                    n = os.write(self.line, self.out)
                except BlockingIOError:
                    continue
                except OSError as e:
                    self.close_line(e.strerror)
                    continue
                del self.out[:n]


    def accept(self):
        """A --ping or --traceroute: one line naming it and its count."""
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
        if len(words) == 2 and words[0] in ('ping', 'trace') and \
                words[1].isdigit():
            self.probes.append(Probe(self, client, words[0], int(words[1])))
        else:
            client.close()


def ask(kind, count):
    """Has the running bridge probe the PDP-11, printing what comes back."""
    try:
        s = socket.create_connection(CONTROL)
    except OSError as e:
        if e.errno == errno.ECONNREFUSED:
            sys.exit('bionic-slirp: no bridge running (%s:%d)' % CONTROL)
        raise
    s.sendall(b'%s %d\n' % (kind.encode(), count))
    while True:
        data = s.recv(4096)
        if not data:
            break
        sys.stdout.write(data.decode())
        sys.stdout.flush()


def default_port():
    if sys.platform == 'darwin':
        found = sorted(glob.glob('/dev/cu.usbmodem*'))
        if len(found) == 3:  # console, halt port, SLIP line
            return found[2]
        sys.exit('bionic-slirp: name the port (%s)' % ' '.join(found))
    found = glob.glob(LINUX_PORT)
    if len(found) > 1:  # several benches: the one the caller holds
        from importlib.machinery import SourceFileLoader
        bench = SourceFileLoader('bench', os.path.join(
                os.path.dirname(os.path.abspath(__file__)),
                'bionic-bench.py')).load_module()
        name = bench.mine()
        serial = name and bench.serial_of(name)
        if serial:
            return bench.port_of(serial, 4)
    if len(found) != 1:
        sys.exit('bionic-slirp: %d of %s; name one' % (len(found), LINUX_PORT))
    return found[0]


def main():
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('-f', dest='forwards', action='append', default=[],
                   metavar='HOSTPORT:GUESTPORT')
    p.add_argument('--ping', nargs='?', type=int, const=4, metavar='COUNT')
    p.add_argument('--traceroute', action='store_true')
    p.add_argument('port', nargs='?')
    a = p.parse_args()
    if a.ping is not None:
        return ask('ping', a.ping)
    if a.traceroute:
        return ask('trace', 8)
    forwards = [tuple(int(n) for n in f.split(':')) for f in a.forwards]
    try:
        Bridge(load_libslirp(), a.port or default_port(),
               forwards or [(2323, 23)]).run()
    except KeyboardInterrupt:
        pass


if __name__ == '__main__':
    main()
