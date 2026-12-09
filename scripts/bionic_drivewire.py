"""A DriveWire server for NitrOS-9's virtual channels, /N1 and on, over
the IP host of bionic_ip: what dwio, scdwv and clock2_dw send, and the
channel commands of NitrOS-9's lib/net.as and inetd:

    tcp connect HOST PORT     then the connection's bytes
    tcp listen PORT [OPTION]  then "TOKEN PORT ADDRESS" for each caller
    tcp join TOKEN            a caller's bytes on this channel
    tcp kill TOKEN            sends a caller away

Each answers a line, "OK ..." or "FAIL ERRNO ...". inetd's listen
options "telnet" (the server talks telnet with the caller) and "banner"
(a line to the caller) are kept; others are taken and ignored.

Two more are this server's own, for UDP:

    udp bind PORT             PORT 0: any
    udp connect HOST PORT     a socket whose default peer is HOST PORT

after which each datagram crosses the channel behind a header of the
peer's address (4 bytes), port (2) and the data's length (2); a board's
datagram to address 0.0.0.0 goes to the default peer.

No virtual disks, printer or named objects: what has no use for a
network. Until the board's DWINIT, which NitrOS-9 sends as dwio
starts, the server only answers polls, with nothing: a line attached
after the boot is quiet until the next.
"""
import struct
import time

OP_NOP, OP_RESET1, OP_RESET2, OP_RESET3 = 0x00, 0xfe, 0xff, 0xf8
OP_DWINIT, OP_TIME, OP_SETTIME = ord('Z'), ord('#'), ord('$')
OP_INIT, OP_TERM = ord('I'), ord('T')
OP_SERINIT, OP_SERTERM = ord('E'), ord('E') | 0x80
OP_SERREAD, OP_SERREADM, OP_SERWRITE = ord('C'), ord('c'), ord('C') | 0x80
OP_SERGETSTAT, OP_SERSETSTAT = ord('D'), ord('D') | 0x80
OP_PRINT, OP_PRINTFLUSH = ord('P'), ord('F')
OP_FASTWRITE = 0x80  # plus the port
DW_VERSION = 4

SS_COMST, SS_OPEN, SS_CLOSE = 0x28, 0x29, 0x2a
OPTCNT = 26  # the path options an SS.ComSt carries
PORTS = 15  # 0 to 14: a SERREAD answer has 4 bits for port + 1

# NitrOS-9's error numbers
E_PNNF, E_CEF, E_UNKSVC, E_HANGUP = 216, 218, 208, 220

IAC, DONT, DO, WONT, WILL, SB, SE = 255, 254, 253, 252, 251, 250, 240
ECHO, SGA = 1, 3
CR, LF = 13, 10


class Telnet:
    """The server's side of telnet, between a caller and a channel."""
    START = bytes([IAC, WILL, ECHO, IAC, WILL, SGA, IAC, DO, SGA])

    def __init__(self):
        self.state = None
        self.cr = False

    def decode(self, data, reply):
        """|data| from the caller without telnet's commands, which
        |reply|(bytes) answers."""
        out = bytearray()
        for c in data:
            if self.state == IAC:
                if c == IAC:
                    out.append(c)
                    self.state = None
                elif c in (DO, DONT, WILL, WONT):
                    self.state = c
                elif c == SB:
                    self.state = SB
                else:
                    self.state = None
            elif self.state in (DO, WILL):
                if self.state == DO and c not in (ECHO, SGA):
                    reply(bytes([IAC, WONT, c]))
                elif self.state == WILL and c != SGA:
                    reply(bytes([IAC, DONT, c]))
                self.state = None
            elif self.state in (DONT, WONT):
                self.state = None
            elif self.state == SB:
                if c == IAC:
                    self.state = SE
            elif self.state == SE:
                self.state = None if c == SE else SB
            elif c == IAC:
                self.state = IAC
            elif self.cr and c in (0, LF):
                self.cr = False
            elif c == LF:  # a client that ends a line with LF alone
                out.append(CR)
            else:
                self.cr = c == CR
                out.append(c)
        return bytes(out)

    @staticmethod
    def encode(data):
        return data.replace(bytes([IAC]), bytes([IAC, IAC]))


class Channel:
    """A virtual channel: commands, then a connection's bytes or
    datagrams."""
    ROOM = 512  # bytes held for the board; TCP's window holds the rest
    # How long after the last byte went the hangup follows: a program
    # quits on the hangup, before reading what the driver still holds.
    HANGUP_DELAY = 1.0

    def __init__(self, server, port):
        self.server, self.port = server, port
        self.state = 'command'
        self.line = bytearray()
        self.rx = bytearray()  # to the board
        self.tx = bytearray()  # from the board, to the connection
        self.conn = self.listener = self.udp = None
        self.telnet = None
        self.peer = None  # a UDP socket's default (address, port)
        self.hangup = False  # a hangup for the board to hear
        self.drained = None  # when the closed connection's last byte went

    def say(self, text):
        self.server.log('N%d< %s' % (self.port, text))
        self.rx += text.encode() + b'\r'

    def close(self, abort=False):
        """Ends what the channel has, with a reset if |abort|."""
        if self.conn:
            self.conn.notify = None
            self.conn.abort() if abort else self.conn.close()
        if self.listener:
            self.listener.close()
            for token, (conn, _, port) in list(self.server.callers.items()):
                if port == self.port:
                    del self.server.callers[token]
                    conn.abort()
        if self.udp:
            self.udp.close()
        self.__init__(self.server, self.port)

    # ------------------------------------------------- from the board
    def write(self, c):
        if self.state in ('command', 'listen'):
            if c == CR:
                text = self.line.decode('latin-1').strip()
                self.line.clear()
                if text:
                    self.server.log('N%d> %s' % (self.port, text))
                    self.command(text.split())
            elif c != LF and len(self.line) < 256:
                self.line.append(c)
        elif self.state in ('connecting', 'data', 'udp'):
            self.tx.append(c)

    def flush(self):
        if self.state == 'data' and self.tx:
            self.conn.send(Telnet.encode(bytes(self.tx)) if self.telnet
                           else bytes(self.tx))
            self.tx.clear()
        while self.state == 'udp' and len(self.tx) >= 8:
            size = struct.unpack('!H', self.tx[6:8])[0]
            if len(self.tx) < 8 + size:
                break
            address = '.'.join(str(b) for b in self.tx[:4])
            port = struct.unpack('!H', self.tx[4:6])[0]
            if address == '0.0.0.0' and self.peer:
                address, port = self.peer
            if address != '0.0.0.0':
                self.udp.sendto(address, port, bytes(self.tx[8:8 + size]))
            del self.tx[:8 + size]

    def command(self, words):
        host = self.server.host
        try:
            if words[:2] == ['tcp', 'connect'] and len(words) == 4 and \
                    self.state == 'command':
                self.state = 'connecting'
                port = int(words[3])
                host.resolve(words[2], lambda address: self.connect(
                    words[2], address, port))
            elif words[:2] == ['tcp', 'listen'] and len(words) >= 3 and \
                    self.state == 'command':
                port = int(words[2])
                self.listener = host.tcp_listen(
                    port, lambda conn: self.call(conn, port, words[3:]))
                self.state = 'listen'
                self.say('OK listening on %d' % port)
            elif words[:2] == ['tcp', 'join'] and len(words) == 3 and \
                    self.state == 'command':
                conn, options, _ = self.server.callers.pop(int(words[2]))
                self.conn, self.state = conn, 'data'
                self.telnet = Telnet() if 'telnet' in options else None
                conn.notify = None
                self.say('OK joined %s' % words[2])
            elif words[:2] == ['tcp', 'kill'] and len(words) == 3:
                conn, _, _ = self.server.callers.pop(int(words[2]))
                conn.close()
                self.say('OK killed %s' % words[2])
            elif words[:2] == ['udp', 'bind'] and len(words) == 3 and \
                    self.state == 'command':
                self.udp = host.udp_bind(int(words[2]), self.datagram)
                self.state = 'udp'
                self.say('OK bound %d' % self.udp.port)
            elif words[:2] == ['udp', 'connect'] and len(words) == 4 and \
                    self.state == 'command':
                self.state = 'connecting'
                port = int(words[3])
                host.resolve(words[2], lambda address: self.connect_udp(
                    words[2], address, port))
            else:
                self.say('FAIL %d unknown command' % E_UNKSVC)
        except KeyError:
            self.say('FAIL %d no such caller' % E_PNNF)
        except ValueError:
            self.state = 'command' if self.state == 'connecting' else \
                self.state
            self.say('FAIL %d bad number' % E_UNKSVC)
        except OSError as e:
            self.say('FAIL %d %s' % (E_CEF, e.strerror))

    def connect(self, name, address, port):
        if self.state != 'connecting':
            return  # the board closed it meanwhile
        if address is None:
            self.state = 'command'
            return self.say('FAIL %d unknown host %s' % (E_PNNF, name))
        self.conn = self.server.host.tcp_connect(address, port,
                                                 self.connected)

    def connected(self, conn):
        if conn is not self.conn or self.state != 'connecting':
            return
        if conn.state == 'CLOSED':
            self.conn, self.state = None, 'command'
            self.say('FAIL %d %s' % (E_HANGUP, conn.error or 'closed'))
        elif conn.state != 'SYN_SENT':
            conn.notify = None
            self.state = 'data'
            self.say('OK connected to %s:%d' % (conn.address,
                                                conn.peer_port))
            self.flush()

    def connect_udp(self, name, address, port):
        if self.state != 'connecting':
            return
        if address is None:
            self.state = 'command'
            return self.say('FAIL %d unknown host %s' % (E_PNNF, name))
        self.udp = self.server.host.udp_bind(0, self.datagram)
        self.peer, self.state = (address, port), 'udp'
        self.say('OK bound %d' % self.udp.port)
        self.flush()

    def call(self, conn, port, options):
        """A caller on our listener."""
        token = self.server.token()
        self.server.callers[token] = (conn, options, self.port)
        if 'telnet' in options:
            conn.send(Telnet.START)
        if 'banner' in options and self.server.banner:
            conn.send(self.server.banner.encode() + b'\r\n')
        self.say('%d %d %s' % (token, port, conn.address))

    def datagram(self, address, port, data):
        if len(self.rx) + 8 + len(data) <= 4 * self.ROOM:
            self.rx += bytes(int(n) for n in address.split('.')) + \
                struct.pack('!HH', port, len(data)) + data

    # --------------------------------------------------- to the board
    def fill(self):
        """Takes from the connection what the board has room for."""
        conn = self.conn
        if self.state != 'data' or conn is None:
            return
        room = self.ROOM - len(self.rx)
        if room > 0 and conn.data:
            data = conn.read(room)
            if self.telnet:
                data = self.telnet.decode(data, conn.send)
            self.rx += data
        if conn.state == 'CLOSED' or (conn.eof and not conn.data):
            now = self.server.host.clock()
            if self.rx:
                self.drained = None
            elif self.drained is None:
                self.drained = now
            elif now - self.drained >= self.HANGUP_DELAY:
                conn.close()
                self.state, self.hangup = 'closed', True
                self.server.log('N%d hung up' % self.port)


class Server:
    def __init__(self, host, banner=None, clock=time.localtime,
                 log=lambda text: None):
        self.host, self.banner, self.clock = host, banner, clock
        self.log = log  # (text) of what the channels do
        self.channels = {}  # port -> Channel
        self.callers = {}  # token -> (conn, listen options, port)
        self.next_token = 1
        self.rx = bytearray()  # what the board sent, not yet a whole op
        self.turn = 0  # the port SERREAD looks at first
        # Until the board's DWINIT, what comes is what a board sent before
        # this server listened: only a poll is answered, with nothing.
        self.synced = False

    def describe(self):
        """Each channel's state, and what it holds each way."""
        text = []
        for port, ch in sorted(self.channels.items()):
            conn = ch.conn
            text.append('N%d %s rx=%d%s' % (
                port, ch.state, len(ch.rx),
                ' %s held=%d window=%d' % (conn.state, len(conn.data),
                                           conn.window()) if conn else ''))
        return ', '.join(text) or 'no channel'

    def token(self):
        token, self.next_token = self.next_token, self.next_token % 9999 + 1
        return token

    def channel(self, port):
        if port not in self.channels:
            self.channels[port] = Channel(self, port)
        return self.channels[port]

    def restart(self):
        """The board started over: every channel and caller goes."""
        for channel in self.channels.values():
            channel.close(abort=True)
        for conn, _, _ in self.callers.values():
            conn.abort()
        self.channels, self.callers = {}, {}

    def reset(self):
        """The line went: the board is heard again from its DWINIT."""
        self.restart()
        self.rx.clear()
        self.synced = False

    @staticmethod
    def size(op, rx):
        """How long the operation at the head of |rx| is, None if not
        yet known, 0 for one this server cannot follow."""
        if op in (OP_NOP, OP_RESET1, OP_RESET2, OP_RESET3, OP_TIME, OP_INIT,
                  OP_TERM, OP_SERREAD, OP_PRINTFLUSH):
            return 1
        if op in (OP_DWINIT, OP_SERINIT, OP_SERTERM, OP_PRINT) or \
                OP_FASTWRITE <= op < OP_FASTWRITE + PORTS:
            return 2
        if op in (OP_SERREADM, OP_SERWRITE, OP_SERGETSTAT):
            return 3
        if op == OP_SERSETSTAT:
            if len(rx) < 3:
                return None
            return 3 + (OPTCNT if rx[2] == SS_COMST else 0)
        if op == OP_SETTIME:
            return 7
        return 0

    def feed(self, data):
        """The board's |data|; what to send it back."""
        self.rx += data
        out = bytearray()
        while self.rx:
            if not self.synced and self.rx[0] != OP_DWINIT:
                if self.rx[0] == OP_SERREAD:
                    out += b'\0\0'  # nothing, so a running board goes on
                del self.rx[0]
                continue
            size = self.size(self.rx[0], self.rx)
            if size == 0:
                del self.rx[0]  # lost: wait for the next op we know
                continue
            if size is None or len(self.rx) < size:
                break
            op, args = self.rx[0], bytes(self.rx[1:size])
            del self.rx[:size]
            out += self.operation(op, args)
        for channel in self.channels.values():
            channel.flush()
        return bytes(out)

    def operation(self, op, args):
        if op in (OP_RESET1, OP_RESET2, OP_RESET3, OP_DWINIT):
            self.log('reset' if op != OP_DWINIT else 'DWINIT')
            self.restart()
            self.synced = True
            return bytes([DW_VERSION]) if op == OP_DWINIT else b''
        if op == OP_TIME:
            t = self.clock()
            return bytes([t.tm_year - 1900, t.tm_mon, t.tm_mday, t.tm_hour,
                          t.tm_min, t.tm_sec])
        if op == OP_SERREAD:
            return self.serread()
        if op == OP_SERREADM:
            channel = self.channel(args[0])
            data = bytes(channel.rx[:args[1]])
            del channel.rx[:args[1]]
            return data + bytes(args[1] - len(data))
        if OP_FASTWRITE <= op < OP_FASTWRITE + PORTS:
            self.channel(op - OP_FASTWRITE).write(args[0])
        elif op == OP_SERWRITE:
            self.channel(args[0]).write(args[1])
        elif op == OP_SERINIT:
            self.log('N%d init' % args[0])
            self.channel(args[0])
        elif op == OP_SERTERM:
            self.log('N%d term' % args[0])
            self.channel(args[0]).close()
        elif op == OP_SERSETSTAT and args[1] in (SS_OPEN, SS_CLOSE):
            self.log('N%d %s' % (args[0], 'open' if args[1] == SS_OPEN
                                 else 'close'))
            self.channel(args[0]).close()
        return b''

    def serread(self):
        """What a SERREAD hears: a byte, how many wait, a hangup or
        nothing, one port after another in turn."""
        ports = sorted(self.channels)
        ports = [p for p in ports if p >= self.turn] + \
            [p for p in ports if p < self.turn]
        for port in ports:
            channel = self.channels[port]
            channel.fill()
            if len(channel.rx) == 1:
                self.turn = port + 1
                return bytes([port + 1, channel.rx.pop(0)])
            if channel.rx:
                self.turn = port + 1
                return bytes([0x10 | (port + 1), min(len(channel.rx), 255)])
            if channel.hangup:
                channel.hangup = False
                self.turn = port + 1
                return bytes([0x10, port])
        return b'\0\0'
