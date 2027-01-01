#!/usr/bin/env python3
"""Pins what scripts/bionic-control.py reads out of the debugger's replies.

    python3 -m unittest discover -s test/scripts
"""
import os
import subprocess
import sys
import threading
import time
import unittest
from unittest import mock

PROJ = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
sys.path.insert(0, os.path.join(PROJ, 'scripts'))
from script_loader import load_script  # noqa: E402

bc = load_script('bc', os.path.join(PROJ, 'scripts', 'bionic-control.py'))

# O's listing with drives mounted (disk_drives.cpp printDrive, then
# disk_image.cpp printCache), with none, and on a target without a disk.
MOUNTED = '''Disk? 
  A    hd8       i8080/cpm80a.dsk
  B    hd8       i8080/cpm80b.dsk 0.3 MB cached
  rk0  rk05      dcj11/unix_v6.dsk+512K cached
  cache 8.0 MB write-through
> '''
NONE = '''Disk? 
  no disk mounted
  cache off
> '''
NO_DISK = '''Disk? 
?no disk
> '''


class DrivesOf(unittest.TestCase):
    def test_mounted(self):
        self.assertEqual(bc.drives_of(MOUNTED), ['A', 'B', 'rk0'])

    def test_none_mounted(self):
        self.assertEqual(bc.drives_of(NONE), [])

    def test_no_disk(self):
        self.assertEqual(bc.drives_of(NO_DISK), [])


class RunBeside(unittest.TestCase):
    def setUp(self):
        fd, self.out = os.pipe()
        os.set_blocking(fd, False)
        self.addCleanup(os.close, self.out)
        self.board = bc.Board(fd)
        self.addCleanup(self.board.close)

    def test_reads_while_the_program_runs(self):
        def console():
            for c in b'0123':
                os.write(self.out, bytes([c]))
                time.sleep(0.1)
        t = threading.Thread(target=console)
        with mock.patch.object(bc, 'mirror') as mirror:
            t.start()
            status, text = self.board.run_beside(['sh', '-c', 'sleep 1; exit 3'])
            t.join()
        self.assertEqual((status, text), (3, '0123'))
        self.assertEqual([c.args[0] for c in mirror.call_args_list], [b'0', b'1', b'2', b'3'])

    def test_timeout_kills_the_program(self):
        t0 = time.time()
        with self.assertRaises(subprocess.TimeoutExpired):
            self.board.run_beside(['sleep', '30'], timeout=0.2)
        self.assertLess(time.time() - t0, 5)


if __name__ == '__main__':
    unittest.main()
