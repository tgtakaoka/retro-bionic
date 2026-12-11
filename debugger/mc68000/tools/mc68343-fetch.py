#!/usr/bin/env python3
"""Fetch the sources of Motorola's MC68343 Fast Floating-Point Firmware.

    debugger/mc68000/tools/mc68343-fetch.py DIR

Downloads 68343ffp.arc, the firmware's release 1.2 software distribution
diskette of July 1983, into DIR/dl/ (kept, so later runs work offline),
checks its sha256, and unpacks its files into DIR/. Writes DIR/.fetched
when done. The archive's members are crunched or squashed, ARC's LZW
methods 8 and 9, which this unpacks itself, checking each member's
CRC-16.

The firmware is Motorola's copyright, and nothing of it goes into the
repository.
"""
import hashlib
import os
import struct
import sys
import urllib.request

URL = ('https://discmaster.textfiles.com/file/13929/'
       'Languguage%20OS%20II%20Version%2010-94%20(Knowledge%20Media)(1994)'
       '.ISO/language/embedded/m68k/68343ffp.arc')
SHA256 = 'efdb95a3e0f9c4294e59c67bde7d805b83dc01bb1a00d0aad59d7c2c3f32cd51'


def crc16(data):
    crc = 0
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = crc >> 1 ^ 0xA001 if crc & 1 else crc >> 1
    return crc


def unlzw(data, maxbits):
    """Unix compress's LZW: codes from 9 bits up to |maxbits|, read in
    groups of eight; a new width or a clear code starts a new group."""
    prefix = [0] * (1 << maxbits)
    suffix = list(range(256)) + [0] * ((1 << maxbits) - 256)

    def string(code):
        s = bytearray()
        while code >= 256:
            s.append(suffix[code])
            code = prefix[code]
        s.append(code)
        s.reverse()
        return s

    out = bytearray()
    bits, free, pos, group, old, first = 9, 257, 0, 0, None, 0

    def next_group():
        return group + -(-(pos - group) // (bits * 8)) * bits * 8

    while pos + bits <= len(data) * 8:
        code = int.from_bytes(data[pos // 8:pos // 8 + 3], 'little') \
            >> pos % 8 & (1 << bits) - 1
        pos += bits
        if code == 256:
            pos = group = next_group()
            bits, free, old = 9, 257, None
            continue
        if old is None:
            s = string(code)
        elif code < free:
            s = string(code)
        elif code == free:
            s = string(old) + bytes([first])
        else:
            raise ValueError('bad LZW code')
        out += s
        first = s[0]
        if old is not None and free < 1 << maxbits:
            prefix[free], suffix[free] = old, first
            free += 1
        old = code
        if free >= 1 << bits and bits < maxbits:
            pos = group = next_group()
            bits += 1
    return bytes(out)


def unrle(data):
    """ARC's run-length packing: 90H, a count, repeats the byte before."""
    out = bytearray()
    i = 0
    while i < len(data):
        byte = data[i]
        i += 1
        if byte != 0x90:
            out.append(byte)
        elif data[i] == 0:
            out.append(0x90)
            i += 1
        else:
            out += out[-1:] * (data[i] - 1)
            i += 1
    return bytes(out)


def members(arc):
    """(name, data) of each member of an ARC archive."""
    pos = 0
    while arc[pos] == 0x1A and arc[pos + 1]:
        method = arc[pos + 1]
        name = arc[pos + 2:pos + 15].split(b'\0')[0].decode('latin-1')
        size, _, _, crc, length = struct.unpack('<IHHHI', arc[pos + 15:pos + 29])
        body = arc[pos + 29:pos + 29 + size]
        if method == 8:
            data = unrle(unlzw(body[1:], body[0]))
        elif method == 9:
            data = unlzw(body, 13)
        elif method == 2:
            data = body
        else:
            sys.exit(f'{name}: ARC method {method}')
        if len(data) != length or crc16(data) != crc:
            sys.exit(f'{name}: bad CRC')
        yield name, data
        pos += 29 + size


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    out = sys.argv[1]
    dl = os.path.join(out, 'dl')
    os.makedirs(dl, exist_ok=True)
    path = os.path.join(dl, '68343ffp.arc')
    if not os.path.exists(path):
        print(f'downloading {URL}')
        with urllib.request.urlopen(URL) as r:
            data = r.read()
        if hashlib.sha256(data).hexdigest() != SHA256:
            sys.exit(f'{URL}: sha256 mismatch')
        with open(path + '.part', 'wb') as f:
            f.write(data)
        os.replace(path + '.part', path)
    arc = open(path, 'rb').read()
    if hashlib.sha256(arc).hexdigest() != SHA256:
        sys.exit(f'{path}: sha256 mismatch')
    for name, data in members(arc):
        with open(os.path.join(out, name), 'wb') as f:
            f.write(data)
    open(os.path.join(out, '.fetched'), 'w').close()


if __name__ == '__main__':
    main()
