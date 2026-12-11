#!/usr/bin/env python3
"""Fetch Intel's 8096 Floating-Point Arithmetic Library FPAL96 and link
it into a loadable image.

    debugger/i8096/tools/fpal96-link.py [--code ADDR] [--reg ADDR]
        DIR HEX INC

Downloads FPAL96.LIB, the OMF-96 library of ASM-96 1.4 (V1.2 of 1988),
into DIR/ (kept, so later runs work offline) and checks its sha256. Then
it links every module of the library, as RL96 would: the code at ADDR
(4000H), the data right after it, the register segment at --reg (24H),
next to PLMREG, which the library fixes at 1CH-23H. HEX gets the code,
INC the public procedures and PLMREG as EQUs for a program calling them.
The data, register and stack segments hold no initial values; FPINIT
sets what the library needs.

FPAL96 is Intel's copyright and not in the repository: the image is
made from the download. It comes from Mark Ogden's archive of Intel's
development tools, https://mark-ogden.uk/files/intel/.
"""
import argparse
import hashlib
import os
import shutil
import sys
import urllib.request

URL = 'https://mark-ogden.uk/files/intel/msdos/asm96/1.4/FPAL96.LIB'
SHA256 = '589a97ecc322f19c694ca3f473a5ae5933ef2fb47c221607d8b4086fb0e674b1'

# OMF-96 records
MODHDR, MODEND, CONTENT, EOF = 0x02, 0x04, 0x06, 0x0E
PUBDEF, EXTDEF, SEGDEF, FIXUP = 0x16, 0x18, 0x20, 0x22
LIBRARY = (0x26, 0x28, 0x2A, 0x2E)

# Segment ids: with bit 7, the module's relocatable segment of that type,
# else an absolute one.
RELOC = 0x80
CODE, DATA, REG, STACK = 0, 1, 2, 5

# Fixup kinds: bit 7 refers to an external by index, else to a segment
# of the module. Bit 5 makes it a word, else a byte, and the low bits
# say what the field takes.
EXT, WORD = 0x80, 0x20
PLAIN, EVEN, LONG, PCREL, ODD, ADDR, ADDR_EVEN, COUNT, UNUSED = \
    0, 1, 2, 4, 5, 8, 9, 0xC, 0x10


def fetch(top):
    dl = os.path.join(top, 'dl')
    os.makedirs(dl, exist_ok=True)
    path = os.path.join(dl, 'FPAL96.LIB')
    if not os.path.isfile(path):
        print(f'fetching {URL}')
        with urllib.request.urlopen(URL) as r, open(path + '.part', 'wb') as f:
            shutil.copyfileobj(r, f)
        os.replace(path + '.part', path)
    with open(path, 'rb') as f:
        data = f.read()
    digest = hashlib.sha256(data).hexdigest()
    if digest != SHA256:
        sys.exit(f'{path}: sha256 {digest}, expected {SHA256}')
    return data


class Module:
    def __init__(self, name):
        self.name = name
        self.segs = {}          # relocatable type -> (align, size)
        self.abs = []           # (type, base, size)
        self.pubs = []          # (name, seg, offset, type)
        self.exts = []
        self.text = bytearray()
        self.fixups = []        # (kind, offset, target)
        self.base = {}


def names(body, i, trailer):
    """Yield (name, rest) pairs of the length-prefixed names from i on."""
    while i < len(body):
        n = body[i]
        yield body[i + 1:i + 1 + n].decode('ascii'), body[i + 1 + n:i + 1 + n + trailer]
        i += 1 + n + trailer


def parse(data):
    mods = []
    m = None
    last = 0
    p = 0
    while p < len(data):
        rtype = data[p]
        size = data[p + 1] | data[p + 2] << 8
        if sum(data[p:p + 3 + size]) & 0xFF:
            sys.exit(f'record at {p:X}: bad checksum')
        body = data[p + 3:p + 2 + size]
        p += 3 + size
        if rtype == MODHDR:
            m = Module(body[1:1 + body[0]].decode('ascii'))
            mods.append(m)
        elif rtype == SEGDEF:
            if body[0] & RELOC:
                for i in range(0, len(body), 4):
                    sid, align = body[i], body[i + 1]
                    m.segs[sid & 0x7F] = (align, body[i + 2] | body[i + 3] << 8)
            else:
                for i in range(0, len(body), 5):
                    m.abs.append((body[i], body[i + 1] | body[i + 2] << 8,
                                  body[i + 3] | body[i + 4] << 8))
        elif rtype == PUBDEF:
            i = 1
            while i < len(body):
                off = body[i] | body[i + 1] << 8
                n = body[i + 2]
                m.pubs.append((body[i + 3:i + 3 + n].decode('ascii'), body[0],
                               off, body[i + 3 + n]))
                i += 4 + n
        elif rtype == EXTDEF:
            m.exts.extend(name for name, _ in names(body, 1, 1))
        elif rtype == CONTENT:
            if body[0] != RELOC | CODE:
                sys.exit(f'{m.name}: content in segment {body[0]:02X}')
            last = body[1] | body[2] << 8
            end = last + len(body) - 3
            if len(m.text) < end:
                m.text.extend(bytes(end - len(m.text)))
            m.text[last:end] = body[3:]
        elif rtype == FIXUP:
            i = 0
            while i < len(body):
                kind = body[i]
                off = last + (body[i + 1] | body[i + 2] << 8)
                if kind & EXT:
                    m.fixups.append((kind, off, body[i + 3] | body[i + 4] << 8))
                    i += 5
                else:
                    m.fixups.append((kind, off, body[i + 3]))
                    i += 4
        elif rtype not in (MODEND, EOF) + LIBRARY:
            sys.exit(f'{m.name}: unknown record {rtype:02X}')
    return mods


def align(addr, code):
    n = 1 << code
    return (addr + n - 1) & -n


def link(mods, code, reg):
    pc = code
    for m in mods:
        if CODE in m.segs:
            a, size = m.segs[CODE]
            pc = align(pc, a)
            m.base[CODE] = pc
            pc += size
            if len(m.text) > size:
                sys.exit(f'{m.name}: content past its segment')
    end = pc
    for m in mods:
        for sid, (a, size) in m.segs.items():
            if sid == DATA:
                pc = align(pc, a)
                m.base[DATA] = pc
                pc += size
            elif sid == REG:
                reg = align(reg, a)
                m.base[REG] = reg
                reg += size
            elif sid == STACK:
                pass                    # the caller's stack serves
            elif sid != CODE:
                sys.exit(f'{m.name}: segment {sid} unknown')
    if reg > 0x100:
        sys.exit(f'register segment ends at {reg:X}')
    syms = {}
    for m in mods:
        for name, sid, off, ptype in m.pubs:
            addr = m.base[sid & 0x7F] + off if sid & RELOC else off
            if name in syms:
                sys.exit(f'{name}: defined twice')
            syms[name] = (addr, ptype, m)
    image = bytearray(end - code)
    for m in mods:
        if CODE not in m.base:
            continue
        base = m.base[CODE]
        text = m.text
        for kind, off, target in m.fixups:
            if kind & EXT:
                addr = syms[m.exts[target]][0]
            else:
                addr = m.base[target & 0x7F]
            how = kind & 0x1F
            where = f'{m.name}+{off:X}'
            if kind & WORD:
                value = text[off] | text[off + 1] << 8
                if how == PCREL:
                    value += addr - (base + off + 2)
                elif how in (ADDR, ADDR_EVEN):
                    value += addr
                    if how == ADDR_EVEN and value & 1:
                        sys.exit(f'{where}: odd word address {value:X}')
                else:
                    sys.exit(f'{where}: fixup {kind:02X} unknown')
                text[off] = value & 0xFF
                text[off + 1] = value >> 8 & 0xFF
            else:
                value = text[off] + addr
                if how == UNUSED:
                    value &= 0xFF       # in FPAL's never-called code byte
                elif value > 0xFF:
                    sys.exit(f'{where}: register {value:X} off the file')
                if how == EVEN and value & 1 or how in (LONG, ) and value & 3:
                    sys.exit(f'{where}: register {value:X} misaligned')
                if how == ODD:
                    if value & 1:
                        sys.exit(f'{where}: register {value:X} odd')
                    value |= 1          # long index or auto-increment
                elif how == COUNT:
                    if value < 0x10:
                        sys.exit(f'{where}: count register {value:X}')
                elif how not in (PLAIN, EVEN, LONG, UNUSED):
                    sys.exit(f'{where}: fixup {kind:02X} unknown')
                text[off] = value
        image[base - code:base - code + len(text)] = text
    regs = [(b, b + s) for m in mods for _, b, s in m.abs if m.abs]
    for m in mods:
        if REG in m.base:
            lo, hi = m.base[REG], m.base[REG] + m.segs[REG][1]
            for b, e in regs:
                if lo < e and b < hi:
                    sys.exit(f'register segment {lo:X} overlaps {b:X}-{e - 1:X}')
    return image, end, pc, syms


def write_hex(path, code, image):
    with open(path, 'w') as f:
        for i in range(0, len(image), 16):
            chunk = image[i:i + 16]
            addr = code + i
            rec = bytes([len(chunk), addr >> 8, addr & 0xFF, 0]) + chunk
            f.write(':' + rec.hex().upper() + f'{-sum(rec) & 0xFF:02X}\n')
        f.write(':00000001FF\n')


def write_inc(path, syms, code, end, data_end, reg_base):
    with open(path, 'w') as f:
        f.write(';;; FPAL96 linked by debugger/i8096/tools/fpal96-link.py: code\n'
                f';;; {code:04X}H-{end - 1:04X}H, data to {data_end - 1:04X}H, '
                f'registers from {reg_base:02X}H.\n')
        for name, (addr, ptype, _) in sorted(syms.items(), key=lambda s: (s[1][0], s[0])):
            if ptype == 4 or name == 'PLMREG':
                f.write(f'{name + ":":<20s} equ     {addr:04X}H\n')


def address(text):
    """4000H, 0x4000 or 16384."""
    if text[-1:] in 'hH':
        return int(text[:-1], 16)
    return int(text, 0)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--code', type=address, default=0x4000)
    ap.add_argument('--reg', type=address, default=0x24)
    ap.add_argument('dir')
    ap.add_argument('hex')
    ap.add_argument('inc')
    args = ap.parse_args()
    mods = parse(fetch(args.dir))
    image, end, data_end, syms = link(mods, args.code, args.reg)
    write_hex(args.hex, args.code, image)
    write_inc(args.inc, syms, args.code, end, data_end, args.reg)


if __name__ == '__main__':
    main()
