#!/usr/bin/env python3
"""Pins which regress files `bionic-bench.py regress` runs for a board,
and that a sample which ends is checked against its golden file.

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
                         ['ns32081/bench/regress.toml'])

    def test_chip_in_several_files(self):
        self.assertEqual(files('V30', 'P8086'),
                         ['i80186/bench/regress.toml',
                          'i8086/bench/regress.toml',
                          'v30/bench/regress.toml'])


class Ending:
    """A board whose sample prints |text| and ends."""
    def __init__(self, text):
        self.text = text

    def go(self, **_):
        return 'prompt', self.text.replace('\n', '\r\n').encode(), []


class Golden(unittest.TestCase):
    def test_sample_that_ends(self):
        how = {'golden': 'samples/arith/arith_ffp.golden'}
        with open(os.path.join(PROJ, how['golden'])) as f:
            text = f.read()
        self.assertTrue(rg._drive_sample(Ending('G\n' + text), how)[0])
        wrong = text.replace('3EAAAAAA', '3EAAAAAB')
        self.assertFalse(rg._drive_sample(Ending('G\n' + wrong), how)[0])


if __name__ == '__main__':
    unittest.main()
