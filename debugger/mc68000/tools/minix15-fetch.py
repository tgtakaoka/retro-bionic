#!/usr/bin/env python3
"""Fetch the Minix 1.5 distribution for the Atari ST.

    debugger/mc68000/tools/minix15-fetch.py DIR

Downloads the ten 720K disks of Minix-ST 1.5 from minix3.org into
DIR/dl/ (kept, so later runs work offline), checks their sha256 and
copies them to DIR/disk00.st-disk09.st, the names Hatari takes:
disk01 boots, disk02 is the root, disk03-disk06 hold /usr, the
compiler and the headers, disk07-disk09 the sources. minix15-install.py
builds the 68000 boards' Minix from them under hatari-fetch.py's
emulator. Writes DIR/.fetched when done.

Minix is distributed under Prentice Hall's BSD-style license of April
2000, which covers its earlier releases
(http://minix1.woodhull.com/LICENSE.html).
"""
import hashlib
import os
import sys
import urllib.error
import urllib.request

URL = 'https://www.minix3.org/previous-versions/Atari/'
SHA256 = {
    'disk00': 'd882b746e572d07da4e2bc3273212121ddabcfaade1791e6c8a4b870e003a118',
    'disk01': '2a156db57ae517140b28f9c647147197c3f3fe812c6223a953469b0969ea79bd',
    'disk02': 'c9422fed38a25225194ec0dc96bec3b01c841ce441e69c3de8afca96763f8e99',
    'disk03': 'df1f6f4f2508a0e0b6cd0bfe195d3b7ebc2c69ea032f2f8db66fad37637391b8',
    'disk04': 'fbd7e894043a6783d4a1d09b9b6f7e94ab1409751c0b09a496deb2e541e19190',
    'disk05': '5df021837507086401299c179be5d4890758131f3ce12823bd106e04c758b8ee',
    'disk06': '6e46b0b6a376c4e988d0f49af57fee51adfa68c9b86b6a35838640143561255d',
    'disk07': '6a87a12559f4e3c1047d0991285cc57931add1d8e428392441f1c18056727543',
    'disk08': '7337680bd99cefa83829a3199a007b7c79969113834e2e672a3f81f12b8ca07e',
    'disk09': 'dce63a119821df3e2368967a2c7860d7f1d2099aea81a8cb259c992aa37c16b6',
}


def download(cache, name):
    path = os.path.join(cache, name)
    if os.path.exists(path):
        with open(path, 'rb') as f:
            data = f.read()
        if hashlib.sha256(data).hexdigest() == SHA256[name]:
            return data
    url = URL + name
    print('fetch', url)
    req = urllib.request.Request(url, headers={'User-Agent': 'minix15-fetch'})
    try:
        with urllib.request.urlopen(req) as r:
            data = r.read()
    except urllib.error.URLError as e:
        sys.exit(f'{url}: {e.reason}')
    if hashlib.sha256(data).hexdigest() != SHA256[name]:
        sys.exit(f'{url}: sha256 mismatch')
    with open(path, 'wb') as f:
        f.write(data)
    return data


def main(argv):
    if len(argv) != 1:
        sys.exit(__doc__)
    top = argv[0]
    cache = os.path.join(top, 'dl')
    os.makedirs(cache, exist_ok=True)
    for name in SHA256:
        data = download(cache, name)
        with open(os.path.join(top, name + '.st'), 'wb') as f:
            f.write(data)
    with open(os.path.join(top, '.fetched'), 'w') as f:
        f.write(''.join(f'{name}.st\n' for name in SHA256))


if __name__ == '__main__':
    main(sys.argv[1:])
