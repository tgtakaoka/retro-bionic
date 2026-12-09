"""An IP host in Python, for a board that has no IP of its own: ICMP
echo, UDP, TCP and a DNS client, on one address. Packets go in through
Host.input and out through Host.take; Host.tick runs the timers, which
Host.deadline tells when.

TCP takes segments in order only, acknowledges each, and sends again
from the oldest unacknowledged byte when its timer runs out: enough for
a network of a few hosts behind one router.
"""
import errno
import random
import socket
import struct
import time

ICMP, TCP, UDP = 1, 6, 17
FIN, SYN, RST, PSH, ACK = 1, 2, 4, 8, 16
EPHEMERAL = 49152  # the first port a socket gets without asking


def checksum(data):
    if len(data) & 1:
        data += b'\0'
    total = sum(struct.unpack('!%dH' % (len(data) // 2), data))
    while total >> 16:
        total = (total & 0xffff) + (total >> 16)
    return ~total & 0xffff


def ip_packet(src, dst, proto, payload, ttl=64, ident=0):
    head = struct.pack('!BBHHHBBH4s4s', 0x45, 0, 20 + len(payload), ident, 0,
                       ttl, proto, 0, socket.inet_aton(src),
                       socket.inet_aton(dst))
    return (head[:10] + struct.pack('!H', checksum(head)) + head[12:] +
            payload)


def pseudo(src, dst, proto, segment):
    """The checksum of |segment| with its pseudo header."""
    return checksum(socket.inet_aton(src) + socket.inet_aton(dst) +
                    struct.pack('!BBH', 0, proto, len(segment)) + segment)


def udp_segment(src, sport, dst, dport, data):
    udp = struct.pack('!HHHH', sport, dport, 8 + len(data), 0) + data
    return udp[:6] + struct.pack('!H', pseudo(src, dst, UDP, udp) or
                                 0xffff) + udp[8:]


def udp_packet(src, sport, dst, dport, data):
    return ip_packet(src, dst, UDP, udp_segment(src, sport, dst, dport, data))


def tcp_segment(src, sport, dst, dport, seq, ack, flags, window, data=b'',
                mss=None):
    options = struct.pack('!BBH', 2, 4, mss) if mss else b''
    tcp = struct.pack('!HHIIBBHHH', sport, dport, seq, ack,
                      (20 + len(options)) << 2, flags, window, 0, 0) + \
        options + data
    return tcp[:16] + struct.pack('!H', pseudo(src, dst, TCP, tcp)) + tcp[18:]


def encode_name(name):
    return b''.join(bytes([len(label)]) + label.encode()
                    for label in name.split('.')) + b'\0'


def skip_name(msg, i):
    """Where the DNS name at |i| of |msg| ends."""
    while i < len(msg):
        n = msg[i]
        if n & 0xc0:
            return i + 2
        if n == 0:
            return i + 1
        i += 1 + n
    raise ValueError('truncated name')


def dns_query(ident, name):
    return struct.pack('!HHHHHH', ident, 0x0100, 1, 0, 0, 0) + \
        encode_name(name.rstrip('.')) + struct.pack('!HH', 1, 1)


def dns_addresses(msg):
    """(ident, [address]) of DNS answer |msg|; no address for an error."""
    ident, flags, qd, an = struct.unpack('!HHHH', msg[:8])
    if not flags & 0x8000 or flags & 15:
        return ident, []
    i = 12
    for _ in range(qd):
        i = skip_name(msg, i) + 4
    addresses = []
    for _ in range(an):
        i = skip_name(msg, i)
        kind, klass, _, size = struct.unpack('!HHIH', msg[i:i + 10])
        i += 10
        if kind == 1 and klass == 1 and size == 4:
            addresses.append(socket.inet_ntoa(msg[i:i + 4]))
        i += size
    return ident, addresses


def dotted(name):
    try:
        return name.count('.') == 3 and socket.inet_aton(name) is not None
    except OSError:
        return False


def after(a, b):
    """Whether sequence number |a| comes after |b|."""
    return a != b and (a - b) & 0xffffffff < 0x80000000


class UdpSocket:
    def __init__(self, host, port, receive):
        self.host, self.port = host, port
        self.receive = receive  # (address, port, data)

    def sendto(self, address, port, data):
        self.host.emit(address, UDP, udp_segment(self.host.address, self.port,
                                                 address, port, data))

    def close(self):
        if self.host.udp.get(self.port) is self:
            del self.host.udp[self.port]


class Listener:
    def __init__(self, host, port, accept):
        self.host, self.port = host, port
        self.accept = accept  # (Tcp) once established

    def close(self):
        if self.host.listeners.get(self.port) is self:
            del self.host.listeners[self.port]


class Tcp:
    """One connection. |notify|(conn) hears of each change: connected,
    data to read, the peer's end, or closed with |error| set if it
    failed."""
    RCVBUF = 4096
    RTO, RTO_MAX, TRIES = 1.0, 16.0, 8
    TIME_WAIT = 4.0

    def __init__(self, host, port, address, peer_port, state, notify=None):
        self.host, self.port = host, port
        self.address, self.peer_port = address, peer_port
        self.state = state
        self.notify = notify
        self.listener = None  # the one it came in through
        self.iss = random.getrandbits(32)
        self.snd_una = self.snd_nxt = self.iss
        self.snd_wnd = 0
        self.rcv_nxt = 0
        self.out = bytearray()  # from snd_una on: sent but unacked, unsent
        self.data = bytearray()  # in order, not yet read
        self.closing = False  # FIN to go after |out|
        self.fin_sent = False
        self.eof = False  # the peer's FIN came
        self.mss = 536
        self.timer = None
        self.rto, self.tries = self.RTO, 0
        self.error = None

    @property
    def key(self):
        return (self.port, self.address, self.peer_port)

    def window(self):
        return self.RCVBUF - len(self.data)

    def segment(self, flags, seq=None, data=b'', mss=None):
        self.host.emit(self.address, TCP, tcp_segment(
            self.host.address, self.port, self.address, self.peer_port,
            self.snd_nxt if seq is None else seq,
            self.rcv_nxt if flags & ACK else 0, flags, self.window(), data,
            mss))

    def tell(self):
        if self.notify:
            self.notify(self)

    def arm(self):
        self.timer = self.host.clock() + self.rto

    # ------------------------------------------------------------ user
    def send(self, data):
        """Queues |data|; False once this end has closed."""
        if self.closing or self.state == 'CLOSED':
            return False
        self.out += data
        self.push()
        return True

    def read(self, size=None):
        before = self.window()
        size = len(self.data) if size is None else size
        data = bytes(self.data[:size])
        del self.data[:size]
        if self.state in ('ESTABLISHED', 'FIN_WAIT_1', 'FIN_WAIT_2') and \
                (before == 0 or before < self.mss <= self.window()):
            self.segment(ACK)  # the window opened
        return data

    def close(self):
        """Sends FIN after what is queued."""
        if self.state in ('SYN_SENT', 'SYN_RCVD'):
            return self.abort()
        if not self.closing:
            self.closing = True
            self.push()

    def abort(self):
        if self.state not in ('CLOSED', 'SYN_SENT', 'TIME_WAIT'):
            self.segment(RST | ACK)
        self.drop(None)

    def unsent(self):
        return len(self.out) - ((self.snd_nxt - self.snd_una) & 0xffffffff)

    # ---------------------------------------------------------- output
    def push(self):
        if self.state not in ('ESTABLISHED', 'CLOSE_WAIT', 'FIN_WAIT_1',
                              'CLOSING', 'LAST_ACK') or self.fin_sent:
            return
        flight = (self.snd_nxt - self.snd_una) & 0xffffffff
        while flight < len(self.out) and flight < self.snd_wnd:
            n = min(self.mss, len(self.out) - flight, self.snd_wnd - flight)
            self.segment(ACK | PSH, data=bytes(self.out[flight:flight + n]))
            self.snd_nxt = (self.snd_nxt + n) & 0xffffffff
            flight += n
        if self.closing and flight == len(self.out):
            self.segment(FIN | ACK)
            self.snd_nxt = (self.snd_nxt + 1) & 0xffffffff
            self.fin_sent = True
            self.state = {'ESTABLISHED': 'FIN_WAIT_1',
                          'CLOSE_WAIT': 'LAST_ACK'}.get(self.state,
                                                        self.state)
        if self.timer is None and (self.snd_nxt != self.snd_una or
                                   self.unsent()):
            self.arm()  # retransmit, or probe a shut window

    def tick(self, now):
        if self.timer is None or now < self.timer:
            return
        self.timer = None
        if self.state == 'TIME_WAIT':
            return self.drop(None)
        if self.snd_nxt == self.snd_una and not self.unsent():
            return
        self.tries += 1
        if self.tries > self.TRIES:
            return self.drop('timed out')
        self.rto = min(self.rto * 2, self.RTO_MAX)
        if self.state == 'SYN_SENT':
            self.segment(SYN, seq=self.iss, mss=self.host.mss)
        elif self.state == 'SYN_RCVD':
            self.segment(SYN | ACK, seq=self.iss, mss=self.host.mss)
        elif self.snd_nxt == self.snd_una:  # shut window: probe it
            self.segment(ACK, data=bytes(self.out[:1]))
            self.snd_nxt = (self.snd_nxt + 1) & 0xffffffff
        else:  # from the oldest byte unacked
            self.snd_nxt, self.fin_sent = self.snd_una, False
            wnd, self.snd_wnd = self.snd_wnd, max(self.snd_wnd, 1)
            self.push()
            self.snd_wnd = wnd
        self.arm()

    def drop(self, error):
        self.state, self.error, self.timer = 'CLOSED', error, None
        if self.host.conns.get(self.key) is self:
            del self.host.conns[self.key]
        self.tell()

    # ----------------------------------------------------------- input
    def input(self, seq, ack, flags, wnd, data, mss):
        if self.state == 'SYN_SENT':
            return self.syn_sent(seq, ack, flags, wnd, mss)
        if self.state == 'TIME_WAIT':
            if flags & FIN:
                self.segment(ACK)
            return
        if flags & RST:
            if seq == self.rcv_nxt:
                self.drop(None if self.state == 'SYN_RCVD' else 'reset')
            return
        if seq != self.rcv_nxt:
            behind = (self.rcv_nxt - seq) & 0xffffffff
            if after(self.rcv_nxt, seq) and behind < len(data):
                data, seq = data[behind:], self.rcv_nxt  # partly old
            else:
                if not flags & SYN or self.state != 'SYN_RCVD':
                    self.segment(ACK)  # old, or ahead: say where we are
                elif flags & SYN:
                    self.segment(SYN | ACK, seq=self.iss, mss=self.host.mss)
                return
        if flags & SYN:
            self.segment(RST, seq=ack if flags & ACK else self.snd_nxt)
            return self.drop('reset')
        if not flags & ACK:
            return
        if self.state == 'SYN_RCVD':
            if ack != (self.iss + 1) & 0xffffffff:
                self.segment(RST, seq=ack)
                return
            self.state, self.snd_una = 'ESTABLISHED', ack
            self.snd_wnd, self.timer, self.rto = wnd, None, self.RTO
            if self.listener:
                self.listener.accept(self)
        elif after(ack, self.snd_nxt):
            self.segment(ACK)
            return
        elif after(ack, self.snd_una):
            acked = (ack - self.snd_una) & 0xffffffff
            fin_acked = self.fin_sent and ack == self.snd_nxt
            del self.out[:acked - fin_acked]
            self.snd_una = ack
            self.tries, self.rto = 0, self.RTO
            self.timer = None
            if fin_acked:
                if self.state == 'FIN_WAIT_1':
                    self.state = 'FIN_WAIT_2'
                elif self.state == 'CLOSING':
                    self.time_wait()
                elif self.state == 'LAST_ACK':
                    return self.drop(None)
        self.snd_wnd = wnd
        self.tries = 0  # the peer is there, if its window is shut
        changed = False
        if data and self.state in ('ESTABLISHED', 'FIN_WAIT_1',
                                   'FIN_WAIT_2'):
            take = data[:max(0, self.window())]
            self.data += take
            self.rcv_nxt = (self.rcv_nxt + len(take)) & 0xffffffff
            changed = True
            if len(take) < len(data):
                flags &= ~FIN  # it comes again after the rest
        if flags & FIN and self.state in ('ESTABLISHED', 'FIN_WAIT_1',
                                          'FIN_WAIT_2'):
            self.rcv_nxt = (self.rcv_nxt + 1) & 0xffffffff
            self.eof = changed = True
            if self.state == 'ESTABLISHED':
                self.state = 'CLOSE_WAIT'
            elif self.state == 'FIN_WAIT_1':
                self.state = 'CLOSING'
            else:
                self.time_wait()
        if changed:
            self.segment(ACK)
        self.push()
        if changed:
            self.tell()

    def syn_sent(self, seq, ack, flags, wnd, mss):
        if flags & ACK and ack != (self.iss + 1) & 0xffffffff:
            if not flags & RST:
                self.segment(RST, seq=ack)
            return
        if flags & RST:
            if flags & ACK:
                self.drop('refused')
            return
        if not flags & SYN:
            return
        self.rcv_nxt = (seq + 1) & 0xffffffff
        self.mss = min(mss or 536, self.host.mss)
        if not flags & ACK:  # both opened at once
            self.state = 'SYN_RCVD'
            self.segment(SYN | ACK, seq=self.iss, mss=self.host.mss)
            return
        self.state = 'ESTABLISHED'
        self.snd_una = self.snd_nxt
        self.snd_wnd, self.timer, self.rto = wnd, None, self.RTO
        self.segment(ACK)
        self.push()
        self.tell()

    def time_wait(self):
        self.state = 'TIME_WAIT'
        self.timer = self.host.clock() + self.TIME_WAIT


class Resolver:
    """Names to addresses through the name server, over UDP."""
    RETRY, TRIES = 2.0, 3

    def __init__(self, host):
        self.host = host
        self.socket = None
        self.queries = {}  # ident -> [name, done, tries, when to retry]

    def resolve(self, name, done):
        """Calls |done|(address or None) once |name| is known."""
        if dotted(name):
            return done(name)
        if self.socket is None:
            self.socket = self.host.udp_bind(0, self.answer)
        ident = random.getrandbits(16)
        while ident in self.queries:
            ident = random.getrandbits(16)
        self.queries[ident] = [name, done, 0, 0.0]
        self.ask(ident)

    def ask(self, ident):
        query = self.queries[ident]
        query[2] += 1
        query[3] = self.host.clock() + self.RETRY
        self.socket.sendto(self.host.nameserver, 53, dns_query(ident,
                                                               query[0]))

    def answer(self, address, port, data):
        if address != self.host.nameserver or port != 53:
            return
        try:
            ident, addresses = dns_addresses(data)
        except (struct.error, ValueError):
            return
        query = self.queries.pop(ident, None)
        if query:
            query[1](addresses[0] if addresses else None)

    def tick(self, now):
        for ident, query in list(self.queries.items()):
            if now >= query[3]:
                if query[2] >= self.TRIES:
                    del self.queries[ident]
                    query[1](None)
                else:
                    self.ask(ident)

    def deadline(self):
        return min((q[3] for q in self.queries.values()), default=None)


class Host:
    def __init__(self, address, nameserver, mtu=1006, clock=time.monotonic):
        self.address, self.nameserver = address, nameserver
        self.mss = mtu - 40
        self.clock = clock
        self.out = []  # IP packets to the network
        self.udp = {}  # port -> UdpSocket
        self.listeners = {}  # port -> Listener
        self.conns = {}  # (port, address, peer port) -> Tcp
        self.ident = random.getrandbits(16)
        self.next_port = EPHEMERAL + random.randrange(1024)
        self.resolver = Resolver(self)

    def emit(self, address, proto, payload):
        self.ident = (self.ident + 1) & 0xffff
        self.out.append(ip_packet(self.address, address, proto, payload,
                                  ident=self.ident))

    def take(self):
        """The packets to send, run timers first."""
        self.tick()
        out, self.out = self.out, []
        return out

    def tick(self):
        now = self.clock()
        for conn in list(self.conns.values()):
            conn.tick(now)
        self.resolver.tick(now)

    def deadline(self):
        if self.out:
            return self.clock()
        times = [c.timer for c in self.conns.values() if c.timer is not None]
        times.append(self.resolver.deadline())
        return min((t for t in times if t is not None), default=None)

    def free_port(self):
        used = set(self.udp) | set(self.listeners) | \
            {key[0] for key in self.conns}
        for _ in range(65536 - EPHEMERAL):
            port = self.next_port
            self.next_port = EPHEMERAL + (port + 1 - EPHEMERAL) % \
                (65536 - EPHEMERAL)
            if port not in used:
                return port
        raise OSError(errno.EADDRINUSE, 'no free port')

    # ------------------------------------------------------------ user
    def udp_bind(self, port, receive):
        port = port or self.free_port()
        if port in self.udp:
            raise OSError(errno.EADDRINUSE, 'port %d in use' % port)
        self.udp[port] = UdpSocket(self, port, receive)
        return self.udp[port]

    def tcp_listen(self, port, accept):
        if port in self.listeners:
            raise OSError(errno.EADDRINUSE, 'port %d in use' % port)
        self.listeners[port] = Listener(self, port, accept)
        return self.listeners[port]

    def tcp_connect(self, address, port, notify):
        conn = Tcp(self, self.free_port(), address, port, 'SYN_SENT', notify)
        self.conns[conn.key] = conn
        conn.segment(SYN, seq=conn.iss, mss=self.mss)
        conn.snd_nxt = (conn.iss + 1) & 0xffffffff
        conn.arm()
        return conn

    def resolve(self, name, done):
        self.resolver.resolve(name, done)

    # ----------------------------------------------------------- input
    def input(self, packet):
        if len(packet) < 20 or packet[0] >> 4 != 4:
            return
        hl = (packet[0] & 15) * 4
        total = struct.unpack('!H', packet[2:4])[0]
        if hl < 20 or not hl <= total <= len(packet) or \
                checksum(packet[:hl]):
            return
        if struct.unpack('!H', packet[6:8])[0] & 0x3fff:
            return  # a fragment
        if packet[16:20] != socket.inet_aton(self.address):
            return
        packet = packet[:total]
        source, payload = socket.inet_ntoa(packet[12:16]), packet[hl:]
        if packet[9] == ICMP:
            self.icmp_input(source, payload)
        elif packet[9] == UDP:
            self.udp_input(source, payload, packet)
        elif packet[9] == TCP:
            self.tcp_input(source, payload)
        else:
            self.unreachable(packet, 2)

    def unreachable(self, packet, code):
        hl = (packet[0] & 15) * 4
        icmp = struct.pack('!BBHI', 3, code, 0, 0) + packet[:hl + 8]
        icmp = icmp[:2] + struct.pack('!H', checksum(icmp)) + icmp[4:]
        self.emit(socket.inet_ntoa(packet[12:16]), ICMP, icmp)

    def icmp_input(self, source, icmp):
        if len(icmp) < 8 or checksum(icmp):
            return
        if icmp[0] == 8:  # echo request
            reply = b'\0\0\0\0' + icmp[4:]
            self.emit(source, ICMP, reply[:2] + struct.pack(
                '!H', checksum(reply)) + reply[4:])
        elif icmp[0] == 3 and len(icmp) >= 36:  # about a SYN of ours?
            inner = icmp[8:]
            ihl = (inner[0] & 15) * 4
            if inner[9] == TCP and len(inner) >= ihl + 4:
                sport, dport = struct.unpack('!HH', inner[ihl:ihl + 4])
                conn = self.conns.get((sport, socket.inet_ntoa(inner[16:20]),
                                       dport))
                if conn and conn.state == 'SYN_SENT':
                    conn.drop('unreachable')

    def udp_input(self, source, udp, packet):
        if len(udp) < 8:
            return
        sport, dport, size, sum_ = struct.unpack('!HHHH', udp[:8])
        if not 8 <= size <= len(udp):
            return
        udp = udp[:size]
        if sum_ and pseudo(source, self.address, UDP, udp):
            return
        sock = self.udp.get(dport)
        if sock is None:
            return self.unreachable(packet, 3)
        sock.receive(source, sport, udp[8:])

    def tcp_input(self, source, tcp):
        if len(tcp) < 20 or pseudo(source, self.address, TCP, tcp):
            return
        sport, dport, seq, ack, off, flags, wnd = struct.unpack(
            '!HHIIBBH', tcp[:16])
        doff = (off >> 4) * 4
        if not 20 <= doff <= len(tcp):
            return
        mss, i = None, 20
        while i < doff and tcp[i]:
            if tcp[i] == 1:
                i += 1
                continue
            if i + 1 >= doff or tcp[i + 1] < 2:
                break
            if tcp[i] == 2 and tcp[i + 1] == 4 and i + 4 <= doff:
                mss = struct.unpack('!H', tcp[i + 2:i + 4])[0]
            i += tcp[i + 1]
        data = tcp[doff:]
        conn = self.conns.get((dport, source, sport))
        if conn:
            return conn.input(seq, ack, flags, wnd, data, mss)
        if flags & RST:
            return
        listener = self.listeners.get(dport)
        if listener and flags & (SYN | ACK) == SYN:
            conn = Tcp(self, dport, source, sport, 'SYN_RCVD')
            conn.listener = listener
            conn.rcv_nxt = (seq + 1) & 0xffffffff
            conn.mss = min(mss or 536, self.mss)
            self.conns[conn.key] = conn
            conn.segment(SYN | ACK, seq=conn.iss, mss=self.mss)
            conn.snd_nxt = (conn.iss + 1) & 0xffffffff
            conn.arm()
            return
        length = len(data) + bool(flags & SYN) + bool(flags & FIN)
        if flags & ACK:
            segment = tcp_segment(self.address, dport, source, sport, ack, 0,
                                  RST, 0)
        else:
            segment = tcp_segment(self.address, dport, source, sport, 0,
                                  (seq + length) & 0xffffffff, RST | ACK, 0)
        self.emit(source, TCP, segment)
