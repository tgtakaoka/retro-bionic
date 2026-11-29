#!/usr/bin/env python3
"""Fetch the third-party files the CP/M-86 disks are built from.

    debugger/i8086/tools/cpm86-fetch.py DIR

Downloads each archive below into DIR/dl/ (kept, so later runs work
offline), checks its sha256, and extracts the listed files: CPM.SYS
into DIR/, A:'s user 0 files, the system and DRI's BASICs, into DIR/a/,
DRI's C for user 1 into DIR/a1/, Aztec C86 for user 2 into DIR/a2/,
and the B: files into DIR/b/, each emptied first. Writes DIR/.fetched
when done. pbasic86.zip is imploded, which Python's
zipfile cannot read, so it takes Info-ZIP's unzip.

DRI's come from http://www.cpm.z80.de/download/ (see
http://www.cpm.z80.de/license.html); Manx's Aztec C86 3.2d, whose
8087 library DRI's C lacks, from the Aztec C museum. Aztec's headers
share names with DRI C's, so each C has a user of its own.
"""
import hashlib
import os
import shutil
import subprocess
import sys
import urllib.error
import urllib.request
import zipfile

CPM = 'http://www.cpm.z80.de/download/'
AZTEC = 'AZCPM32d/'

# (URL, sha256, {member: subdirectory of DIR})
SOURCES = [
    (CPM + 'CPM-86.zip',
     'be13110cc8706e15a6061a07b866383113c67874474937802bf90f01d5bf3017',
     {'V1-1R/D2/CPM.SYS': '',
      # ASM86 reads an INCLUDE from its source's drive.
      'V1-1R/D2/8087.LIB': 'b',
      **{'V1-1R/D2/' + n: 'a' for n in (
          'ASM86.CMD', 'DDT86.CMD', 'ED.CMD', 'GENCMD.CMD', 'HELP.CMD',
          'HELP.HLP', 'PIP.CMD', 'STAT.CMD', 'SUBMIT.CMD')}}),
    (CPM + 'cbasic86.zip',
     '8c3d2d75311aea4ec02b080aad28e94192c016653acfd81a399ee29e8013e23d',
     {n: 'a' for n in ('CB86.CMD', 'CB86.OR1', 'CB86.OR2', 'CB86.OR3',
                       'CB86.L86')}),
    (CPM + 'pbasic86.zip',
     'e14abc10536dd2eb08f5f694dc6d926588f59056a12aa178fc13694395d822a7',
     {'BASIC.CMD': 'a'}),
    # DRC 1.11; DISK3's LINK86 1.4 links its objects, CBASIC's 1.02 does not,
    # so it goes in user 0 for CBASIC, and the Makefile puts it in user 1 too.
    (CPM + 'drc_86.zip',
     '136916513514e7aca68698688d5a0c2f7459e17d237d068270605db07e307f33',
     {**{'V1-11/DISK1/' + n: 'a1' for n in (
         'DRC.CMD', 'DRC860.CMD', 'DRC861.CMD', 'DRC862.CMD', 'DRCRPP.CMD',
         'R.CMD', 'DRC.ERR', 'CTYPE.H', 'ERRNO.H', 'PORTAB.H', 'SETJMP.H',
         'STDIO.H')},
      'V1-11/DISK2/CLEARS.L86': 'a1',
      'V1-11/DISK3/LINK86.CMD': 'a',
      'V1-11/DISK3/RASM86.CMD': 'a1'}),
    ('https://www.aztecmuseum.ca/AZCPM32d.zip',
     'be4148b5dc4a6e598bad5d848d6f5568f5ed501bd137025eb77dc0e951a2f428',
     {**{AZTEC + 'CMD/' + n: 'a2' for n in ('CC.CMD', 'AS.CMD', 'LN.CMD')},
      **{AZTEC + 'LIB/' + n: 'a2' for n in ('C.LIB', 'M.LIB', 'M87.LIB',
                                            'M87S.LIB')},
      **{AZTEC + 'INCLUDE/' + n: 'a2' for n in (
          'ASSERT.H', 'CTYPE.H', 'ERRNO.H', 'FCNTL.H', 'IO.H', 'LIBC.H',
          'MATH.H', 'MEMORY.H', 'SETJMP.H', 'SIGNAL.H', 'STDIO.H',
          'TIME.H')}}),
]


def download(url, sha, cache):
    path = os.path.join(cache, url.rsplit('/', 1)[1])
    if os.path.exists(path):
        with open(path, 'rb') as f:
            data = f.read()
        if hashlib.sha256(data).hexdigest() == sha:
            return path
    print('fetch', url)
    req = urllib.request.Request(url, headers={'User-Agent': 'cpm86-fetch'})
    try:
        with urllib.request.urlopen(req) as r:
            data = r.read()
    except urllib.error.URLError as e:
        sys.exit(f'{url}: {e.reason}')
    if hashlib.sha256(data).hexdigest() != sha:
        sys.exit(f'{url}: sha256 mismatch')
    with open(path, 'wb') as f:
        f.write(data)
    return path


def extract(path, name):
    with zipfile.ZipFile(path) as z:
        try:
            return z.read(name)
        except KeyError:
            sys.exit(f'{path}: no {name}')
        except NotImplementedError:
            return subprocess.run(['unzip', '-p', path, name], check=True,
                                  stdout=subprocess.PIPE).stdout


def main(argv):
    if len(argv) != 1:
        sys.exit(__doc__)
    top = argv[0]
    cache = os.path.join(top, 'dl')
    os.makedirs(cache, exist_ok=True)
    for sub in {s for _, _, files in SOURCES for s in files.values() if s}:
        shutil.rmtree(os.path.join(top, sub), ignore_errors=True)
    for url, sha, files in SOURCES:
        path = download(url, sha, cache)
        for name, sub in files.items():
            body = extract(path, name)
            out = os.path.join(top, sub)
            os.makedirs(out, exist_ok=True)
            with open(os.path.join(out, name.rsplit('/', 1)[-1]), 'wb') as f:
                f.write(body)
    open(os.path.join(top, '.fetched'), 'w').close()


if __name__ == '__main__':
    main(sys.argv[1:])
