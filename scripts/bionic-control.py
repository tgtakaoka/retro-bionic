#!/usr/bin/env python3
"""Bench tool for the Bionic debugger board -- any target.

Purely a board controller: sends bytes, reads bytes, manages recovery and
timing. Nothing here decodes what comes back -- that's a target's own
debugger/<target>/tools/ job (e.g. decode_capture.py for Z280) -- and
nothing here knows about any other piece of bench equipment -- that's
logic-analyzer.py's job.

Subcommands
  flash            build and program the Teensy on BIONIC_PORT only (a
                   /dev/serial/by-id path picks the bench), retrying
  reset [cmd...]   the default: turn verbose on, then send the commands,
                   default R; print the captured text
  send CMDS        send raw command characters, print the reply
  full             same as reset
  upload F [cmd..] R, then inject an Intel HEX / S-record file with the U
                   command, then optionally send more commands in the same
                   session
  run [cap [n]]    send G and wait for the run to finish; waits as long as
                   it keeps producing output, so a target that needs tens of
                   minutes is fine.  An optional cap in seconds bounds it;
                   without one, only a stall (BIONIC_STALL, default 45s of
                   silence) ends the wait early.  `n` stops after n completed
                   iterations -- the blank line a redrawing sample prints
                   between them -- and reports the time each one took, which
                   is the honest way to compare a slow target with a fast
                   one
  sd put LOCAL REMOTE
                   write a file to the SD card through the Y command (YMODEM,
                   with lrzsz's sb), then check it by its CRCs
  sd sync LOCAL REMOTE
                   likewise, but send only the 4 KB chunks whose CRC differs
                   from the card's: the cheap way to refresh a disk image
  sd get REMOTE LOCAL
                   read a file back from the SD card (rb)
  sd rm REMOTE     delete a file on the SD card
  abort            abort a running CPU (any byte on the halt port)
  probe            report whether the board is at its prompt, and as what
  recover          bring a stuck board back to its prompt

Every board operation has a hard deadline and every one of them ends by
classifying the board (see `state`), so a run that never comes back is
reported as a failure instead of hanging the caller.

reset, send, upload and run write the full text to $BIONIC_OUT for a
follow-up look without re-running the board.

Environment (defaults in brackets)
  BIONIC_BENCH      bench to drive [the one the session holds, else the
                    only one on USB]
  BIONIC_PORT       console serial port [the bench's, else /dev/ttyACM0]
  BIONIC_HALT_PORT  halt-switch serial port [the bench's, else
                    /dev/ttyACM1]
  BIONIC_ENV        PlatformIO environment for flash [teensy41]
  BIONIC_FIRMWARE   name of the flashed firmware, a feature name [the
                    branch]; flash refuses a detached checkout without it
  BIONIC_PROJ       repository to build [the one holding this script]
  BIONIC_RUN_DIR    scratch directory [/tmp/bionic-bench]
  BIONIC_OUT        full text of the last session
                    [$BIONIC_RUN_DIR/last-BENCH.txt, or last.txt]
  BIONIC_LOCK       board lock file [$BIONIC_RUN_DIR/board-BENCH.lock, or
                    board.lock]
  BIONIC_LOCK_WAIT  seconds to wait for a held lock [0]
  BIONIC_STALL      seconds of silence before a run counts as stuck [45]
"""
import fcntl
import os
import re
import select
import shutil
import socket
import subprocess
import sys
import time
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bionic_benches as bench  # noqa: E402

# Which bench: BIONIC_BENCH names one (`scripts/bionic-bench.py status`), else
# the one this session holds, else the only one on USB. The USB serials used
# here are the console (if00) and the halt port (if02); BIONIC_PORT and
# BIONIC_HALT_PORT override them.
BENCH = os.environ.get('BIONIC_BENCH')
if BENCH is None and 'BIONIC_PORT' not in os.environ:
    BENCH = bench.chosen()
_ports = bench.ports(BENCH) if BENCH else None
PORT = os.environ.get('BIONIC_PORT', _ports[0] if _ports else '/dev/ttyACM0')
# The second USB serial is the halt switch: main.cpp's serialEventUSB1()
# fires Pins::isrHaltSwitch() on any byte, which loop() checks each step.
# It is the only way out of a run that does not come back on its own.
HALT_PORT = os.environ.get('BIONIC_HALT_PORT',
                           _ports[1] if _ports else '/dev/ttyACM1')
# The repository this script lives in, so a worktree needs no edit here.
PROJ = os.environ.get(
    'BIONIC_PROJ', os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ENV = os.environ.get('BIONIC_ENV', 'teensy41')
# Its own subdirectory, not loose files directly under /tmp: isolated from
# unrelated cleanup there, and `rm -rf` on this one directory is the whole
# cleanup.
RUN_DIR = os.environ.get('BIONIC_RUN_DIR', '/tmp/bionic-bench')
os.makedirs(RUN_DIR, exist_ok=True)
OUT = os.environ.get('BIONIC_OUT', os.path.join(
        RUN_DIR, 'last-%s.txt' % BENCH if BENCH else 'last.txt'))
# Commands are logged under this name; the watcher's own queries are not.
LOG_AS = BENCH
# One per bench: two benches run side by side.
LOCK = os.environ.get('BIONIC_LOCK', os.path.join(
        RUN_DIR, 'board-%s.lock' % BENCH if BENCH else 'board.lock'))
# A run is judged by progress, not by elapsed time: STALL is how long the
# console may stay silent before a run counts as stuck.  It has to exceed the
# gap between two lines of output on the slowest target, not the fastest.
STALL = float(os.environ.get('BIONIC_STALL', '45'))

# The CLI prompt, with the newline that precedes it.  All three parts matter:
# a sample's own output can end in '>' -- arith prints comparisons like
# '30 > -48' -- and a read can split immediately after either the '>' or the
# space that follows it, so only the preceding newline tells the prompt apart
# from a line still being written.
PROMPT = b'\n> '
# group(2) is the CPU actually detected at runtime, when it differs
# from the identity EEPROM's own name (e.g. a CDP1802 board fitted
# with a CDP1804A); group(1) is that stored identity otherwise.
BANNER = re.compile(r'\* Bionic(\S*)(?: \(CPU: (\S+)\))? \* (\S+)')


# ------------------------------------------------------------------ lock
_lockfd = None


def acquire(timeout=0.0, path=None):
    """Take the board lock, so only one test drives the hardware at a time.

    This is a physical device, not a service: two sessions talking to it
    interleave their commands and produce results that look like flaky
    hardware.  The lock is an flock, so it is released even if the holder
    is killed, and it is re-entrant within one process.
    """
    global _lockfd
    if _lockfd is not None:
        return True
    path = path or LOCK
    fd = os.open(path, os.O_CREAT | os.O_RDWR, 0o666)
    end = time.time() + timeout
    while True:
        try:
            fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            if time.time() >= end:
                try:
                    held = os.pread(fd, 32, 0).decode().strip() or '?'
                except OSError:
                    held = '?'
                os.close(fd)
                sys.exit('board is in use by pid %s (%s)' % (held, path))
            time.sleep(0.2)
            continue
        os.ftruncate(fd, 0)
        os.pwrite(fd, b'%d\n' % os.getpid(), 0)
        _lockfd = fd
        return True


def release():
    global _lockfd
    if _lockfd is not None:
        fcntl.flock(_lockfd, fcntl.LOCK_UN)
        os.close(_lockfd)
        _lockfd = None
    unserve()


# ---------------------------------------------------------------- serial
# stty's option naming the device: GNU's -F, BSD's -f.
STTY_DEV = '-f' if sys.platform == 'darwin' else '-F'


def console():
    """PORT, looked up afresh for a picked bench: on macOS its path may
    change as the Teensy comes and goes."""
    if BENCH and 'BIONIC_PORT' not in os.environ:
        return bench.port(BENCH, bench.CONSOLE) or PORT
    return PORT


def halt_port():
    """HALT_PORT, looked up afresh as console()."""
    if BENCH and 'BIONIC_HALT_PORT' not in os.environ:
        return bench.port(BENCH, bench.HALT) or HALT_PORT
    return HALT_PORT


def usable():
    """Exit unless this session may use the bench: one is picked, and no
    other session holds it."""
    if BENCH or 'BIONIC_PORT' not in os.environ:
        bench.usable(BENCH)


def _open(timeout=20, port=None, name=None, query=False):
    """The console of this bench, or of bench `name` on `port`; `query` is the
    watcher's look at who is seated, which a bench's holder allows."""
    if not query:
        usable()
    acquire(float(os.environ.get('BIONIC_LOCK_WAIT', '0')),
            os.path.join(RUN_DIR, 'board-%s.lock' % name) if name else None)
    end = time.time() + timeout
    while time.time() < end:
        path = port or console()
        try:
            fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
            os.system('stty %s %s raw -echo' % (STTY_DEV, path))
            return fd
        except (OSError, TypeError):
            time.sleep(0.5)
    sys.exit('%s never appeared' % (port or console() or BENCH))


def pc_from(buf, name=None):
    """The PC value out of a register dump, decoded if `buf` is bytes.
    `name` is the dump's own label for it when that is not "PC", e.g.
    F8's "P0" or the MN1610's "IC" (regress.toml's [reset] program_counter).

    The *last* match wins when there is more than one -- the most recent
    register dump in the text, not the first. None if there is none.
    Matched anywhere, not just at a line's start: a halt landed
    mid-output leaves the dump appended straight onto a partial line,
    with no newline before "PC=" at all. A bank before the address, as
    in the W65C816's native "K:PC=00:11E2", is joined on: "0011E2".
    Underscores standing for digits above the board's address lines, as
    in the MC68000 family's "PC=__001000", are dropped.
    """
    text = buf.decode('ascii', 'replace').replace('\r', '') if isinstance(buf, bytes) else buf
    label = re.escape(name) if name else 'PC'
    matches = re.findall(r'(?:%s)=_*((?:[0-9A-Fa-f]+:)?[0-9A-Fa-f]+)' % label, text)
    return matches[-1].replace(':', '') if matches else None


def drives_of(listing):
    """The drive names in O's listing: `  NAME FORMAT PATH...` per mounted
    drive, then a `  cache ...` line; `  no disk mounted` when none is.
    test/scripts/test_bionic_control.py pins it."""
    names = []
    for line in listing.split('\n'):
        f = line.split()
        if line.startswith('  ') and len(f) >= 3 and f[0] != 'cache' \
                and line.strip() != 'no disk mounted':
            names.append(f[0])
    return names


def at_prompt(buf):
    """True if `buf` ends at the CLI prompt rather than merely containing it."""
    return buf.replace(b'\r', b'').endswith(PROMPT)


# A sample that redraws in a loop separates its iterations with a blank line.
# Counting those is how a run that never ends on its own is both timed and
# brought to a stop after a known amount of work.
FRAME = b'\n\r\n'


def write_all(fd, data):
    """Write all of `data`, waiting out a full kernel output queue.

    The port is O_NONBLOCK, so os.write() may take only part of a
    line or refuse it outright (EAGAIN) once the queue fills -- an
    upload long enough to outrun the board's echo hits both.
    """
    while data:
        try:
            n = os.write(fd, data)
        except BlockingIOError:
            select.select([], [fd], [], 1.0)
            continue
        data = data[n:]


# Peekers (`scripts/bionic-bench.py peek NAME`) of what this process reads
# from its bench, served on bench.peek_address().
_peek = {'server': None, 'clients': []}


def serve(address):
    """A listening socket on `address`, taking over a socket file a
    process that died left behind; None if another process serves it."""
    server = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    try:
        server.bind(address)
    except OSError:
        if address.startswith('\0'):
            server.close()
            return None
        probe = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        try:
            probe.connect(address)
            probe.close()
            server.close()
            return None
        except ConnectionRefusedError:
            probe.close()
            os.unlink(address)
            server.bind(address)
    return server


def unserve():
    """Stop serving peekers, so the next process on the bench can."""
    for c in _peek['clients']:
        c.close()
    if _peek['server']:
        _peek['server'].close()
        if bench.MACOS:
            os.unlink(bench.peek_address(LOG_AS))
    _peek.update(server=None, clients=[])


def mirror(data):
    """Pass console output on to any peeker of this bench."""
    if not LOG_AS or not data:
        return
    if _peek['server'] is None:
        server = serve(bench.peek_address(LOG_AS))
        if server is None:   # another process drives it; no peeking here
            _peek['server'] = False
            return
        server.listen(4)
        server.setblocking(False)
        _peek['server'] = server
    if not _peek['server']:
        return
    try:
        while True:
            _peek['clients'].append(_peek['server'].accept()[0])
    except BlockingIOError:
        pass
    for c in list(_peek['clients']):
        try:
            c.send(data, socket.MSG_DONTWAIT)
        except OSError:   # gone, or too slow to keep up
            c.close()
            _peek['clients'].remove(c)


def note(data=b'', text=None):
    """Log a command sent to this bench, or `text`, in the bench's
    bench-events.log: what each session did to it, next to what it reported."""
    if not LOG_AS:
        return
    if text is None:
        text = '> ' + ''.join(
                c if ' ' <= c <= '~' else '\\r' if c == '\r' else
                '^%c' % (ord(c) + 64) if ord(c) < 32 else '\\x%02x' % ord(c)
                for c in data.decode('latin-1'))
    bench.say(LOG_AS, text)


def abort():
    """Stop a running CPU. Harmless when it is not running."""
    usable()
    note(text='abort')
    acquire(float(os.environ.get('BIONIC_LOCK_WAIT', '0')))
    path = halt_port()
    try:
        fd = os.open(path, os.O_WRONLY | os.O_NOCTTY | os.O_NONBLOCK)
    except (OSError, TypeError) as e:
        print('halt port %s: %s' % (path, e))
        return False
    os.write(fd, b'x')
    os.close(fd)
    return True


def parse_devices(txt):
    """{name: (addr, vector)} from an I listing: `NAME  DESC  at ADDR`, then
    for the enabled device `  #IRQ: v` (MC6850), `  INT: Rx=v Tx=w`
    (i8251) or `  INT: v NMI` (NPX), in the target's radix; vector is "v",
    or "v w" when the two differ, as I takes them."""
    found, last = {}, None
    for line in txt.replace('\r', '').split('\n'):
        m = re.match(r'(\S+) .* at ([0-9A-Fa-f]+)', line)
        if m:
            last = m.group(1).upper()
            found[last] = (m.group(2), None)
            continue
        m = re.match(r'\s+(?:#IRQ:|INT:(?: Rx=)?)\s*([0-9A-Fa-f]+)(?: Tx=([0-9A-Fa-f]+))?',
                     line)
        if m and last:
            rx, tx = m.group(1), m.group(2)
            vector = rx if tx is None or int(tx, 16) == int(rx, 16) else '%s %s' % (rx, tx)
            found[last] = (found[last][0], vector)
    return found


def upload_size(path):
    """The byte count U reports for |path|: the data of every S1-S3 record,
    and the count field of every Intel HEX record."""
    size = 0
    for line in open(path):
        line = line.strip()
        if line[:2] in ('S1', 'S2', 'S3'):
            size += int(line[2:4], 16) - (int(line[1]) + 2)
        elif line[:1] == ':':
            size += int(line[1:3], 16)
    return size


# What the debugger prints for a record whose length or checksum is wrong.
BAD_RECORD = '?bad record'
UPLOAD_TRIES = 3

# Y's CRCs cover SD_CHUNK bytes each. A sync sends at most SD_RUN bytes in
# one YMODEM session, and bridges a gap of up to SD_GAP unchanged chunks
# rather than start another: a session costs about a second of lrzsz's
# and the board's waits, a chunk a hundredth of that.
SD_CHUNK = 0x1000
SD_RUN = 0x100000
SD_GAP = 32
# What Y prints before a session, and lrzsz's own timeout on a dead line.
SD_READY = 'the file now'
SD_IDLE = 120.0


def chunk_crcs(data):
    return [zlib.crc32(data[at:at + SD_CHUNK])
            for at in range(0, len(data), SD_CHUNK)]


def differing(crcs, want):
    """The chunks of `want` that `crcs` lacks or has differently."""
    return [i for i, crc in enumerate(want)
            if i >= len(crcs) or crcs[i] != crc]


def runs(chunks):
    """`chunks`, sorted, as (first, count) runs, each of at most SD_RUN
    bytes, a gap of up to SD_GAP chunks bridged."""
    out = []
    for i in chunks:
        if out and i - (out[-1][0] + out[-1][1]) <= SD_GAP and \
                (i + 1 - out[-1][0]) * SD_CHUNK <= SD_RUN:
            out[-1][1] = i + 1 - out[-1][0]
        else:
            out.append([i, 1])
    return out


class Board:
    """One open board session: the serial fd, and the target name once
    identify()/recover() has found it (None until then)."""

    def __init__(self, fd, who=None):
        self.fd = fd
        self.who = who
        self.board = None   # the banner's board name, from identify()

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()
        return False

    def close(self):
        os.close(self.fd)

    def _drain(self, secs, idle=2.0):
        """Read until `idle` seconds of quiet, or `secs` in total -- never longer.

        The total is a hard deadline on purpose: a failed run emits nothing at
        all while the CPU cycles refresh forever, so an idle-only wait would
        block for the whole budget on every later command.

        Quiet counts from the call itself, not from the first byte, so an
        already-settled board satisfies `idle` right away. A reply ending at
        the prompt is complete once a moment passes with nothing after it.
        """
        buf, last, end = b'', time.time(), time.time() + secs
        while time.time() < end:
            prompt = at_prompt(buf)
            r, _, _ = select.select([self.fd], [], [], 0.02 if prompt else 0.1)
            if r:
                try:
                    d = self._read()
                    if d:
                        buf += d
                        last = time.time()
                except BlockingIOError:
                    pass
            elif prompt or time.time() - last > idle:
                break
        return buf

    def send(self, data=b'', wait=8.0, idle=0.8, delay=0.0):
        """Write `data` (bytes or str) if any, pause `delay` seconds, then
        drain the reply.

        `delay` covers two shapes: with no `data`, "give an abort a moment,
        then read whatever settles out"; with `data`, pacing a single
        keystroke before checking for a reply.
        """
        if data:
            data = data if isinstance(data, bytes) else data.encode()
            note(data)
            self._write(data)
        if delay:
            time.sleep(delay)
        return self._drain(wait, idle)

    def run_beside(self, argv, timeout=None, **kw):
        """Run `argv` and keep reading the board until it ends, so that
        peekers see the output live. `kw` goes to subprocess.Popen, which must
        not be given pipes. Returns (exit status, text read); kills the program
        and raises subprocess.TimeoutExpired after `timeout` seconds.
        """
        buf = b''
        end = None if timeout is None else time.time() + timeout
        p = subprocess.Popen(argv, **kw)
        try:
            while p.poll() is None:
                if end is not None and time.time() > end:
                    raise subprocess.TimeoutExpired(argv, timeout)
                r, _, _ = select.select([self.fd], [], [], 0.05)
                if r:
                    try:
                        buf += self._read()
                    except BlockingIOError:
                        pass
        finally:
            if p.poll() is None:
                p.kill()
                p.wait()
        return p.returncode, buf.decode('ascii', 'replace')

    def wait_run(self, cap=0.0, stall=None, frames=0, lines=0, progress=30.0, out=sys.stderr,
                 log=None):
        """Wait out a run that may take a second or half an hour.

        `mandelbrot` finishes in a moment on a fast target and takes minutes, or
        tens of minutes, on a slow one -- while a *stuck* run produces nothing at
        all.  So the two are separated by progress rather than by a deadline: keep
        waiting as long as bytes keep arriving, and only call it stalled after
        `stall` seconds of silence with no prompt.

        Returns (how, text, marks) where marks holds the elapsed time of each
        completed iteration, and how is one of:
          'prompt'   the run ended and the CLI came back
          'frames'   the requested number of iterations completed
          'lines'    `lines` output lines arrived -- a lighter halt trigger than a
                     full frame, for a slow target where even one frame is minutes:
                     enough output to trust the CPU is drawing correctly, without
                     paying for the whole run
          'stalled'  silent for `stall` seconds and no prompt -- stuck
          'running'  still producing output when `cap` expired; for a sample that
                     loops until stopped this is the healthy outcome, not a failure

        `cap` of 0 means no overall limit: wait as long as it keeps working.
        `log`, a list, collects each chunk read as (time, text).
        """
        if stall is None:
            stall = STALL
        buf = b''
        marks = []
        t0 = last = time.time()
        said = t0
        seen = 0
        while True:
            r, _, _ = select.select([self.fd], [], [], 0.2)
            now = time.time()
            if r:
                try:
                    d = self._read()
                except BlockingIOError:
                    d = b''
                if d:
                    buf += d
                    last = now
                    if log is not None:
                        log.append((now, d.decode('ascii', 'replace')))
                    # Count iteration boundaries as they arrive, so a slow target
                    # is timed per iteration rather than only in total.
                    n = buf.count(FRAME)
                    while seen < n:
                        seen += 1
                        marks.append(now - t0)
                        if out is not None:
                            print('  iteration %d at %.1fs' % (seen, marks[-1]),
                                  file=out)
                            out.flush()
                            said = now
                    if at_prompt(buf):
                        return 'prompt', buf, marks
                    if lines and buf.count(b'\n') >= lines:
                        return 'lines', buf, marks
                    if frames and seen >= frames:
                        return 'frames', buf, marks
            if now - said >= progress and out is not None:
                print('  ... %.0fs, %d bytes' % (now - t0, len(buf)), file=out)
                out.flush()
                said = now
            if now - last >= stall:
                return 'stalled', buf, marks
            if cap and now - t0 >= cap:
                return 'running', buf, marks

    def go(self, cmd=b'G\r', **kw):
        """`cmd` (default G, unlimited backtrace), then wait_run(**kw) --
        the pairing every run-and-wait case makes; `cmd` overrides for a
        one-shot command like `g<addr>\r` that also starts a run. G takes
        an optional line-limit field, so it needs the trailing \r to
        submit an empty one and actually start running."""
        note(cmd)
        self._write(cmd)
        return self.wait_run(**kw)

    def abort(self):
        """Stop a running CPU via the halt port. Harmless when not running."""
        return abort()

    # ------------------------------------------------------------ board state
    def identify(self, budget=6.0):
        """Return the target name if the CLI is at its prompt, else None.

        `?` is the right probe: it prints the banner straight from the CLI and
        never touches the CPU, so it answers even when a run has gone wrong.
        Both halves matter. The console must fall silent first, because a
        running sample keeps emitting and its output can contain anything; and
        the reply must *end* at the prompt, because output still draining from
        an earlier run satisfies a substring match on its own while only a CLI
        actually waiting for input prints `> ` last.
        """
        left = self._drain(2.0, 0.4)                # discard what is still coming
        if left and not at_prompt(left) and self._drain(1.2, 1.2) != b'':
            return None                             # still emitting: not a prompt
        os.write(self.fd, b'?')
        reply = self._drain(budget, 0.8)
        if not at_prompt(reply):
            return None
        m = BANNER.search(reply.decode('ascii', 'replace'))
        if not m:
            return None
        self.board = m.group(1)
        return m.group(2) or m.group(1) or 'unknown'

    def state(self):
        """Classify the board: 'prompt', 'running' or 'wedged'.

        The three need different handling and look alike from a distance, so
        name them rather than reporting a bare failure:

          prompt   the CLI answered `?` -- ready for the next command
          running  the console is emitting, so the firmware is alive and it is
                   the CPU that has not come back; the halt port will stop it
          wedged   silent and no prompt: the firmware itself is stuck in an
                   unbounded wait, and only a reflash clears that
        """
        if self.identify() is not None:
            how = 'prompt'
        else:
            how = 'running' if self._drain(1.5, 1.5) != b'' else 'wedged'
        note(text='state %s' % how)
        return how

    def recover(self, tries=3):
        """Work the ladder back to the prompt. Returns the target name or None.

        Ctrl-C cancels a half-finished CLI prompt, NUL is what the samples
        exit on, and the halt port stops a run that ignores both. Reflashing
        is deliberately *not* in here: it is the last resort, and the caller
        should decide to spend it.
        """
        for _ in range(tries):
            self._write(b'\x03')                        # cancel a CLI prompt
            self._drain(2.0, 0.5)
            os.write(self.fd, b'\x00')                  # the samples exit on NUL
            self._drain(2.0, 0.6)
            who = self.identify()
            if who is not None:
                return who
            abort()
            time.sleep(0.8)
            self._drain(4.0, 0.8)
            who = self.identify()
            if who is not None:
                return who
        return None

    @classmethod
    def open(cls, budget=8.0):
        """Open the console and return a Board, recovering if need be."""
        fd = _open()
        time.sleep(1.0)
        board = cls(fd)
        who = board.identify(budget)
        if who is None:
            who = board.recover()
        if who is None:
            board.close()
            sys.exit('board will not return to its prompt -- reflash needed')
        board.who = who
        return board

    def list_breaks(self):
        """The breakpoint list, with the 'clear?' prompt cancelled."""
        txt = self.send(b'b', wait=6.0, idle=0.8).decode('ascii', 'replace').replace('\r', '')
        if 'clear?' in txt:
            txt += self.send(b'\x03', wait=4.0, idle=0.6).decode(  # cancel: an empty line clears index 0
                    'ascii', 'replace')
        return txt

    def clear_breaks(self, tries=6):
        for _ in range(tries):
            txt = self.send(b'b', wait=6.0, idle=0.8).decode('ascii', 'replace')
            if 'clear?' not in txt:
                return True
            # The listing numbers breakpoints from 1: clear the first.
            m = re.search(r'^(\d+) ', txt.replace('\r', ''), re.M)
            self.send((m.group(1) if m else '').encode() + b'\r', wait=4.0, idle=0.6)
        return False

    def set_break(self, addr):
        return self.send(b'B' + addr.encode() + b'\r', wait=6.0, idle=0.8).decode(
                'ascii', 'replace').replace('\r', '')

    def devices(self):
        """{name: (addr, vector)} from I's listing, the prompt cancelled;
        vector is None for a device that lists none (one not enabled)."""
        txt = self.send(b'I', wait=4.0, idle=0.5).decode('ascii', 'replace')
        self.send(b'\x03', wait=4.0, idle=0.5)
        return parse_devices(txt.split('which?')[0])

    def place_io(self, name, addr, vector=None):
        """I name addr [vector]; returns the devices before and after."""
        cmd = 'I%s %s' % (name, addr) + (' %s' % vector if vector else '')
        txt = self.send(cmd.encode() + b'\r', wait=4.0, idle=0.5,
                        delay=0.3).decode('ascii', 'replace')
        # I lists the devices before and after.
        lists = txt.split('which?')
        return (parse_devices(lists[0]),
                parse_devices(lists[1]) if len(lists) > 1 else {})

    def _write(self, data):
        write_all(self.fd, data)

    def _read(self):
        d = os.read(self.fd, 65536)
        mirror(d)
        return d

    # ---------------------------------------------------------------- session
    def upload_file(self, path):
        """Inject one HEX/S-record file through the debugger's U command.

        U loops reading records until the line editor is cancelled, and the
        cancel key is Ctrl-C -- not ESC, which it simply ignores, so a session
        that sends the wrong one is left stuck in the loop and every later
        command is eaten as a malformed record.
        """
        # The debugger rejects a record whose length or checksum does
        # not add up; upload again rather than run what got through. A
        # record lost whole shows only in the byte count.
        want = upload_size(path)
        for _ in range(UPLOAD_TRIES):
            sent, text = self._upload_once(path)
            got = re.findall(r'(\d+) bytes uploaded', text)
            if BAD_RECORD not in text and got and int(got[-1]) == want:
                return sent, text
            note(text='upload %s: a record arrived damaged or not at all; again' % os.path.relpath(path, PROJ))
        raise RuntimeError('upload %s: damaged or lost records %d times running' % (path, UPLOAD_TRIES))

    def _upload_once(self, path):
        note(text='upload %s' % os.path.relpath(path, PROJ))
        self._write(b'\x03')                            # leave any half-finished prompt
        self._drain(1.5, 0.3)
        self._write(b'U')
        self._drain(3.0, 0.3)
        sent, echoed = 0, b''
        for line in open(path):
            line = line.strip()
            if not line:
                continue
            self._write(line.encode() + b'\r')
            # No per-line wait: each line's echo is only kept for the
            # bad-record check, so there is nothing to synchronize on --
            # except the kernel's own input buffer, which this
            # opportunistic, non-blocking read alone keeps from filling
            # on a long upload.
            try:
                echoed += self._read()
            except BlockingIOError:
                pass
            sent += 1
        self._write(b'\x03')
        echoed += self._drain(5.0, 0.5)
        return sent, echoed.decode('ascii', 'replace').replace('\r', '')

    # ---------------------------------------------------------------- SD card
    def _reply(self, cmd, stall=20.0):
        """Send `cmd` and return its reply up to the prompt, however long;
        None when the console falls silent for `stall` seconds first."""
        note(cmd)
        self._write(cmd)
        parts, tail, last = [], b'', time.time()
        while time.time() - last < stall:
            r, _, _ = select.select([self.fd], [], [], 0.2)
            if not r:
                continue
            try:
                d = self._read()
            except BlockingIOError:
                continue
            if d:
                parts.append(d)
                tail = (tail + d)[-16:]
                last = time.time()
                if at_prompt(tail) and not select.select([self.fd], [], [], 0.05)[0]:
                    return b''.join(parts).decode('ascii', 'replace').replace('\r', '')
        return None

    def sd_crcs(self, remote):
        """(size, [CRC-32 of each SD_CHUNK]) of a card file, None when it is
        not there."""
        for _ in range(UPLOAD_TRIES):
            text = self._reply(b'Ycrc %s %X\r' % (remote.encode(), SD_CHUNK))
            if text is None:
                break
            if '%s not found' % remote in text:
                return None
            size = re.search(r'^(\d+) bytes$', text, re.M)
            crcs, at = [], 0
            for m in re.finditer(r'^([0-9A-Fa-f]{8}):((?: [0-9A-Fa-f]{8}){1,8})$', text, re.M):
                if int(m.group(1), 16) != at:
                    break
                row = [int(c, 16) for c in m.group(2).split()]
                crcs += row
                at += len(row) * SD_CHUNK
            if size and len(crcs) == -(-int(size.group(1)) // SD_CHUNK):
                return int(size.group(1)), crcs
        raise RuntimeError('Y crc %s: no usable reply' % remote)

    def _ymodem(self, cmd, argv, cwd=None):
        """`cmd`, a Y put or get line, then lrzsz `argv` on the console
        once the board says it is ready; returns Y's closing report."""
        note(cmd)
        self._write(cmd)
        # The whole ready line, so none of it reaches lrzsz as line noise.
        text = b''
        end = time.time() + 20.0
        while not re.search(SD_READY.encode() + b'[^\n]*\n', text):
            if time.time() > end or at_prompt(text):
                # Y's complaint is the line before the prompt.
                said = [l for l in text.decode('ascii', 'replace').replace(
                        '\r', '').split('\n') if l.strip() and l.strip() != '>']
                raise RuntimeError('%s: %s' % (cmd.decode().strip(),
                                               said[-1].strip() if said else 'no reply'))
            r, _, _ = select.select([self.fd], [], [], 0.2)
            if r:
                try:
                    text += self._read()
                except BlockingIOError:
                    pass
        # lrzsz reads the line itself and expects a blocking descriptor.
        flags = fcntl.fcntl(self.fd, fcntl.F_GETFL)
        fcntl.fcntl(self.fd, fcntl.F_SETFL, flags & ~os.O_NONBLOCK)
        try:
            p = subprocess.run(argv, stdin=self.fd, stdout=self.fd, stderr=subprocess.PIPE,
                               cwd=cwd, timeout=SD_IDLE + 600.0)
        finally:
            fcntl.fcntl(self.fd, fcntl.F_SETFL, flags)
        # Y's report is the line before the prompt.
        lines = (self._reply(b'', stall=SD_IDLE) or '').strip().split('\n')
        reply = lines[-2].strip() if len(lines) > 1 else lines[-1].strip()
        if p.returncode != 0 or 'YMODEM done' not in reply:
            raise RuntimeError('%s: %s exit %d %s; %s' % (
                    cmd.decode().strip(), argv[0], p.returncode,
                    p.stderr.decode('ascii', 'replace').strip().replace('\r', ' ')[-900:], reply))
        return reply

    def _sd_write(self, remote, data, first, count, size=None):
        """Chunks `first` on, `count` of them, of `data` to the card file,
        cut to `size` bytes when given."""
        at = first * SD_CHUNK
        slice_ = data[at:at + count * SD_CHUNK]
        path = os.path.join(RUN_DIR, 'sd-put-%d.bin' % os.getpid())
        open(path, 'wb').write(slice_)
        try:
            cmd = b'Yput %s %X%s\r' % (remote.encode(), at,
                                        b' %X' % size if size is not None else b'')
            reply = self._ymodem(cmd, ['sb', '-q', '-k', path])
        finally:
            os.unlink(path)
        if '%d bytes written' % len(slice_) not in reply:
            raise RuntimeError('Y put %s: %s' % (remote, reply))
        return len(slice_)

    def sd_put(self, local, remote, sync=False):
        """Make card file `remote` the same as `local`; with `sync`, by
        sending only the chunks whose CRC differs. Returns the bytes sent."""
        data = open(local, 'rb').read()
        want = chunk_crcs(data)

        def state():
            """The chunks still to send, and whether the card file is the same."""
            size, crcs = self.sd_crcs(remote) or (-1, [])
            todo = differing(crcs, want)
            if not todo and size != len(data) and want:
                todo = [len(want) - 1]      # a resend that also cuts the file
            return todo, not todo and size == len(data)

        sent = 0
        if not sync:
            reply = self._ymodem(b'Yput %s\r' % remote.encode(), ['sb', '-q', '-k', local])
            if '%d bytes written' % len(data) not in reply:
                raise RuntimeError('Y put %s: %s' % (remote, reply))
            sent = len(data)
        for _ in range(UPLOAD_TRIES):
            todo, same = state()
            if same:
                return sent
            for first, count in runs(todo):
                last = first + count == len(want)
                sent += self._sd_write(remote, data, first, count,
                                       len(data) if last else None)
            if not todo:        # an empty local file: nothing to send
                self._sd_write(remote, data, 0, 0, 0)
        raise RuntimeError('sd put %s: the card still differs after %d tries'
                           % (remote, UPLOAD_TRIES))

    def sd_rm(self, remote):
        """Delete card file `remote`; the board's one-line answer."""
        text = (self._reply(b'Yrm %s\r' % remote.encode()) or '').strip().split('\n')
        said = [l.strip() for l in text if l.strip() and l.strip() != '>']
        reply = said[-1] if said else 'no reply'
        if not reply.endswith(' removed'):
            raise RuntimeError('Y rm %s: %s' % (remote, reply))
        return reply

    def mounted(self):
        """The names of the drives with a disk mounted, from O's listing
        (drives_of(); sample-sd.py unmounts through it, so a change to the
        listing must keep that parser working)."""
        return drives_of(self._reply(b'O\r') or '')

    def unmount(self, drive):
        """Unmount `drive`, an O listing's name."""
        text = self._reply(b'O%s\r' % drive.encode()) or ''
        if '%s unmounted' % drive not in text:
            raise RuntimeError('O %s: %s' % (drive, text.strip() or 'no reply'))

    def sd_get(self, remote, local):
        """Read card file `remote` into `local`. Returns its size."""
        where = os.path.join(RUN_DIR, 'sd-get-%d' % os.getpid())
        os.makedirs(where, exist_ok=True)
        name = os.path.basename(remote)
        try:
            reply = self._ymodem(b'Yget %s\r' % remote.encode(), ['rb', '-q', '-y'], cwd=where)
            got = os.path.join(where, name)
            size = os.path.getsize(got)
            if '%d bytes read' % size not in reply:
                raise RuntimeError('Y get %s: %s' % (remote, reply))
            shutil.move(got, local)     # RUN_DIR may be another file system
        finally:
            for f in os.listdir(where):
                os.unlink(os.path.join(where, f))
            os.rmdir(where)
        return size

    @classmethod
    def converse(cls, cmds, wait=40.0, verbose=True):
        board = cls.open()
        if verbose:                                # V toggles; make sure it is ON
            os.write(board.fd, b'V')
            time.sleep(0.4)
            if b'Verbose OFF' in board._drain(1.5, 0.4):
                os.write(board.fd, b'V')
                time.sleep(0.4)
                board._drain(1.5, 0.4)
        out = b''
        for c in cmds:
            chunk = board.send(c, wait=wait, idle=2.0)
            if not at_prompt(chunk):
                # No prompt back. Say which of the two it is rather than
                # leaving the caller to guess from an empty reply.
                how = board.state()
                print('after %r: %s' % (c, how), file=sys.stderr)
                if how != 'wedged' and board.recover() is not None:
                    chunk += board.send(wait=5.0, idle=0.8)
                else:
                    out += chunk
                    break
            out += chunk
        who = board.who
        board.close()
        txt = out.decode('ascii', 'replace').replace('\r', '')
        open(OUT, 'w').write(txt)
        return txt, who


# ---------------------------------------------------------------- main
LOADER = os.path.expanduser(
        '~/.platformio/packages/tool-teensy/teensy_loader_cli')


def flash(tries=3):
    """Build, then program the Teensy on PORT, and only that one.

    PlatformIO's upload reboots and programs whichever Teensy it finds;
    with two benches on USB that may be the wrong one. Opening PORT at 134
    baud sends just its Teensy into the HalfKay bootloader, and the loader
    then programs the only Teensy waiting there. The first try is retried
    because some boards miss the reboot, and others reach the bootloader too
    late for the loader: on a retry, a Teensy in HalfKay is this bench's own,
    so it is programmed where it waits.
    """
    usable()
    if bench.firmware_name(PROJ) is None:
        sys.exit('flash: a detached checkout has no firmware name; check out '
                 'a branch or set BIONIC_FIRMWARE to a feature name')
    b = subprocess.run(['pio', 'run', '-e', ENV], cwd=PROJ,
                       capture_output=True, text=True)
    if 'SUCCESS' not in b.stdout:
        print(b.stdout[-2000:])
        sys.exit('build failed')
    image = os.path.join(PROJ, '.pio', 'build', ENV, 'firmware.hex')
    port = console()
    serial = bench.serial_at(port)   # its port is gone while it is flashed
    out = ''
    for i in range(tries):
        if not bench.halfkay():
            subprocess.run(['stty', STTY_DEV, port, '134'],
                           capture_output=True)
        elif i == 0:
            sys.exit('another Teensy is in its bootloader; not flashing')
        try:
            p = subprocess.run([LOADER, '--mcu=TEENSY41', '-w', image],
                               capture_output=True, text=True, timeout=30)
            out, ok = p.stdout + p.stderr, p.returncode == 0
        except subprocess.TimeoutExpired:   # it never reached the loader
            out, ok = 'no Teensy entered the bootloader', False
        if ok:
            bench.record_firmware(serial, image, PROJ)
            note(text='flash %s' % bench.firmware(serial))
            for _ in range(50):   # the console comes back after the boot
                if os.path.exists(console() or ''):
                    break
                time.sleep(0.2)
            print('upload ok (attempt %d)' % (i + 1))
            return
        last = out.strip().splitlines()[-1] if out.strip() else 'no output'
        note(text='flash attempt %d failed: %s' % (i + 1, last))
        print('upload attempt %d failed:' % (i + 1))
        print(out[-1500:])
        time.sleep(1.0)
    print(out[-1500:])
    sys.exit('upload failed after %d attempts' % tries)


def main():
    a = sys.argv[1:] or ['reset']
    cmd = a[0]
    if cmd == 'flash':
        flash()
    elif cmd == 'probe':
        board = Board(_open())
        time.sleep(1.0)
        how = board.state()
        who = board.identify() if how == 'prompt' else None
        board.close()
        print('%s%s' % (how, ' (%s)' % who if who else ''))
        sys.exit(0 if how == 'prompt' else 1)
    elif cmd == 'recover':
        board = Board(_open())
        time.sleep(1.0)
        who = board.identify() or board.recover()
        board.close()
        note(text='recovered %s' % who if who else 'state still stuck')
        print('at prompt (%s)' % who if who else 'still stuck -- reflash')
        sys.exit(0 if who else 1)
    elif cmd == 'send':
        txt, _ = Board.converse(list(a[1]), wait=10.0, verbose=False)
        print(txt[-2000:])
    elif cmd in ('reset', 'full'):
        txt, who = Board.converse(a[1:] or ['R'])
        print(txt)
    elif cmd == 'upload':
        if len(a) < 2:
            sys.exit('usage: %s upload FILE [cmd...]' % os.path.basename(sys.argv[0]))
        board = Board.open()
        board.send(b'R')          # a clean start -- upload alone leaves
                                   # whatever the CPU was already doing
        sent, txt = board.upload_file(a[1])
        # Reset again so the PC comes from the uploaded reset vector, not
        # the previous program's.
        txt += board.send(b'R').decode('ascii', 'replace').replace('\r', '')
        for c in a[2:]:
            txt += board.send(c, wait=30.0, idle=2.0).decode('ascii', 'replace').replace('\r', '')
        board.close()
        open(OUT, 'w').write(txt)
        loaded = [l for l in txt.split('\n') if 'uploaded' in l]
        print('%d records sent; %s' % (sent, loaded[-1].strip() if loaded
                                       else 'NO CONFIRMATION'))
        print(txt[-600:])
        print('(full text: %s)' % OUT)
    elif cmd == 'sd':
        if a[1:2] == ['rm'] and len(a) == 3:
            board = Board.open()
            try:
                print(board.sd_rm(a[2]))
            except RuntimeError as e:
                sys.exit(str(e))
            finally:
                board.close()
            return
        if len(a) != 4 or a[1] not in ('put', 'sync', 'get'):
            sys.exit('usage: %s sd put|sync LOCAL REMOTE, sd get REMOTE LOCAL or sd rm REMOTE'
                     % os.path.basename(sys.argv[0]))
        board = Board.open()
        t0 = time.time()
        try:
            if a[1] == 'get':
                size = sent = board.sd_get(a[2], a[3])
            else:
                size = os.path.getsize(a[2])
                sent = board.sd_put(a[2], a[3], sync=a[1] == 'sync')
        except RuntimeError as e:
            sys.exit(str(e))
        finally:
            board.close()
        took = time.time() - t0
        print('%s: %d of %d bytes transferred in %.1fs (%.0f bytes/s)'
              % (a[1], sent, size, took, sent / took))
    elif cmd == 'abort':
        print('aborted' if abort() else 'abort failed')
    elif cmd == 'run':
        # An optional cap, in seconds; 0 (the default) waits as long as the
        # run keeps making progress, however slow the target is.
        cap = float(a[1]) if len(a) > 1 else 0.0
        frames = int(a[2]) if len(a) > 2 else 0
        board = Board.open()
        t0 = time.time()
        how, raw, marks = board.go(cap=cap, frames=frames)
        took = time.time() - t0
        if how != 'prompt':                    # still going, or stuck
            board.abort()
            raw += board.send(wait=15.0, idle=2.0)
            how = ('ended by abort (%s)' % how
                   if board.state() == 'prompt' else board.state())
        txt = raw.decode('ascii', 'replace').replace('\r', '')
        board.close()
        open(OUT, 'w').write(txt)
        print('%.1fs, %d bytes, %d lines; %s'
              % (took, len(txt), txt.count('\n'), how))
        if marks:
            gaps = [marks[0]] + [marks[i] - marks[i - 1]
                                 for i in range(1, len(marks))]
            print('%d iterations, %.2fs each (%s)'
                  % (len(marks), sum(gaps) / len(gaps),
                     ' '.join('%.2f' % g for g in gaps)))
        print(txt)
        # A stall is a failure even when the halt port then brought the
        # prompt back.
        ok = how == 'prompt' or how.startswith('ended') and 'stalled' not in how
        sys.exit(0 if ok else 1)
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main()
