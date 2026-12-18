"""The benches on this machine, for every bench tool: the Teensys on USB
and their serial ports, the names they go by, which bench a tool drives,
and who holds each. scripts/bionic-bench.py is its command line and
daemon; its docstring describes the names, locks and shared files.

A Teensy's USB serials are numbered by interface as on Linux: 0 the
console, 2 the halt port, 4 the network line. Linux finds them through
/dev/serial/by-id, macOS through `ioreg`, whose /dev/cu.* hangs off the
CDC data interface one above.
"""
import fcntl
import glob
import json
import hashlib
import os
import plistlib
import re
import subprocess
import sys
import time

# The names outlive a reboot, which empties RUN_DIR.
REGISTRY = os.environ.get('BIONIC_REGISTRY', os.path.expanduser(
        '~/.local/state/bionic-bench/benches.json'))
RUN_DIR = os.environ.get('BIONIC_RUN_DIR', '/tmp/bionic-bench')
STATE = os.path.join(RUN_DIR, 'benches.json')
LOG = os.path.join(RUN_DIR, 'bench-events.log')
MACOS = sys.platform == 'darwin'
# Dual_Serial on an image older than the SLIP port, Triple_Serial after.
TEENSY = '/dev/serial/by-id/usb-Teensyduino_*_Serial_%s-if0%d'
BY_ID = re.compile(r'usb-Teensyduino_[A-Za-z]+_Serial_(\w+)-if(\d\d)$')
VENDOR, HALFKAY = 0x16C0, 0x0478
CONSOLE, HALT, SLIP = 0, 2, 4


# ------------------------------------------------------------- registry
class Registry:
    """REGISTRY, read and changed under its mutex: {"benches": {serial:
    name}, "resources": {name: {key: value}}}. A Teensy seen for the first
    time becomes
    bench<N>, numbered in the order detected; its name stays until renamed."""

    def __enter__(self):
        os.makedirs(os.path.dirname(REGISTRY), exist_ok=True)
        self.fd = os.open(REGISTRY + '.mutex', os.O_CREAT | os.O_RDWR, 0o666)
        fcntl.flock(self.fd, fcntl.LOCK_EX)
        try:
            self.data = json.load(open(REGISTRY))
        except (OSError, ValueError):
            self.data = {'benches': {}, 'resources': {}}
        if isinstance(self.data['resources'], list):
            self.data['resources'] = {n: {} for n in self.data['resources']}
        return self

    def __exit__(self, *exc):
        tmp = REGISTRY + '.tmp'
        with open(tmp, 'w') as f:
            json.dump(self.data, f, indent=1)
        os.replace(tmp, REGISTRY)
        fcntl.flock(self.fd, fcntl.LOCK_UN)
        os.close(self.fd)
        return False

    def name(self, serial):
        benches = self.data['benches']
        if serial not in benches:
            taken = set(benches.values()) | set(self.data['resources'])
            n = len(benches) + 1
            while 'bench%d' % n in taken:
                n += 1
            benches[serial] = 'bench%d' % n
        return benches[serial]


def names():
    """Every bench, in the order first detected, then every resource."""
    with Registry() as r:
        return list(r.data['benches'].values()) + list(r.data['resources'])


def resources(**match):
    """{name: attributes} of the resources whose attributes include `match`,
    e.g. kind='logic' for the logic analyzers."""
    with Registry() as r:
        return {n: a for n, a in r.data['resources'].items()
                if all(a.get(k) == v for k, v in match.items())}


def pick(candidates, env):
    """The one of `candidates` to use: named by environment variable `env`,
    else the one the caller holds, else the only one; None if ambiguous."""
    if os.environ.get(env):
        return os.environ[env]
    who = me()
    found = []
    for name in candidates:
        with Hold(name) as h:
            if h.mine(who):
                found.append(name)
    if len(found) == 1:
        return found[0]
    return candidates[0] if len(candidates) == 1 and not found else None


def serial_of(name):
    with Registry() as r:
        for serial, n in r.data['benches'].items():
            if n == name:
                return serial
    return None



# ------------------------------------------------------------------ usb
def by_id_ports(paths):
    """{serial: {interface: path}} of /dev/serial/by-id `paths`."""
    found = {}
    for path in paths:
        m = BY_ID.search(path)
        if m:
            found.setdefault(m.group(1), {})[int(m.group(2))] = path
    return found


def ioreg_ports(data):
    """{serial: {interface: path}} of the Teensys in `data`, the output of
    `ioreg -r -c IOUSBHostDevice -a -l`."""
    def callout(node):
        if 'IOCalloutDevice' in node:
            return node['IOCalloutDevice']
        for child in node.get('IORegistryEntryChildren', []):
            path = callout(child)
            if path:
                return path
        return None

    def interfaces(node):
        for child in node.get('IORegistryEntryChildren', []):
            if 'bInterfaceNumber' in child:
                yield child
            else:
                yield from interfaces(child)

    found = {}
    for dev in plistlib.loads(data) if data else []:
        if dev.get('idVendor') != VENDOR or dev.get('idProduct') == HALFKAY:
            continue
        serial = dev.get('USB Serial Number') or dev.get(
                'kUSBSerialNumberString')
        if not serial:
            continue
        for intf in interfaces(dev):
            path = callout(intf)
            if path:   # on the data interface, one above Linux's number
                n = intf['bInterfaceNumber']
                found.setdefault(serial, {})[n - n % 2] = path
    return found


def ioreg_halfkay(data):
    """True if `data`, as for ioreg_ports(), shows a Teensy in HalfKay."""
    return any(d.get('idVendor') == VENDOR and d.get('idProduct') == HALFKAY
               for d in (plistlib.loads(data) if data else []))


def ioreg():
    return subprocess.run(['ioreg', '-r', '-c', 'IOUSBHostDevice', '-a', '-l'],
                          capture_output=True).stdout


_seen = {'cu': None, 'ports': {}}


def teensy_ports():
    """{serial: {interface: path}} of every Teensy on USB now. macOS asks
    ioreg again only when the set of /dev/cu.usbmodem* changes: the daemon
    polls this five times a second."""
    if not MACOS:
        return by_id_ports(glob.glob(
                '/dev/serial/by-id/usb-Teensyduino_*_Serial_*-if0*'))
    cu = sorted(glob.glob('/dev/cu.usbmodem*'))
    if cu != _seen['cu']:
        _seen['ports'] = ioreg_ports(ioreg()) if cu else {}
        _seen['cu'] = cu
    return _seen['ports']


def teensys():
    """{serial: console port} of every Teensy on USB now."""
    return {s: p[CONSOLE] for s, p in teensy_ports().items() if CONSOLE in p}


def port_of(serial, interface):
    """The path of the Teensy's USB serial `interface` as it enumerates
    now. Off USB, Linux's by-id path it will come back at; macOS's None."""
    found = teensy_ports().get(serial, {}).get(interface)
    if found or MACOS:
        return found
    return TEENSY.replace('*', 'Triple') % (serial, interface)


def ports(name):
    """(console, halt port) of bench `name`, or None if it is not a bench."""
    serial = serial_of(name)
    if serial is None:
        return None
    return port_of(serial, CONSOLE), port_of(serial, HALT)


def port(name, interface):
    """Bench `name`'s USB serial `interface`, as port_of()."""
    serial = serial_of(name)
    return port_of(serial, interface) if serial else None


def present():
    """{name: console port} of every bench on USB now, naming any Teensy
    seen for the first time."""
    found = {}
    on = sorted(teensys().items(), key=lambda i: i[1])
    if not on:
        return found
    with Registry() as r:
        for serial, path in on:
            found[r.name(serial)] = path
    return found


def serial_at(port):
    """The serial number of the Teensy whose USB serial `port` is."""
    if not port:
        return None
    real = os.path.realpath(port)
    for serial, paths in teensy_ports().items():
        if any(os.path.realpath(p) == real for p in paths.values()):
            return serial
    return None


def halfkay():
    """True while a Teensy sits in its HalfKay bootloader, being flashed."""
    if MACOS:
        return ioreg_halfkay(ioreg())
    for dev in glob.glob('/sys/bus/usb/devices/*/idProduct'):
        try:
            if open(dev).read().strip() == '0478' and open(
                    os.path.join(os.path.dirname(dev), 'idVendor')
                    ).read().strip() == '16c0':
                return True
        except OSError:
            pass
    return False


def peek_address(name):
    """The Unix socket a process driving bench `name` serves its console
    output on: abstract on Linux, gone with the process; a file in RUN_DIR
    on macOS, which has no abstract sockets."""
    if MACOS:
        return os.path.join(RUN_DIR, 'peek-%s.sock' % name)
    return '\0bionic-peek-%s' % name


def firmware_path(serial):
    return os.path.join(os.path.dirname(REGISTRY), 'firmware-%s.json' % serial)


def firmware_name(proj):
    """The name a firmware built from `proj` goes by: $BIONIC_FIRMWARE, a
    feature name, else the checked-out branch, with -dirty for uncommitted
    changes; None on a detached checkout, whose only name is a hash."""
    def git(*args):
        return subprocess.run(['git'] + list(args), cwd=proj,
                              capture_output=True, text=True).stdout.strip()
    name = os.environ.get('BIONIC_FIRMWARE') or git('rev-parse', '--abbrev-ref', 'HEAD')
    if not name or name == 'HEAD':
        return None
    if git('describe', '--always', '--dirty').endswith('-dirty'):
        name += '-dirty'
    return name


def record_firmware(serial, image, proj):
    """Note what was just programmed into Teensy `serial`: its name, the
    image's hash and the commit it was built from."""
    if serial is None:
        return
    with open(image, 'rb') as f:
        digest = hashlib.sha256(f.read()).hexdigest()[:12]
    commit = subprocess.run(['git', 'describe', '--always', '--dirty'], cwd=proj,
                            capture_output=True, text=True).stdout.strip()
    with open(firmware_path(serial), 'w') as f:
        json.dump({'image': digest, 'commit': commit,
                   'branch': firmware_name(proj), 'when': time.time()}, f)


def firmware(serial, since=0.0):
    """`branch (image hash)` last programmed into `serial`, the commit when
    it was built off a branch; None when unknown or older than `since`:
    flashed some other way."""
    try:
        fw = json.load(open(firmware_path(serial)))
    except (OSError, ValueError):
        return None
    if fw['when'] < since:
        return None
    return '%s (%s)' % (fw.get('branch') or fw['commit'], fw['image'])



# ---------------------------------------------------------------- locks
def me():
    """(owner, pid) of the caller: the pid is its Claude session's, or the
    shell's, whose end frees the lock."""
    pid = int(os.environ.get('CLAUDE_PID') or os.getppid())
    owner = os.environ.get('BIONIC_OWNER')
    if not owner and os.environ.get('TMUX_PANE'):
        owner = subprocess.run(
                ['tmux', 'display', '-p', '-t', os.environ['TMUX_PANE'],
                 '#{window_name}'], capture_output=True, text=True
                ).stdout.strip()
    return owner or 'pid%d' % pid, pid


def alive(entry):
    try:
        os.kill(entry['pid'], 0)
        return True
    except (OSError, KeyError, TypeError):
        return False


def say(name, what):
    os.makedirs(RUN_DIR, exist_ok=True)
    with open(LOG, 'a') as f:
        f.write('%s %s %s\n' % (time.strftime('%H:%M:%S'), name, what))


# The first word of an event that changes a bench's state; the rest of the
# log is the commands sessions send.
STATE_EVENTS = {'power', 'gone', 're-enumerated', 'flashed', 'flash',
                'seated', 'no', 'crash', 'locked', 'unlocked', 'queued',
                'renamed', 'state', 'recovered', 'started', 'stopped'}


def follow():
    """Yield (time, name, event) for each line logged from now on; a log that
    shrinks, as after a reboot empties RUN_DIR, is read again from its
    start. Yields None every half second it is quiet."""
    os.makedirs(RUN_DIR, exist_ok=True)
    open(LOG, 'a').close()
    f = open(LOG)
    f.seek(0, 2)
    while True:
        line = f.readline()
        if line:
            parts = line.rstrip('\n').split(None, 2)
            if len(parts) == 3:
                yield tuple(parts)
            continue
        try:
            if os.path.getsize(LOG) < f.tell():
                f.close()
                f = open(LOG)
        except OSError:
            pass
        yield None
        time.sleep(0.5)


class Hold:
    """NAME.hold, read and changed under NAME.mutex:
    {"holder": {owner, pid, since} or null, "queue": [...]}."""

    def __init__(self, name):
        self.name = name
        self.path = os.path.join(RUN_DIR, name + '.hold')

    def __enter__(self):
        os.makedirs(RUN_DIR, exist_ok=True)
        self.fd = os.open(os.path.join(RUN_DIR, self.name + '.mutex'),
                          os.O_CREAT | os.O_RDWR, 0o666)
        fcntl.flock(self.fd, fcntl.LOCK_EX)
        try:
            self.data = json.load(open(self.path))
        except (OSError, ValueError):
            self.data = {'holder': None, 'queue': []}
        self.settle()
        return self

    def __exit__(self, *exc):
        tmp = self.path + '.tmp'
        with open(tmp, 'w') as f:
            json.dump(self.data, f)
        os.replace(tmp, self.path)
        fcntl.flock(self.fd, fcntl.LOCK_UN)
        os.close(self.fd)
        return False

    def settle(self):
        """Drop a holder or a waiter whose session is gone, and pass the
        lock on to the head of the queue."""
        d = self.data
        if d['holder'] and not alive(d['holder']):
            say(self.name, 'unlocked: %s is gone' % d['holder']['owner'])
            d['holder'] = None
        d['queue'] = [w for w in d['queue'] if alive(w)]
        if not d['holder'] and d['queue']:
            d['holder'] = dict(d['queue'].pop(0), since=time.time())
            say(self.name, 'locked by %s, from the queue'
                % d['holder']['owner'])

    def mine(self, who):
        h = self.data['holder']
        return h is not None and h['pid'] == who[1]


def holder(name):
    """The live holder of `name`, or None."""
    with Hold(name) as h:
        return h.data['holder']


def held():
    """The benches the caller holds."""
    who, found = me(), []
    for name in names():
        if ports(name):
            with Hold(name) as h:
                if h.mine(who):
                    found.append(name)
    return found


def mine():
    """The bench the caller holds, or None; a session holding several
    names one per command with BIONIC_BENCH."""
    found = held()
    return found[0] if len(found) == 1 else None


def check(name):
    """Exit unless the caller may use bench `name`: nobody holds it, or the
    caller does."""
    who = me()
    with Hold(name) as h:
        if h.data['holder'] is None or h.mine(who):
            return
        sys.exit('%s is locked by %s; `scripts/bionic-bench.py reserve %s` '
                 'queues for it' % (name, h.data['holder']['owner'], name))



# ------------------------------------------------------------ selection
def chosen():
    """The bench a tool drives: BIONIC_BENCH, else the one the caller
    holds, else the only one on USB; None when there is none to pick."""
    if os.environ.get('BIONIC_BENCH'):
        return os.environ['BIONIC_BENCH']
    name = mine()
    if name is None:
        on = present()
        name = next(iter(on)) if len(on) == 1 else None
    return name


def usable(name):
    """Exit unless the caller may use bench `name`, as chosen() picked it:
    one is picked, and no other session holds it."""
    if name is None and len(present()) > 1:
        found = held()
        if found:
            sys.exit('you hold %s: name one with BIONIC_BENCH=NAME'
                     % ' and '.join(found))
        sys.exit('more than one bench on USB: lock one '
                 '(`scripts/bionic-bench.py lock NAME`) or set BIONIC_BENCH')
    if name:
        check(name)


def select_slip():
    """(bench, SLIP port) to bridge: BIONIC_SLIP_PORT with BIONIC_BENCH
    if set, else the chosen() bench's; exits when there is no one port."""
    if os.environ.get('BIONIC_SLIP_PORT'):
        return os.environ.get('BIONIC_BENCH'), os.environ['BIONIC_SLIP_PORT']
    name = chosen()
    if name is None:
        if present():
            usable(None)
        sys.exit('no bench on USB; name the port')
    path = port(name, SLIP)
    if path is None:
        sys.exit('%s is not on USB' % name)
    return name, path
