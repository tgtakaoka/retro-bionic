#!/usr/bin/env python3
"""Make an assembled 8087 program call Intel's 8087 emulator E8087.

    scripts/e8087-fixup.py NAME.lst NAME.hex

Does what LINK86 does to ASM86's 8087 code when E8087.LIB is linked
in, from the listing's instruction addresses: an FWAIT followed by an
escape, D8H-DFH, becomes INT 18H-1FH; followed by an ES, CS, SS or DS
override and an escape, INT 14H-17H, the escape kept. Any other FWAIT
becomes a NOP. An escape with no FWAIT before it has no room for the
INT, so it stops the fixup; put an FWAIT before FNINIT and its kind.
Both files are rewritten in place.
"""
import re
import sys

LINE = re.compile(r'^(\(\d+\))?(\s*)([0-9A-F]+) : ((?:[0-9A-F]{2} )+)')
OVERRIDES = {0x26: 0x14, 0x2E: 0x15, 0x36: 0x16, 0x3E: 0x17}


def read_hex(path):
    mem = {}
    upper = 0
    with open(path) as f:
        lines = [l.strip() for l in f if l.strip()]
    for line in lines:
        rec = bytes.fromhex(line[1:])
        count, addr, kind = rec[0], (rec[1] << 8) | rec[2], rec[3]
        if kind == 0:
            for i in range(count):
                mem[upper + addr + i] = rec[4 + i]
        elif kind == 4:
            upper = ((rec[4] << 8) | rec[5]) << 16
        elif kind == 2:
            upper = ((rec[4] << 8) | rec[5]) << 4
    return lines, mem


def write_hex(path, lines, mem):
    out = []
    upper = 0
    for line in lines:
        rec = bytearray(bytes.fromhex(line[1:]))
        count, addr, kind = rec[0], (rec[1] << 8) | rec[2], rec[3]
        if kind == 0:
            rec[4:4 + count] = bytes(mem[upper + addr + i] for i in range(count))
            rec[-1] = -sum(rec[:-1]) & 0xFF
        elif kind == 4:
            upper = ((rec[4] << 8) | rec[5]) << 16
        elif kind == 2:
            upper = ((rec[4] << 8) | rec[5]) << 4
        out.append(':' + rec.hex().upper())
    with open(path, 'w') as f:
        f.write('\n'.join(out) + '\n')


def main(argv):
    if len(argv) != 2:
        sys.exit(__doc__)
    lst, hexfile = argv
    with open(lst) as f:
        listing = f.read().split('\n')
    lines, mem = read_hex(hexfile)
    # Instruction starts: listing lines with code, not data, after `cpu`.
    starts = []
    for n, line in enumerate(listing):
        m = LINE.match(line)
        if not m:
            continue
        text = line[m.end():].split(';')[0].split()
        if not text or text[0].endswith(':') and len(text) == 1:
            continue
        op = text[1] if text[0].endswith(':') else text[0]
        if op.lower() in ('db', 'dw', 'dd', 'dq', 'dt', 'ds'):
            continue
        starts.append((int(m.group(3), 16), n))
    patched = {}  # address: new byte
    waits = esc = 0
    escaped = set()
    for addr, _ in starts:
        if mem.get(addr) != 0x9B:
            continue
        nxt = mem.get(addr + 1)
        if nxt is not None and 0xD8 <= nxt <= 0xDF:
            patched[addr] = 0xCD
            patched[addr + 1] = nxt - 0xC0
            escaped.add(addr + 1)
            esc += 1
        elif nxt in OVERRIDES and 0xD8 <= mem.get(addr + 2, 0) <= 0xDF:
            patched[addr] = 0xCD
            patched[addr + 1] = OVERRIDES[nxt]
            escaped.add(addr + 1)
            esc += 1
        else:
            patched[addr] = 0x90
            waits += 1
    for addr, n in starts:
        b = mem.get(addr)
        if b is not None and 0xD8 <= b <= 0xDF and addr not in escaped:
            sys.exit(f'{lst}:{n + 1}: escape at {addr:X} with no FWAIT before it')
        if b in OVERRIDES and 0xD8 <= mem.get(addr + 1, 0) <= 0xDF \
                and addr not in escaped:
            sys.exit(f'{lst}:{n + 1}: escape at {addr:X} with no FWAIT before it')
    for addr, b in patched.items():
        mem[addr] = b
    write_hex(hexfile, lines, mem)
    for addr, n in starts:
        m = LINE.match(listing[n])
        count = len(m.group(4)) // 3
        if not any(addr + i in patched for i in range(count)):
            continue
        new = ''.join(f'{mem[addr + i]:02X} ' for i in range(count))
        listing[n] = listing[n][:m.start(4)] + new + listing[n][m.end(4):]
    with open(lst, 'w') as f:
        f.write('\n'.join(listing))
    print(f'{hexfile}: {esc} escapes to E8087, {waits} FWAITs to NOPs')


if __name__ == '__main__':
    main(sys.argv[1:])
