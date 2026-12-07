#!/usr/bin/env python3
"""Pins how scripts/bionic_benches.py finds each Teensy's serial ports.

    python3 -m unittest discover -s test/scripts
"""
import json
import os
import plistlib
import sys
import unittest

PROJ = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
sys.path.insert(0, os.path.join(PROJ, 'scripts'))
import bionic_benches as bench  # noqa: E402

BY_ID = '/dev/serial/by-id/usb-Teensyduino_%s_Serial_%s-if0%d'
# bench2's Teensy in `ioreg -r -c IOUSBHostDevice -a -l` on macOS 27.2.1,
# running and in HalfKay, as JSON cut to the keys that place each node.
HERE = os.path.dirname(__file__)
IOREG = os.path.join(HERE, 'ioreg_teensy.json')
HALFKAY = os.path.join(HERE, 'ioreg_halfkay.json')


def plist(node):
    if isinstance(node, list):
        return [plist(n) for n in node]
    if isinstance(node, dict):
        return {('IORegistryEntryChildren' if k == 'children' else k):
                plist(v) for k, v in node.items()}
    return node


def ioreg(*serials):
    """The running dump with one Teensy per serial, as plist bytes."""
    with open(IOREG) as f:
        text = f.read()
    devices = [d for s in serials
               for d in json.loads(text.replace('7663820', s))]
    return plistlib.dumps(plist(devices))


class ByIdPorts(unittest.TestCase):
    def test_two_benches(self):
        paths = [BY_ID % ('Triple', '10496770', n) for n in (0, 2, 4)] + \
                [BY_ID % ('Dual', '7663820', n) for n in (0, 2)] + \
                ['/dev/serial/by-id/usb-FTDI_FT232R_A123-if00-port0']
        self.assertEqual(bench.by_id_ports(paths), {
            '10496770': {n: BY_ID % ('Triple', '10496770', n)
                         for n in (0, 2, 4)},
            '7663820': {n: BY_ID % ('Dual', '7663820', n) for n in (0, 2)}})


class IoregPorts(unittest.TestCase):
    def test_one_bench(self):
        self.assertEqual(bench.ioreg_ports(ioreg('7663820')), {
            '7663820': {0: '/dev/cu.usbmodem76638201',
                        2: '/dev/cu.usbmodem76638203',
                        4: '/dev/cu.usbmodem76638205'}})

    def test_two_benches(self):
        found = bench.ioreg_ports(ioreg('10496770', '7663820'))
        self.assertEqual(sorted(found), ['10496770', '7663820'])
        self.assertEqual(found['10496770'][4], '/dev/cu.usbmodem104967705')

    def test_halfkay(self):
        self.assertFalse(bench.ioreg_halfkay(ioreg('7663820')))
        with open(HALFKAY) as f:
            halfkay = plistlib.dumps(plist(json.load(f)))
        self.assertEqual(bench.ioreg_ports(halfkay), {})
        self.assertTrue(bench.ioreg_halfkay(halfkay))

    def test_nothing(self):
        self.assertEqual(bench.ioreg_ports(b''), {})
        self.assertFalse(bench.ioreg_halfkay(b''))


if __name__ == '__main__':
    unittest.main()
