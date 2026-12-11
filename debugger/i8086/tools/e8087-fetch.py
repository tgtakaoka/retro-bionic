#!/usr/bin/env python3
"""Fetch Intel's 8087 emulator E8087 V1.3.

    debugger/i8086/tools/e8087-fetch.py DIR

Downloads the linked OMF-86 module e8087 into DIR/dl/ (kept, so later
runs work offline), checks its sha256, copies it to DIR/ and writes
DIR/.fetched. It is Intel's copyright, so it stays out of the
repository; it comes from Mark Ogden's archive of Intel's development
tools, https://mark-ogden.uk/files/intel/.
"""
import hashlib
import os
import shutil
import sys
import urllib.request

URL = 'https://mark-ogden.uk/files/intel/Intel86/libraries.86/e8087/1.3/e8087'
SHA256 = 'efc9d6abf13ffe5b91be9d14006e12b3f3539b0898a4c1b8dcc4f3692d0f2165'


def main(argv):
    if len(argv) != 1:
        sys.exit(__doc__)
    top = argv[0]
    dl = os.path.join(top, 'dl')
    os.makedirs(dl, exist_ok=True)
    path = os.path.join(dl, 'e8087')
    if not os.path.isfile(path):
        print(f'fetching {URL}')
        with urllib.request.urlopen(URL) as r, open(path + '.part', 'wb') as f:
            shutil.copyfileobj(r, f)
        os.replace(path + '.part', path)
    with open(path, 'rb') as f:
        digest = hashlib.sha256(f.read()).hexdigest()
    if digest != SHA256:
        sys.exit(f'{path}: sha256 {digest}, expected {SHA256}')
    shutil.copyfile(path, os.path.join(top, 'e8087'))
    with open(os.path.join(top, '.fetched'), 'w'):
        pass


if __name__ == '__main__':
    main(sys.argv[1:])
