#!/usr/bin/env python3
"""Fetch Minix 2.0.4 for the 8086 board, and the runner's CPU.

    debugger/i8086/tools/minix2-fetch.py DIR

Downloads the 8086 distribution of Minix 2.0.4 into DIR (kept, so later
runs work offline), checks each file's sha256, and makes DIR/venv, a
Python with unicorn 2.1.4 for minix2-run.py, installed from PyPI with
pip's hash checking. Writes DIR/.fetched when done.

Minix is Prentice Hall's, under the BSD licence of src/LICENSE in
SYS.TAZ (Copyright (c) 1987, 1997, 2001 Prentice Hall); the files come
from https://www.minix3.org/previous-versions/Intel-2.0.4/, whose
md5list the sha256s below were checked against.
"""
import hashlib
import os
import subprocess
import sys
import urllib.request

MINIX = 'https://www.minix3.org/previous-versions/Intel-2.0.4/'

# (path under MINIX, sha256)
SOURCES = [
    ('i86/ROOT.MNX',
     'bb9c2d1c85af1fcd2129d90c24b9a0d47af3cd69ccc370b052d4bb3ab70a1cc8'),
    ('i86/USR.MNX',
     '781fdc3a7f1644308a27390784e6d416b4f4d3f9b16932917c9a7de3553c943c'),
    ('i86/USR.TAZ',
     'f9aece8466c14c7dafb53e8b3372da616dd61fb418e96132bbe6587394a37cce'),
    ('src/SYS.TAZ',
     '7cdab3fd021ea1c18a4584b65bb84a63ea97890052872b866baebc311b9a9f4a'),
]

# unicorn 2.1.4's wheels for the hosts the benches run on, and its source.
UNICORN = '''unicorn==2.1.4 \\
    --hash=sha256:9d6e6dea140560de4ebd8446661f7ef84a357d428c14a3ef09dacd306ec8c239 \\
    --hash=sha256:bd1fb0c9af5f57e356d8a96928b4fe045b2e18f308ef23b481d5f970008aa722 \\
    --hash=sha256:2a6f738fab5fabffa56af1e7bbf16ea1e91466c342f8dc64f125bd70f36c6b80 \\
    --hash=sha256:d6c93e0f60328d8f4a1792af3f834137a28050fcc2305f2ec01efe8558a9844e \\
    --hash=sha256:00567a70e323f749b419cd86bee4f9115beab7ebba32194581c090cbb7c59cff
'''


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def fetch(top, path, digest):
    out = os.path.join(top, os.path.basename(path))
    if os.path.exists(out) and sha256(out) == digest:
        return
    print('fetch', MINIX + path, flush=True)
    with urllib.request.urlopen(MINIX + path) as r, \
            open(out + '.tmp', 'wb') as f:
        f.write(r.read())
    got = sha256(out + '.tmp')
    if got != digest:
        os.unlink(out + '.tmp')
        sys.exit('%s: sha256 %s, expected %s' % (path, got, digest))
    os.replace(out + '.tmp', out)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__.strip())
    top = sys.argv[1]
    os.makedirs(top, exist_ok=True)
    for path, digest in SOURCES:
        fetch(top, path, digest)

    venv = os.path.join(top, 'venv')
    python = os.path.join(venv, 'bin', 'python')
    if not os.path.exists(python):
        subprocess.run([sys.executable, '-m', 'venv', venv], check=True)
    req = os.path.join(top, 'requirements.txt')
    with open(req, 'w') as f:
        f.write(UNICORN)
    subprocess.run([python, '-m', 'pip', 'install', '--quiet',
                    '--disable-pip-version-check', '--require-hashes',
                    '--only-binary=:all:', '-r', req], check=True)
    open(os.path.join(top, '.fetched'), 'w').close()


if __name__ == '__main__':
    main()
