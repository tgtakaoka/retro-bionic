#!/usr/bin/env python3
"""The benches on this machine: names, state, and who may use each.

    bionic-bench.py status            every bench: power, target, holder,
                                      queue
    bionic-bench.py lock NAME         take NAME now, or fail naming its
                                      holder
    bionic-bench.py reserve NAME      queue for NAME, or take it if free;
                                      returns once it is yours
    bionic-bench.py unlock NAME [--force]
                                      give NAME to the next in its queue
    bionic-bench.py env NAME          shell exports that point every bench
                                      tool at NAME
    bionic-bench.py wait NAME         return after the next chip is seated
    bionic-bench.py watch [NAME...] [--mine] [--all] [--deadline SECONDS]
                                      follow state changes: every bench, the
                                      ones named, or (--mine) the ones the
                                      caller holds; --all adds the commands
                                      sent; one line per event, for a
                                      session's Monitor
    bionic-bench.py peek NAME         follow what NAME prints to the
                                      session driving it, without touching
                                      the bench
    bionic-bench.py regress [NAME] [-n] [CASE...]
                                      run every regress file for the chip
                                      and board NAME's banner names, all
                                      their cases or the CASEs given; -n
                                      lists them. NAME may be left out when
                                      the caller holds one bench, or one is
                                      on USB
    bionic-bench.py rename NAME NEW   a clearer name for people
    bionic-bench.py add NAME [KEY=VALUE...]
                                      something else to lock, like a logic
                                      analyzer: kind=logic mcp=URL
    bionic-bench.py set NAME KEY=VALUE...
                                      change a resource's attributes
    bionic-bench.py daemon            the watcher; one per machine

A Teensy seen for the first time is named bench1, bench2, ... in the order
detected, keyed by its serial number in REGISTRY, so a bench keeps its name
until a session renames it.

The holder of a bench owns it: flash, commands, asking for a power cycle,
captures. bionic-control.py, and so every tool built on it, refuses a bench
another session holds; one nobody holds stays open to all. A holder is a
Claude session (or a shell) named by BIONIC_OWNER, else its tmux window;
when its process is gone the lock passes to the next in the queue.

The daemon follows each Teensy on USB: power off drops it, power on brings
it back, a flash passes through the HalfKay bootloader. After any change it
asks the board what is seated, and logs any CrashReport the Teensy prints
on that first look. Its events, its own start and stop, and every lock
change are lines in bench-events.log, which `watch` follows for a session.

Everything else shared lives in RUN_DIR as plain files, so the state
survives the daemon and any session ending:

    benches.json      the daemon's view: power, target, firmware, since
    NAME.hold         holder and queue, changed only under NAME.mutex
    bench-events.log  events

and next to REGISTRY, since a Teensy keeps its image through a reboot,
firmware-SERIAL.json: the hash of the image `bionic-control.py flash` last
programmed and the branch (or commit) it was built from. The hash is the
fingerprint: builds of the same sources in any worktree hash alike. A
flash made any other way leaves the firmware unknown.
"""
import json
import os
import signal
import socket
import subprocess
import sys
import threading
import time

from bionic_benches import (
        LOG, RUN_DIR, STATE, STATE_EVENTS, Hold, Registry, chosen, firmware,
        follow, halfkay, held, me, names, peek_address, port_of, ports,
        present, resources, say, serial_of, teensys)

HERE = os.path.dirname(os.path.abspath(__file__))


# --------------------------------------------------------------- daemon
def daemon():
    """Log each bench's power, flashes and the target seated; keep
    benches.json and pass on locks whose holder is gone. Benches are
    followed by serial number, so a rename takes effect at once."""
    from script_loader import load_script
    bc = load_script('bc', os.path.join(HERE, 'bionic-control.py'))
    bc.LOG_AS = None   # its looks at who is seated are not commands
    state, guard = {}, threading.Lock()

    def name(serial):
        with Registry() as r:
            return r.name(serial)

    def note(serial, **kw):
        with guard:
            state.setdefault(serial, {'firmware': None}).update(kw)
            seen = {name(s): v for s, v in state.items()}
            tmp = STATE + '.tmp'
            with open(tmp, 'w') as f:
                json.dump(seen, f, indent=1)
            os.replace(tmp, STATE)

    probing = threading.Lock()   # bionic-control's flock is per process

    def answer(serial, port, budget=120.0):
        """Poll until the board names its target: it boots for a moment
        after enumerating, and a session may be using it."""
        how, until = 'gone', time.time() + budget
        note(serial, firmware=firmware(serial, flashed_at.get(serial, 0.0)))
        while time.time() < until:
            time.sleep(2.0)
            if not os.path.exists(port):
                return
            with probing:
                try:
                    board = bc.Board(bc._open(port=port, name=name(serial),
                                              query=True))
                except SystemExit:   # a session is using the board
                    how = 'in use'
                    continue
                try:
                    time.sleep(1.0)
                    # the first open after a crash gets its CrashReport
                    first = board._drain(1.5, 0.4)
                    if b'CrashReport' in first:
                        report(serial, first)
                    how = board.state()
                    who = board.identify() if how == 'prompt' else None
                finally:
                    board.close()
                    bc.release()
            if who:
                note(serial, target=who)
                say(name(serial), 'seated %s, firmware %s' % (
                        who, state[serial]['firmware'] or 'unknown'))
                return
        note(serial, target=None)
        say(name(serial), 'no target: %s' % how)

    def report(serial, text):
        """Keep a CrashReport and log where it is, with its first fact."""
        text = text.decode('ascii', 'replace').replace('\r', '')
        path = os.path.join(RUN_DIR, 'crash-%s-%s.txt' % (
                name(serial), time.strftime('%Y%m%d-%H%M%S')))
        with open(path, 'w') as f:
            f.write(text)
        lines = [l.strip() for l in text.split('CrashReport', 1)[1]
                 .splitlines() if l.strip()]
        fact = next((l for l in lines if 'address' in l),
                    lines[0] if lines else '')
        say(name(serial), 'crash report: %s (%s)' % (fact, path))

    def probe(serial, port):
        threading.Thread(target=answer, args=(serial, port),
                         daemon=True).start()

    fresh = not os.path.exists(LOG)
    say('daemon', 'started pid %d%s' % (
            os.getpid(), ', run dir was empty' if fresh else ''))

    def stopped(*_):
        say('daemon', 'stopped pid %d' % os.getpid())
        os._exit(0)

    signal.signal(signal.SIGTERM, stopped)
    signal.signal(signal.SIGINT, stopped)

    on, gone, flashed, flashed_at = teensys(), {}, set(), {}
    with Registry() as r:
        known = list(r.data['benches'])
    for serial in known:
        if serial not in on:
            note(serial, power='off', since=time.time(), target=None)
    for serial, port in sorted(on.items(), key=lambda i: name(i[0])):
        note(serial, power='on', since=time.time())
        say(name(serial), 'power on')
        probe(serial, port)
    tick = 0.0
    while True:
        now = teensys()
        if gone and halfkay():
            flashed.update(gone)
        for serial in sorted(set(on) - set(now)):
            gone[serial] = time.time()
            note(serial, power='off', since=time.time())
            say(name(serial), 'gone from USB')
        for serial in sorted(set(now) - set(on)):
            left = gone.pop(serial, None)
            if serial in flashed:
                what = 'flashed'
                # a record older than this flash is of the image before it
                flashed_at[serial] = left - 5.0
                note(serial, flashed=flashed_at[serial])
            elif left is not None and time.time() - left < 3.0:
                what = 're-enumerated'   # a firmware crash
            else:
                what = 'power on'
            flashed.discard(serial)
            note(serial, power='on', since=time.time())
            say(name(serial), what if left is None else
                '%s after %.0fs' % (what, time.time() - left))
            probe(serial, now[serial])
        on = now
        if time.time() > tick:   # pass on locks of sessions that ended
            tick = time.time() + 5.0
            for n in names():
                with Hold(n):
                    pass
        time.sleep(0.2)


# ------------------------------------------------------------------ cli
def taken(name):
    print('%s is yours' % name)
    print('follow its changes: scripts/bionic-bench.py watch --mine '
          '(one line per event, e.g. under a Monitor)', file=sys.stderr)


def watch(args):
    """Print each state event of the chosen benches as it is logged, and
    the daemon's own start and stop, until the deadline if one is given."""
    every = '--all' in args
    only_mine = '--mine' in args
    deadline = None
    if '--deadline' in args:
        i = args.index('--deadline')
        deadline = time.time() + float(args[i + 1])
        del args[i:i + 2]
    wanted = [n for n in args if not n.startswith('--')]
    for n in wanted:
        if n not in names():
            sys.exit('no bench %s; `scripts/bionic-bench.py status` lists '
                     'them' % n)
    # Ownership follows the log's own lock lines, not NAME.hold read when a
    # line is seen, which may already be a later state.
    who = me()
    ours = set(held()) if only_mine else set()
    for ev in follow():
        if deadline is not None and time.time() > deadline:
            print('%s watch deadline' % time.strftime('%H:%M:%S'),
                  flush=True)
            return
        if ev is None:
            continue
        stamp, bench, event = ev
        if bench != 'daemon':
            if not every and event.split(None, 1)[0] not in STATE_EVENTS:
                continue
            if wanted and bench not in wanted:
                continue
            if only_mine:
                if event.startswith('locked by '):
                    owner = event[len('locked by '):].split(',', 1)[0]
                    if owner == who[0]:
                        ours.add(bench)
                    else:
                        ours.discard(bench)
                if bench not in ours:
                    continue
                if event.startswith('unlocked'):
                    ours.discard(bench)
        print('%s %s %s' % (stamp, bench, event), flush=True)


def status():
    try:
        seen = json.load(open(STATE))
    except (OSError, ValueError):
        seen = {}
    for name in names():
        s = seen.get(name, {})
        with Hold(name) as h:
            d = h.data
        holds = d['holder']['owner'] if d['holder'] else '-'
        queue = ' '.join(w['owner'] for w in d['queue']) or '-'
        if ports(name) is None:
            attrs = ' '.join('%s=%s' % kv for kv in
                             resources().get(name, {}).items())
            print('%-8s %-66s held by %s, queue %s'
                  % (name, attrs, holds, queue))
            continue
        # read now, not from the daemon: a record may be newer than its view
        fw = firmware(serial_of(name), s.get('flashed', 0.0))
        print('%-8s power %-3s target %-12s firmware %-24s '
              'held by %s, queue %s'
              % (name, s.get('power', '?'), s.get('target') or '-',
                 fw or 'unknown', holds, queue))


def regress(args):
    """Run the regress files for what is seated on a bench; the exit status
    says whether every one passed. Holds the bench meanwhile."""
    name = args.pop(0) if args and args[0] in names() else chosen()
    if name is None:
        on = list(present())
        sys.exit('name the bench: %s' % ' or '.join(on) if on
                 else 'no bench on USB')
    if not ports(name) or ports(name)[0] is None:
        sys.exit('%s is not on USB' % name)
    list_only = '-n' in args
    cases = [a for a in args if a != '-n']
    who = me()
    # Before the load: bionic-control.py picks its ports then. What this
    # runs is the same caller, though its parent is not.
    os.environ.update(BIONIC_BENCH=name, BIONIC_PORT=ports(name)[0],
                      BIONIC_HALT_PORT=ports(name)[1], CLAUDE_PID=str(who[1]),
                      BIONIC_OWNER=who[0])
    from script_loader import load_script
    rg = load_script('rg', os.path.join(HERE, 'bionic-regress.py'))
    unknown = [c for c in cases if c.split('=')[0].split(':')[0]
               not in list(dict(rg.CASES)) + ['sample']]
    if unknown:   # a misspelt bench lands here too
        sys.exit('no bench or case %s\nbenches: %s\ncases: %s' % (
                ' '.join(unknown), ' '.join(present()),
                ' '.join(dict(rg.CASES))))
    with Hold(name) as h:
        ours = h.mine(who)
        if not ours:
            if h.data['holder'] or h.data['queue']:
                sys.exit('%s is locked by %s' % (
                        name, (h.data['holder'] or h.data['queue'][0])['owner']))
            h.data['holder'] = {'owner': who[0], 'pid': who[1],
                                'since': time.time()}
            say(name, 'locked by %s' % who[0])
    try:
        with rg.bc.Board.open() as board:
            chip, kind = board.who, board.board
        rg.bc.release()
        files = rg.files_for(chip, kind)
        print('%s: Bionic%s, %s: %d regress file%s' % (
                name, kind, chip, len(files), '' if len(files) == 1 else 's'),
              flush=True)
        if not files:
            sys.exit(1)
        results = []
        for path in files:
            run = cases or list(dict(rg.CASES))
            print('\n== %s %s' % (path, ' '.join(run)), flush=True)
            if not list_only:
                code = subprocess.run(
                        [sys.executable, os.path.join(HERE, 'bionic-regress.py'),
                         os.path.join(rg.PROJ, path)] + run).returncode
                results.append((path, code))
        if results:
            print('\n%s: Bionic%s, %s' % (name, kind, chip))
            for path, code in results:
                print('  %-6s %s' % ('FAILED' if code else 'passed', path))
        sys.exit(1 if any(code for _, code in results) else 0)
    finally:
        if not ours:
            with Hold(name) as h:
                if h.mine(who):
                    say(name, 'unlocked by %s' % who[0])
                    h.data['holder'] = None
                    h.settle()


def main():
    a = sys.argv[1:]
    if not a or a[0] == 'status':
        status()
        return
    cmd, name = a[0], a[1] if len(a) > 1 else None
    if cmd == 'daemon':
        daemon()
        return
    if cmd == 'watch':
        watch(a[1:])
        return
    if cmd == 'regress':
        regress(a[1:])
        return
    if name is None:
        sys.exit(__doc__)
    if cmd == 'add':
        with Registry() as r:
            if name in r.data['benches'].values() or \
                    name in r.data['resources']:
                sys.exit('%s exists' % name)
            r.data['resources'][name] = dict(
                    kv.split('=', 1) for kv in a[2:] if '=' in kv)
        return
    if name not in names():
        sys.exit('no bench %s; `scripts/bionic-bench.py status` lists them'
                 % name)
    if cmd == 'set':
        with Registry() as r:
            if name not in r.data['resources']:
                sys.exit('%s is a bench; only resources take attributes'
                         % name)
            r.data['resources'][name].update(
                    kv.split('=', 1) for kv in a[2:] if '=' in kv)
        return
    who = me()
    entry = {'owner': who[0], 'pid': who[1], 'since': time.time()}
    if cmd == 'lock':
        with Hold(name) as h:
            if h.mine(who):
                print('%s is already yours' % name)
            elif h.data['holder'] or h.data['queue']:
                sys.exit('%s is locked by %s%s' % (
                        name, (h.data['holder'] or {}).get('owner', 'nobody'),
                        ', queue %d' % len(h.data['queue'])
                        if h.data['queue'] else ''))
            else:
                h.data['holder'] = entry
                say(name, 'locked by %s' % who[0])
                taken(name)
    elif cmd == 'reserve':
        with Hold(name) as h:
            if h.mine(who):
                print('%s is already yours' % name)
                return
            if not h.data['holder'] and not h.data['queue']:
                h.data['holder'] = entry
                say(name, 'locked by %s' % who[0])
                taken(name)
                return
            if all(w['pid'] != who[1] for w in h.data['queue']):
                h.data['queue'].append(entry)
                say(name, 'queued %s' % who[0])
            print('%s: queued behind %s' % (name, h.data['holder']['owner']))
        while True:
            time.sleep(2.0)
            with Hold(name) as h:
                if h.mine(who):
                    taken(name)
                    return
    elif cmd == 'unlock':
        force = '--force' in a
        with Hold(name) as h:
            if not h.data['holder']:
                print('%s is not locked' % name)
            elif h.mine(who) or force:
                say(name, 'unlocked by %s' % who[0])
                h.data['holder'] = None
                h.settle()
            else:
                sys.exit('%s is locked by %s; --force takes it away'
                         % (name, h.data['holder']['owner']))
    elif cmd == 'rename':
        new = a[2] if len(a) > 2 else sys.exit(__doc__)
        if new in names():
            sys.exit('%s exists' % new)
        with Hold(name) as h:
            if h.data['holder'] and not h.mine(who) or h.data['queue']:
                sys.exit('%s is in use; its holder renames it' % name)
            with Registry() as r:
                for serial, n in r.data['benches'].items():
                    if n == name:
                        r.data['benches'][serial] = new
                if name in r.data['resources']:
                    r.data['resources'][new] = r.data['resources'].pop(name)
            if os.path.exists(h.path):
                os.replace(h.path, os.path.join(RUN_DIR, new + '.hold'))
            h.path = os.path.join(RUN_DIR, new + '.hold')
        say(name, 'renamed %s' % new)
    elif cmd == 'peek':
        out = sys.stdout.buffer
        while True:   # each tool that drives the bench serves its own
            sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            try:
                sock.connect(peek_address(name))
            except OSError:
                sock.close()
                time.sleep(0.5)
                continue
            while True:
                try:
                    d = sock.recv(65536)
                except ConnectionResetError:   # it ended before accepting us
                    d = b''
                if not d:
                    break
                out.write(d)
                out.flush()
            sock.close()
    elif cmd == 'env':
        p = ports(name)
        if p is None:
            sys.exit('%s has no Teensy' % name)
        if p[0] is None:
            sys.exit('%s is not on USB' % name)
        print('export BIONIC_BENCH=%s BIONIC_PORT=%s BIONIC_HALT_PORT=%s '
              'BIONIC_SLIP_PORT=%s' % (name, p[0], p[1],
                                       port_of(serial_of(name), 4)))
    elif cmd == 'wait':
        for ev in follow():
            if ev and ev[1] == name and ev[2].startswith('seated '):
                print(ev[2][len('seated '):])
                return
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main()
