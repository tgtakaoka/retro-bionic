#!/usr/bin/env python3
"""Fetch the sources of NetBSD 2.0.

    debugger/ns32016/tools/netbsd20-fetch.py DIR

Downloads the four source sets that NetBSD for the BionicNS32016 is
built from into DIR/dl/ (kept, so later runs work offline) and checks
their sha256. netbsd20-build.py unpacks and builds them. Writes
DIR/.fetched when done.

NetBSD is distributed under the BSD license, its compiler and
assembler under the GNU General Public License.
"""
import hashlib
import os
import shutil
import sys
import urllib.error
import urllib.request

URL = 'https://archive.netbsd.org/pub/NetBSD-archive/NetBSD-2.0/source/sets/'
SHA256 = {
    'src.tgz':
        '12552eee4a8c01f701776e3bf8b82c45c90b8e76fa3fb4906f9b2d4b1845d985',
    'gnusrc.tgz':
        '444d63d84c6f810b32c55d36ceb6dc8e545703331d32ad94925be5188efd89d4',
    'sharesrc.tgz':
        'dadc3b4b35b4a760ec9db63ca3ac92f21b76d93817ab337b55fa80a155f0e1ec',
    'syssrc.tgz':
        '31801d2d23f4d3f2a9cf375a416fff3b14a7a8cf73306181062e41e2caf5a5ad',
}


def sha256(path):
    with open(path, 'rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def download(cache, name):
    path = os.path.join(cache, name)
    if os.path.exists(path) and sha256(path) == SHA256[name]:
        return
    url = URL + name
    print('fetch', url, flush=True)
    req = urllib.request.Request(url, headers={'User-Agent': 'netbsd20-fetch'})
    try:
        with urllib.request.urlopen(req) as r, open(path + '.new', 'wb') as f:
            shutil.copyfileobj(r, f)
    except urllib.error.URLError as e:
        sys.exit(f'{url}: {e.reason}')
    if sha256(path + '.new') != SHA256[name]:
        sys.exit(f'{url}: sha256 mismatch')
    os.replace(path + '.new', path)


def main(argv):
    if len(argv) != 1:
        sys.exit(__doc__)
    top = argv[0]
    cache = os.path.join(top, 'dl')
    os.makedirs(cache, exist_ok=True)
    for name in SHA256:
        download(cache, name)
    with open(os.path.join(top, '.fetched'), 'w') as f:
        f.write(''.join(f'dl/{name}\n' for name in SHA256))


if __name__ == '__main__':
    main(sys.argv[1:])
