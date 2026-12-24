#!/usr/bin/env python3
"""Pins which regress files `bionic-bench.py regress` runs for a board.

    python3 -m unittest discover -s test/scripts
"""
import os
import sys
import unittest

PROJ = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
sys.path.insert(0, os.path.join(PROJ, 'scripts'))
from script_loader import load_script  # noqa: E402

rg = load_script('rg', os.path.join(PROJ, 'scripts', 'bionic-regress.py'))


def files(chip, board):
    return [f.split('/', 1)[1] for f in rg.files_for(chip, board)]


class FilesFor(unittest.TestCase):
    def test_boards_sharing_a_chip(self):
        self.assertEqual(files('8086', 'P8086'), ['i8086/bench/regress.toml'])
        self.assertEqual(files('8086', 'D8087'), ['i8087/bench/regress.toml'])
        self.assertEqual(files('NS32016', 'NS32016'),
                         ['ns32016/bench/regress.toml'])
        self.assertEqual(files('NS32016', 'NS32081'),
                         ['ns32016/bench/regress.toml',
                          'ns32016/bench/regress_ns32081.toml'])

    def test_chip_in_several_files(self):
        self.assertEqual(files('V30', 'P8086'),
                         ['i80186/bench/regress.toml',
                          'i8086/bench/regress.toml',
                          'v30/bench/regress.toml'])

    def test_cases(self):
        self.assertEqual(rg.cases_of('samples/i8086/bench/regress.toml'),
                         [name for name, _ in rg.CASES])
        self.assertIn('sample:fmandel', rg.cases_of(
                'samples/ns32016/bench/regress_ns32081.toml'))


if __name__ == '__main__':
    unittest.main()
