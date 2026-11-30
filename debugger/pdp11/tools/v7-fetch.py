#!/usr/bin/env python3
"""Fetch the Unix V7 distribution tape.

    debugger/pdp11/tools/v7-fetch.py DIR

Downloads Keith Bostic's V7 tape from TUHS into DIR/dl/ (kept, so later
runs work offline), checks its sha256 and unpacks it to DIR/v7.tap,
which v7-install.py installs from under simh-fetch.py's simulator.
Writes DIR/.fetched when done.

The tape is distributed under Caldera's license for ancient UNIX
(https://www.tuhs.org/Archive/Caldera-license.pdf).
"""
import gzip
import hashlib
import os
import sys
import urllib.error
import urllib.request

URL = 'https://www.tuhs.org/Archive/Distributions/Research/' \
      'Keith_Bostic_v7/v7.tap.gz'
SHA256 = 'f30d62d6539c9bb185d1a6dd64e3b7d15bc210be27840b77eeb25c0b58097cea'
TAPE = 'v7.tap'
TAPE_SHA256 = 'e2a6c5d420e2db62e992a95fce420bf311c3afa89b38381b8d212c92eef5a6cf'


def download(cache):
    path = os.path.join(cache, URL.rsplit('/', 1)[1])
    if os.path.exists(path):
        with open(path, 'rb') as f:
            data = f.read()
        if hashlib.sha256(data).hexdigest() == SHA256:
            return data
    print('fetch', URL)
    req = urllib.request.Request(URL, headers={'User-Agent': 'v7-fetch'})
    try:
        with urllib.request.urlopen(req) as r:
            data = r.read()
    except urllib.error.URLError as e:
        sys.exit(f'{URL}: {e.reason}')
    if hashlib.sha256(data).hexdigest() != SHA256:
        sys.exit(f'{URL}: sha256 mismatch')
    with open(path, 'wb') as f:
        f.write(data)
    return data


def tape(top, cache):
    path = os.path.join(top, TAPE)
    if os.path.exists(path):
        with open(path, 'rb') as f:
            if hashlib.sha256(f.read()).hexdigest() == TAPE_SHA256:
                return
    data = gzip.decompress(download(cache))
    if hashlib.sha256(data).hexdigest() != TAPE_SHA256:
        sys.exit(f'{TAPE}: sha256 mismatch')
    with open(path, 'wb') as f:
        f.write(data)


def main(argv):
    if len(argv) != 1:
        sys.exit(__doc__)
    top = argv[0]
    cache = os.path.join(top, 'dl')
    os.makedirs(cache, exist_ok=True)
    tape(top, cache)
    with open(os.path.join(top, '.fetched'), 'w') as f:
        f.write(f'{TAPE}\n')


if __name__ == '__main__':
    main(sys.argv[1:])
