#!/usr/bin/env python3
"""Logic analyzer interface, and the one implementation we have.

A LogicAnalyzer exports the capture it left open as a CSV, its `Channel N`
columns relabeled per a checked-in samples/<target>/bench/channels.toml
set -- nothing board- or architecture-specific, and no live dependency
on any particular analyzer's own preset format at report time.

    logic-analyzer.py CHANNELS.toml SET_NAME

exports the capture the last start_capture() left open that way and
prints the CSV's path. A channel is sampled digital unless its entry has
`analog = [high, low]`, the volts its row spans, and then digital as well
only with `digital = true`; analog channels go to analog.csv beside
digital.csv. A capture keeps at most MAX_WINDOW seconds (LONG_WINDOW
for a trigger with `long = true`), and one that never triggers is
stopped and never exported: an untriggered capture's export once filled
the disk.
Environment: BIONIC_RUN_DIR (default /tmp/bionic-bench) for exported
files, BIONIC_LOGIC to pick the analyzer, BIONIC_LOGIC_MCP (default the
analyzer's `mcp`, else http://127.0.0.1:10530) for Logic 2's MCP server,
BIONIC_LOGIC_CONFIG for its config file holding presets.
"""
import csv
import json
import os
import re
import shutil
import sys
import tomllib
import urllib.request
from abc import ABC, abstractmethod

RUN_DIR = os.environ.get('BIONIC_RUN_DIR', '/tmp/bionic-bench')
os.makedirs(RUN_DIR, exist_ok=True)
# The longest capture, before plus after the trigger, in seconds; a
# table's trigger may allow up to LONG_WINDOW with `long = true`, for an
# echo sample's whole reply.
MAX_WINDOW = 10e-3
LONG_WINDOW = 40e-3
# How long finish_capture() waits for the trigger, in seconds.
TRIGGER_WAIT = 60
# Logic 2 rejects a sample rate a channel set cannot take with the list
# of the (digital, analog) rate pairs it can: asking with this one reads
# the list. On the Logic Pro 16 the fastest digital rate falls with the
# channel count, 500 MS/s up to 6, 250 up to 12, 125 for more, and the
# analog channels trade against it.
NO_RATE = 1
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bionic_benches as bench  # noqa: E402


def analyzer():
    """(name, attributes) of the logic analyzer to use: BIONIC_LOGIC names
    one, else the one this session holds, else the only one. Each is a
    resource added with `bionic-bench.py add NAME kind=logic mcp=URL`; exits if
    another session holds it."""
    found = bench.resources(kind='logic')
    if not found:
        return None, {}
    name = bench.pick(list(found), 'BIONIC_LOGIC')
    if name is None:
        sys.exit('more than one logic analyzer: lock one '
                 '(`scripts/bionic-bench.py lock NAME`) or set BIONIC_LOGIC')
    bench.check(name)
    return name, found.get(name, {})


def load_leads(path, name):
    """{channel index: {'pin': Bionic Connector pin, 'signal': label}} from
    channels.toml's [name] table, whose other keys are not channels."""
    with open(path, 'rb') as f:
        table = tomllib.load(f).get(name, {})
    return {int(k): v for k, v in table.items() if k.isdigit()}


def load_channels(path, name):
    """{channel index: label} from channels.toml's [name] table."""
    return {ch: lead['signal'] for ch, lead in load_leads(path, name).items()}


def load_analog(path, name):
    """{channel index: (high, low) volts} of the [name] table's channels
    sampled analog."""
    return {ch: tuple(lead['analog']) for ch, lead in load_leads(path, name).items()
            if 'analog' in lead}


def load_dual(path, name):
    """Channel indices of the [name] table sampled analog and digital."""
    return {ch for ch, lead in load_leads(path, name).items()
            if 'analog' in lead and lead.get('digital')}


def load_capture(path, name):
    """The [name] table's capture settings by channel index: its trigger,
    a dict of start_capture() arguments or None, and its Simple Parallel
    decoders as [(data channels, clock channel, edge)]. Settings name
    signals; a trigger's `when` holds other signals "high" or "low", its
    `before`/`after` keep that many seconds around it, `glitch` drops
    the trigger channel's pulses shorter than that many seconds (a
    channel's own `glitch` does the same for that channel), and
    `rate = { digital = ..., analog = ... }` caps the sample rates (S/s)
    when the fastest pair overruns the USB link."""
    with open(path, 'rb') as f:
        table = tomllib.load(f).get(name, {})
    index = {v['signal']: int(k) for k, v in table.items() if k.isdigit()}
    t = table.get('trigger')
    trigger = None
    if t:
        trigger = {'trigger': index[t['signal']], 'edge': t.get('edge', 'rise'),
                   'linked': [(index[s], v) for s, v in t.get('when', {}).items()],
                   'min_width': t.get('min_width'), 'max_width': t.get('max_width')}
        trigger.update({k: t[k] for k in ('before', 'after', 'glitch') if k in t})
        if t.get('long'):
            trigger['limit'] = LONG_WINDOW
        if 'rate' in t:
            trigger['rates'] = (t['rate'].get('digital'), t['rate'].get('analog'))
        trigger['filters'] = sorted((int(k), v['glitch']) for k, v in table.items()
                                    if k.isdigit() and 'glitch' in v)
        trigger['analog'] = sorted(load_analog(path, name))
        trigger['dual'] = sorted(load_dual(path, name))
    parallel = [([index[d] for d in p['data']], index[p['clock']], p.get('edge', 'rise'))
                for p in table.get('parallel', [])]
    return trigger, parallel


def _relabel(path, channels):
    """Rewrite `Channel N` header columns in a captured CSV in place."""
    if not os.path.exists(path):
        return
    rows = list(csv.reader(open(path)))
    header = [channels.get(int(c.split()[-1]), c) if c.startswith('Channel ') else c
              for c in rows[0]]
    with open(path, 'w', newline='') as f:
        csv.writer(f).writerows([header] + rows[1:])


class LogicAnalyzer(ABC):
    @abstractmethod
    def export_capture(self, channels_path, set_name, directory=os.path.join(RUN_DIR, 'logic')):
        """Export the capture left open as a CSV, `Channel N` columns
        renamed per channels_path's [set_name] table; returns the CSV path."""

    @abstractmethod
    def preset_channels(self, preset):
        """Channel names from a capture preset, as {channel index: name}."""

    @abstractmethod
    def start_capture(self, channels, trigger, edge='rise', before=20e-6,
                      after=200e-6, glitch=None):
        """Arm a capture of |channels| that triggers on |trigger|'s |edge|
        ('rise' or 'fall') and keeps |before|/|after| seconds around it,
        ignoring trigger pulses shorter than |glitch| seconds, after closing
        the capture the last one left open. Returns a handle for
        finish_capture()."""

    @abstractmethod
    def finish_capture(self, handle, directory):
        """Wait for the capture and export its channels as a CSV with
        `Channel N` columns; returns the CSV path. A capture that never
        triggers is stopped instead and raises RuntimeError. The capture
        stays open for a look until the next start_capture()."""


class SaleaeLogicPro16(LogicAnalyzer):
    """Talks to the Logic 2 desktop app's MCP server."""

    def __init__(self, mcp_url=None, config_path=None):
        self.mcp_url = mcp_url or os.environ.get('BIONIC_LOGIC_MCP')
        if not self.mcp_url:
            self.mcp_url = analyzer()[1].get('mcp', 'http://127.0.0.1:10530')
        self.config_path = config_path or os.environ.get(
                'BIONIC_LOGIC_CONFIG', os.path.expanduser('~/.config/Logic/config.json'))

    def _mcp(self, name, args, timeout=120):
        req = urllib.request.Request(
                self.mcp_url, method='POST',
                headers={'Content-Type': 'application/json',
                         'Accept': 'application/json, text/event-stream'},
                data=json.dumps({'jsonrpc': '2.0', 'id': 1, 'method': 'tools/call',
                                 'params': {'name': name, 'arguments': args}}).encode())
        with urllib.request.urlopen(req, timeout=timeout) as r:
            body = r.read().decode()
        for line in body.splitlines():
            if line.startswith('data: '):
                body = line[6:]
        return json.loads(body)

    def export_capture(self, channels_path, set_name, directory=os.path.join(RUN_DIR, 'logic')):
        # Never probe ids: a wrong one may be someone's long session.
        opened = self._open()
        if opened is None:
            sys.exit('no capture left open by start_capture')
        path = self._export(opened['id'], opened['channels'], directory,
                            opened.get('analog', []))
        names = load_channels(channels_path, set_name)
        _relabel(path, names)
        _relabel(os.path.join(directory, 'analog.csv'), names)
        print('capture id %d -> %s' % (opened['id'], path))
        return path

    def _export(self, handle, channels, directory, analog=()):
        shutil.rmtree(directory, ignore_errors=True)
        chosen = {'digitalChannels': channels}
        if analog:
            chosen['analogChannels'] = list(analog)
        self._call('export_raw_data_csv', {
            'captureId': handle, 'directory': directory, 'analogDownsampleRatio': 1,
            'logicChannels': chosen})
        return os.path.join(directory, 'digital.csv')

    def _call(self, name, args, timeout=120):
        try:
            res = self._mcp(name, args, timeout)
        except (OSError, ValueError) as e:
            # Logic 2 away, a timeout or a garbled reply: callers handle
            # RuntimeError, so a recording goes on without its capture.
            raise RuntimeError('%s: %s' % (name, e)) from e
        text = json.dumps(res)
        if '"isError": true' in text:
            raise RuntimeError('%s: %s' % (name, text[:300]))
        return text

    # The capture left open, {"id": n, "channels": [...], "analog": [...]},
    # so the next start can close it and an export knows what to take.
    OPEN_ID = os.path.join(RUN_DIR, 'logic-open-capture.json')

    def _open(self):
        try:
            return json.load(open(self.OPEN_ID))
        except (OSError, ValueError):
            return None

    def _close_open(self):
        opened = self._open()
        if opened is None:
            return
        try:
            self._call('close_capture', {'captureId': opened['id']})
        except RuntimeError:
            pass                        # closed by hand in the app
        os.remove(self.OPEN_ID)

    def _rates(self, device):
        """The (digital, analog) sample rate pairs Logic 2 allows for
        device's channels, analog 0 when it has none."""
        probe = dict(device, digitalSampleRate=NO_RATE)
        if 'analogChannels' in device['logicChannels']:
            probe['analogSampleRate'] = NO_RATE
        try:
            res = self._mcp('start_capture', {
                    'captureConfiguration': {'manualCaptureMode': {}},
                    'logicDeviceConfiguration': probe})
        except (OSError, ValueError) as e:
            raise RuntimeError('start_capture: %s' % e) from e
        text = ''.join(c.get('text', '') for c in
                       res.get('result', {}).get('content', []))
        m = re.search(r'captureId\\*"?\s*:\s*(\d+)', text)
        if m:   # taken after all: it would run until stopped
            for op in ('stop_capture', 'close_capture'):
                self._call(op, {'captureId': int(m.group(1))})
            raise RuntimeError('start_capture: %d S/s taken, no rates listed'
                               % NO_RATE)
        pairs = []
        for m in re.finditer(r'\{[^{}]*\}', text):
            rate = json.loads(m.group(0))
            pairs.append((rate.get('digital', 0), rate.get('analog', 0)))
        if not pairs:
            raise RuntimeError('start_capture: no sample rates in %s' % text[:300])
        return pairs

    def _fastest(self, device, rates=None):
        """Set device's fastest sample rates: the analog one first when it
        has analog channels, then the digital one beside it; |rates| =
        (digital, analog) caps either, None for no cap."""
        pairs = self._rates(device)
        if rates:
            cap_d, cap_a = rates
            pairs = [(d, a) for d, a in pairs
                     if (cap_d is None or d <= cap_d) and (cap_a is None or a <= cap_a)]
            if not pairs:
                raise RuntimeError('start_capture: no sample rates under %s' % (rates,))
        if 'analogChannels' in device['logicChannels']:
            device['analogSampleRate'], device['digitalSampleRate'] = max(
                    (a, d) for d, a in pairs)
        else:
            device['digitalSampleRate'] = max(d for d, _ in pairs)

    def start_capture(self, channels, trigger, edge='rise', before=20e-6,
                      after=200e-6, glitch=None, linked=(), min_width=None,
                      max_width=None, limit=MAX_WINDOW, analog=(), dual=(),
                      rates=None, filters=()):
        analyzer()
        if before + after > min(limit, LONG_WINDOW):
            raise RuntimeError('start_capture: %g s window over the %g s limit'
                               % (before + after, min(limit, LONG_WINDOW)))
        self._close_open()
        # The 3.3V threshold: the default one reads ringing as extra pulses.
        digital = ((set(channels) - set(analog)) | set(dual) | {trigger}
                   | {ch for ch, _ in linked})
        device = {'digitalThresholdVolts': 3.3,
                  'logicChannels': {'digitalChannels': sorted(digital)}}
        if analog:
            device['logicChannels']['analogChannels'] = sorted(analog)
        self._fastest(device, rates)
        widths = dict(filters)
        if glitch:
            widths[trigger] = glitch
        if widths:
            device['glitchFilters'] = [{'channelIndex': ch, 'pulseWidthSeconds': s}
                                       for ch, s in sorted(widths.items())]
        mode = {'triggerChannelIndex': trigger,
                'triggerType': {'rise': 1, 'fall': 2, 'pulse_high': 3, 'pulse_low': 4}[edge],
                'afterTriggerSeconds': after,
                'trimDataSeconds': before}  # kept before the trigger
        if linked:
            mode['linkedChannels'] = [{'channelIndex': ch, 'state': {'low': 1, 'high': 2}[v]}
                                      for ch, v in linked]
        if min_width is not None:
            mode['minPulseWidthSeconds'] = min_width
        if max_width is not None:
            mode['maxPulseWidthSeconds'] = max_width
        text = self._call('start_capture', {
            'captureConfiguration': {'digitalCaptureMode': mode},
            'logicDeviceConfiguration': device})
        m = re.search(r'captureId\\*"?\s*:\s*(\d+)', text)
        if not m:
            raise RuntimeError('start_capture: no capture id in %s' % text[:300])
        handle = int(m.group(1))
        with open(self.OPEN_ID, 'w') as f:
            json.dump({'id': handle,
                       'channels': device['logicChannels']['digitalChannels'],
                       'analog': sorted(analog)}, f)
        return handle

    def wait_capture(self, handle):
        """Wait for the capture to trigger and fill; one that never
        triggers is stopped instead and raises RuntimeError."""
        try:
            self._call('wait_capture', {'captureId': handle}, timeout=TRIGGER_WAIT)
        except RuntimeError:
            # Untriggered, it would grow until stopped: stop, never export.
            try:
                self._call('stop_capture', {'captureId': handle})
            except RuntimeError:
                pass
            raise

    def add_parallel(self, handle, parallel):
        """Add a Simple Parallel decoder per (data channels, clock, edge)."""
        for data, clock, edge in parallel:
            settings = {'D%d' % i: {'numberValue': ch} for i, ch in enumerate(data)}
            settings['Clock'] = {'numberValue': clock}
            settings['Clock State'] = {'stringValue': {
                'rise': 'Rising edge', 'fall': 'Falling edge', 'dual': 'Dual edge'}[edge]}
            self._call('add_analyzer', {'captureId': handle, 'analyzerName': 'Simple Parallel',
                                        'settings': settings})

    def save_capture(self, handle, path):
        self._call('save_capture', {'captureId': handle, 'filepath': os.path.abspath(path)})

    def show_saved(self, path):
        """Close the capture left open and open the saved one in its
        place, for a look; the next start_capture() closes it."""
        opened = self._open()
        self._close_open()
        text = self._call('load_capture', {'filepath': os.path.abspath(path)})
        m = re.search(r'captureId\\*"?\s*:\s*(\d+)', text)
        if m and opened:
            with open(self.OPEN_ID, 'w') as f:
                json.dump({'id': int(m.group(1)), 'channels': opened['channels'],
                           'analog': opened.get('analog', [])}, f)

    def finish_capture(self, handle, directory):
        self.wait_capture(handle)
        opened = self._open()
        channels = opened['channels'] if opened and opened['id'] == handle else None
        if channels is None:
            raise RuntimeError('finish_capture: capture %d not the one left open' % handle)
        return self._export(handle, channels, directory, opened.get('analog', []))

    def preset_channels(self, preset):
        """Channel names from a Logic 2 preset, as {channel index: name}.

        Logic exports a CSV headed "Channel N", never the names, and the MCP has
        no way to load a preset -- but the preset file holds the mapping, so read
        it and label the columns from it.

        Treat the result as a starting point, not as truth: the file records how
        the probes were named, not where they are now. A lead moved on the bench
        leaves the preset stale, and a mislabelled trace is worse than an
        unlabelled one. Confirm against which channels actually carry activity.
        """
        try:
            cfg = json.load(open(self.config_path))
        except (OSError, ValueError):
            return {}
        for p in cfg.get('presets', []):
            if p.get('presetName') != preset:
                continue
            out = {}
            for row in p.get('rowsSettings', []):
                if row.get('type') == 'channel' and row.get('name'):
                    ch = row.get('channel', {}).get('deviceChannel')
                    if ch is not None:
                        out.setdefault(int(ch), row['name'])
            return out
        return {}


def main():
    a = sys.argv[1:]
    if len(a) >= 2:
        print(SaleaeLogicPro16().export_capture(a[0], a[1]))
    else:
        sys.exit('usage: %s CHANNELS.toml SET_NAME' % os.path.basename(sys.argv[0]))


if __name__ == '__main__':
    main()
