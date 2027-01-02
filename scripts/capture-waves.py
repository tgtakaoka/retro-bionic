#!/usr/bin/env python3
"""Capture one bus cycle wave on logic1 while driving the board, and
report it in a few lines.

  capture-waves.py CHANNELS.toml SET OUT [--connected] [--probe] [--hex FILE]
                   [--steps N | --feed TEXT | --go]

Arms SET's trigger, drives the board on the bench this session holds,
waits for the capture, saves it as OUT with SET's names and decoders,
opens it in Logic 2, and prints each channel's edge count and where the
activity ends against the window.

How the board is driven: --hex uploads FILE and resets first; then
--steps sends N S commands in one write, --feed runs G, arms, then types TEXT,
--go runs G and halts a second later; with none of them, R resets.

The leads last captured with are kept per bench. When SET's leads
differ, or none are known, it prints the map, or just the moves when
only one or two leads change, and stops; connect them, power cycle, and rerun with --connected.

--probe widens the window to its limit (40 ms for a `long = true`
trigger, else 10 ms) to find where the sequence ends, and writes a
fitting `before` and `after` into SET's trigger; save a probe to a
scratch path, then capture again with the fitted window.
"""

import argparse
import json
import os
import re
import struct
import subprocess
import sys
import time
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from script_loader import load_script  # noqa: E402

la = load_script('la', os.path.join(HERE, 'logic-analyzer.py'))
slp = load_script('slp', os.path.join(HERE, 'saleae-logic-pro.py'))
bc = load_script('bc', os.path.join(HERE, 'bionic-control.py'))
cm = load_script('cm', os.path.join(HERE, 'channels-map.py'))

LEADS = os.path.join(la.RUN_DIR, 'logic1-leads.json')


def known_leads():
    """{channel: lead} last captured with on this bench, or None."""
    try:
        with open(LEADS) as f:
            seen = json.load(f)
    except (OSError, ValueError):
        return None
    if seen.get('bench') != os.environ.get('BIONIC_BENCH'):
        return None
    return {int(ch): lead for ch, lead in seen['leads'].items()}


def keep_leads(leads):
    os.makedirs(la.RUN_DIR, exist_ok=True)
    with open(LEADS, 'w') as f:
        json.dump({'bench': os.environ.get('BIONIC_BENCH'), 'leads': leads}, f)


def digital_edges(path):
    """{name: (initial level, [edge sample]), ...} and the sample rate of
    a saved capture's digital channels."""
    z = zipfile.ZipFile(path)
    meta = json.loads(z.read('meta.json'))['data']
    rate = meta['legacySettings']['sampleRate']['digital']
    names = {r['channel']['deviceChannel']: r.get('name')
             for r in meta['rowsSettings']
             if r.get('channel', {}).get('type') == 'Digital'}
    out = {}
    for b in json.loads(z.read('meta.json'))['binData']:
        if b.get('type') != 'Digital':
            continue
        d = z.read(b['file'].lstrip('./'))
        # Each trim position, start then end, is there only when its flag is.
        p = 0x29
        for _ in range(2):
            p += 9 if d[p] else 1
        chunks = struct.unpack_from('<Q', d, p)[0]
        p, edges, first = p + 8, [], None
        for _ in range(chunks):
            start, end = struct.unpack_from('<QQ', d, p)
            level = d[p + 16]
            size = struct.unpack_from('<Q', d, p + 18)[0]
            p += 26
            if first is None:
                first = level
            elif first ^ (len(edges) & 1) != level:
                edges.append(start)
            q, t = p, start
            while q < p + size:
                b0 = d[q]
                q += 1
                v, more = b0 & 0x3f, b0 & 0x40
                while more:
                    b0 = d[q]
                    q += 1
                    v, more = v << 7 | b0 & 0x7f, b0 & 0x80
                t += v + 1
                edges.append(t)
            if edges and edges[-1] >= end + 1:
                edges.pop()
            p += size
        out[names.get(b['deviceChannel'], 'ch%d' % b['deviceChannel'])] = (first, edges)
    return out, rate


def summary(path, trigger_name, before, after):
    """Print where the bus activity runs, clocks aside, against the window;
    return its end in microseconds after the trigger."""
    chans, rate = digital_edges(path)
    us = 1e6 / rate
    t0 = chans[trigger_name][1][0] if chans[trigger_name][1] else 0
    lo, hi = t0 - before * rate - 1, t0 + after * rate + 1
    inside = {n: [t for t in e if lo <= t <= hi] for n, (_, e) in chans.items()}
    counts = sorted(len(e) for e in inside.values())
    busy = 5 * max(counts[len(counts) // 2], 1)
    active = [e for e in inside.values() if e and len(e) <= busy]
    first = min(e[0] for e in active)
    last = max(e[-1] for e in active)
    print('window  -%.1f +%.1f us' % (before * 1e6, after * 1e6))
    print('active  %+.1f .. %+.1f us (clocks aside)' % ((first - t0) * us, (last - t0) * us))
    print('edges   ' + ' '.join('%s %d' % (n, len(e)) for n, e in inside.items()))
    # A running CPU fills the window: then its quiet lines, the trigger's
    # and other strobes such as interrupts, mark where the sequence ends.
    if (first - t0) * us < 1 - before * 1e6 and (last - t0) * us > after * 1e6 - 1:
        quiet = [n for n, e in inside.items()
                 if e and (n == trigger_name or len(e) <= counts[len(counts) // 2] // 20)]
        last = max(inside[n][-1] for n in quiet)
        print('%s end %+.1f us' % ('/'.join(quiet), (last - t0) * us))
    return (first - t0) * us, (last - t0) * us


def fit(path, name, start, end, before):
    """Write a window around activity from `start` to `end` microseconds
    into [name]'s trigger line: 5 us of margin before its start, 5% but at
    least 6 us after its end to show the CPU parked, two significant
    digits. A start at the window's edge, as a running CPU's, keeps
    `before`."""
    after = float('%.2g' % (max(end * 1.05, end + 6) * 1e-6))
    with open(path) as f:
        lines = f.read().split('\n')
    head = lines.index('[%s]' % name)
    i = next(i for i in range(head + 1, len(lines))
             if lines[i].startswith('trigger') or lines[i].startswith('['))
    if not lines[i].startswith('trigger'):
        sys.exit('[%s] has no trigger line' % name)
    text = ('%ge-6' % round(after * 1e6, 6) if after < 1e-3
            else '%ge-3' % round(after * 1e3, 6))
    line = re.sub(r'after = [^ ,}]+', 'after = ' + text, lines[i])
    if start > 1 - before * 1e6:
        lead = float('%.2g' % (max(0, -start) + 5))
        line = re.sub(r'before = [^ ,}]+', 'before = %ge-6' % lead, line)
    lines[i] = line
    with open(path, 'w') as f:
        f.write('\n'.join(lines))
    print('fitted  ' + line)


def main():
    a = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    a.add_argument('channels')
    a.add_argument('set')
    a.add_argument('out')
    a.add_argument('--connected', action='store_true')
    a.add_argument('--probe', action='store_true')
    a.add_argument('--hex')
    g = a.add_mutually_exclusive_group()
    g.add_argument('--steps', type=int)
    g.add_argument('--feed')
    g.add_argument('--go', action='store_true')
    o = a.parse_args()

    trigger, _ = la.load_capture(o.channels, o.set)
    if trigger is None:
        sys.exit('[%s] has no trigger' % o.set)
    names = la.load_channels(o.channels, o.set)
    leads = la.load_leads(o.channels, o.set)
    old = known_leads()
    pins = lambda m: {ch: lead['pin'] for ch, lead in m.items()}
    if not o.connected and (old is None or pins(old) != pins(leads)):
        moves = None if old is None else [ch for ch in set(leads) | set(old)
                                          if leads.get(ch, {}).get('pin') != old.get(ch, {}).get('pin')]
        # One or two moves read best as a diff; more as the whole map.
        cm.print_map(o.channels, o.set, leads, old if moves and len(moves) <= 2 else None)
        print('\nconnect these leads, power cycle, then rerun with --connected')
        sys.exit(3)
    before = trigger.get('before', 20e-6)
    if o.probe:
        trigger['after'] = trigger.get('limit', la.MAX_WINDOW) - before - 1e-6
    after = trigger.get('after', 200e-6)

    subprocess.run([os.path.join(HERE, 'bionic-bench.py'), 'lock', 'logic1'],
                   capture_output=True)
    board = bc.Board.open()
    try:
        if o.hex:
            board.upload_file(o.hex)
            board.send(b'R')
        logic = la.SaleaeLogicPro16()
        if o.feed is not None:
            # Arm after G, so an interrupt the program raises as it
            # starts does not fire the trigger before the typing.
            board._write(b'G\r')
            time.sleep(0.5)
        handle = logic.start_capture(list(names), **trigger)
        time.sleep(1.0)
        if o.steps:
            board.send(b'S' * o.steps, wait=5.0, idle=1.0)
        elif o.feed is not None:
            board.send(o.feed.encode().decode('unicode_escape'), wait=3.0, idle=1.5)
            bc.abort()
        elif o.go:
            board._write(b'G\r')
            time.sleep(1.0)
            bc.abort()
        else:
            board.send(b'R')
        logic.wait_capture(handle)
        slp.save_named(logic, handle, o.channels, o.set, o.out)
        keep_leads(leads)
    finally:
        board.close()
    print(o.out)
    start, end = summary(o.out, names[trigger['trigger']], before, after)
    if o.probe:
        fit(o.channels, o.set, start, end, before)


if __name__ == '__main__':
    main()
