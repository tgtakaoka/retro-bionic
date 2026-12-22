#!/usr/bin/env python3
"""Print a channels.toml table's lead map as a Markdown table.

  channels-map.py CHANNELS.toml SET [FROM_SET]

Rows go by channel, with each lead's Bionic Connector pin and signal,
then the trigger. With FROM_SET, only the leads that differ from it are
listed, as moves.
"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from script_loader import load_script  # noqa: E402

la = load_script('la', os.path.join(HERE, 'logic-analyzer.py'))


def trigger_line(path, name):
    with open(path, 'rb') as f:
        t = la.tomllib.load(f).get(name, {}).get('trigger')
    if not t:
        return 'no trigger'
    s = '%s %s' % (t['signal'], t.get('edge', 'rise'))
    if 'before' in t or 'after' in t:
        s += ', %g us before, %g us after' % (t.get('before', 0) * 1e6, t.get('after', 0) * 1e6)
    return s


def print_map(path, name, leads, old=None):
    """Print [name]'s leads, or with `old` ({channel: lead}), only the
    leads that differ from it, as moves."""
    print('**[%s]**: trigger %s\n' % (name, trigger_line(path, name)))
    if old is not None:
        print('| ch | from | to | signal |\n|---|---|---|---|')
        for ch in sorted(set(leads) | set(old)):
            n, o = leads.get(ch, {}), old.get(ch, {})
            if n.get('pin') != o.get('pin'):
                print('| %d | %s | %s | %s |' % (ch, o.get('pin', '-'), n.get('pin', '-'),
                                               n.get('signal', '-')))
        return
    print('| ch | pin | signal |\n|---|---|---|')
    for ch in sorted(leads):
        print('| %d | %s | %s |' % (ch, leads[ch]['pin'], leads[ch]['signal']))


def main():
    a = sys.argv[1:]
    if len(a) not in (2, 3):
        sys.exit(__doc__)
    leads = la.load_leads(a[0], a[1])
    if not leads:
        sys.exit('[%s] has no channels' % a[1])
    print_map(a[0], a[1], leads, la.load_leads(a[0], a[2]) if len(a) == 3 else None)

if __name__ == '__main__':
    main()
