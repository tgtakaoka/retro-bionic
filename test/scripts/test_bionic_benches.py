#!/usr/bin/env python3
"""Pins how scripts/bionic_benches.py finds each Teensy's serial ports.

    python3 -m unittest discover -s test/scripts
"""
import os
import sys
import unittest

PROJ = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
sys.path.insert(0, os.path.join(PROJ, 'scripts'))
import bionic_benches as bench  # noqa: E402

BY_ID = '/dev/serial/by-id/usb-Teensyduino_%s_Serial_%s-if0%d'


class ByIdPorts(unittest.TestCase):
    def test_two_benches(self):
        paths = [BY_ID % ('Triple', '10496770', n) for n in (0, 2, 4)] + \
                [BY_ID % ('Dual', '7663820', n) for n in (0, 2)] + \
                ['/dev/serial/by-id/usb-FTDI_FT232R_A123-if00-port0']
        self.assertEqual(bench.by_id_ports(paths), {
            '10496770': {n: BY_ID % ('Triple', '10496770', n)
                         for n in (0, 2, 4)},
            '7663820': {n: BY_ID % ('Dual', '7663820', n) for n in (0, 2)}})


if __name__ == '__main__':
    unittest.main()
