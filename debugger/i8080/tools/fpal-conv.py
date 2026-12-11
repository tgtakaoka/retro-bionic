#!/usr/bin/env python3
"""Fetch Intel's 8080/8085 Floating-Point Arithmetic Library and convert
it to a libasm include.

    debugger/i8080/tools/fpal-conv.py [--asm ASM] DIR OUT

Downloads FPAL.LIB v2.1, the ISIS-II object library, into DIR/ (kept, so
later runs work offline) and checks its sha256. Then it links the
library's assembly-language modules one after another, disassembles
each, tracing its code from its entry points and following its
relocation and external-reference fixups, and writes them to OUT, an
include for libasm's ASM: the modules' public names are labels, other
targets are MODULE_OFFSET labels, and bytes no code path reaches are DB
and DW. The include must assemble to the library's linked bytes; the
script fails otherwise.

FQFB2D and FQFD2B, the decimal conversions, are PL/M and call PLM80.LIB,
so they and their tables FQFT10 and FQFX10 are left out.

FPAL is Intel's copyright and not in the repository: the include is
made from the download.
"""
import argparse
import hashlib
import os
import struct
import subprocess
import sys
import tempfile
import urllib.error
import urllib.request

URL = 'https://raw.githubusercontent.com/ogdenpm/intel80tools/' \
      'b0fc80e52862ba7ab7bf48e50e5315369864a780/itools/fpal.lib/2.1/fpal.lib'
SHA256 = 'f82944bfd2e6a1e4c0de7522da8e22ca0f1e28b9039f76fe7718cf0ed2832552'

# The modules in the include's order: the copyright and version strings,
# then the library's own order.
MEMBERS = ['COPYRIGHTINTELCORPORATION', 'VERSIONNUMBERV2P1', '@CHECK',
           'FABS', 'FADD', 'FCLR', 'FCMPR', 'FDIV', 'FERHND', 'FERROR',
           'FIXSD', 'FLOAD', 'FLTDS', 'FMUL', 'FNEG', 'FRESET', 'FSET',
           'FSQRT', 'FSTAT', 'FSTOR', 'FZTST', '@MPLY', '@NORML', '@ROUND',
           '@SHIFT']
TEXT = ['COPYRIGHTINTELCORPORATION', 'VERSIONNUMBERV2P1']

ORG = 0x3A5B            # where the check assembles the include

# OMF-80 records
MODHDR, MODEND, CONTENT, LINENUM, EOF = 0x02, 0x04, 0x06, 0x08, 0x0E
PUBLICS, EXTNAMES, EXTREF, RELOC = 0x16, 0x18, 0x20, 0x22
LIBLOC, LIBNAMES, LIBDICT, LIBHDR = 0x26, 0x28, 0x2A, 0x2C
CODE, BOTH = 1, 3       # segment id; fixup of both address bytes


def download(cache):
    path = os.path.join(cache, 'fpal.lib')
    if os.path.exists(path):
        data = open(path, 'rb').read()
        if hashlib.sha256(data).hexdigest() == SHA256:
            return data
    os.makedirs(cache, exist_ok=True)
    print('fetch', URL)
    req = urllib.request.Request(URL, headers={'User-Agent': 'fpal-conv'})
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


class Module:
    def __init__(self, name, size):
        self.name = name
        self.size = size        # of the code segment
        self.text = bytearray(size)
        self.filled = bytearray(size)
        self.publics = {}       # name: offset
        self.externals = []     # by index
        self.relocs = set()     # offsets of words relative to the module
        self.extrefs = {}       # offset: external name
        self.base = 0

    def word(self, off):
        return self.text[off] | self.text[off + 1] << 8


def names(body, gap):
    out, i = [], 0
    while i < len(body):
        n = body[i]
        out.append(body[i + 1:i + 1 + n].decode('ascii'))
        i += 1 + n + gap
    return out


def parse(data):
    """The library's modules, by name."""
    modules = {}
    m = None
    pos = 0
    while pos < len(data):
        rtype = data[pos]
        n = struct.unpack('<H', data[pos + 1:pos + 3])[0]
        if sum(data[pos:pos + 3 + n]) & 0xFF:
            sys.exit(f'record at {pos:04X}: bad checksum')
        body = data[pos + 3:pos + 2 + n]
        pos += 3 + n
        if rtype == MODHDR:
            name = names(body[:1 + body[0]], 0)[0]
            segs = body[1 + body[0] + 2:]
            size = {}
            for i in range(0, len(segs), 4):
                size[segs[i]] = segs[i + 1] | segs[i + 2] << 8
            if any(size[s] for s in size if s not in (CODE, 3)):
                sys.exit(f'{name}: has a data segment')
            m = Module(name, size[CODE])
        elif rtype == CONTENT:
            if body[0] != CODE:
                sys.exit(f'{m.name}: content of segment {body[0]}')
            off = body[1] | body[2] << 8
            for i, b in enumerate(body[3:]):
                if off + i >= m.size or m.filled[off + i]:
                    sys.exit(f'{m.name}: content overlaps at {off + i:04X}')
                m.text[off + i] = b
                m.filled[off + i] = 1
        elif rtype == PUBLICS:
            if body[0] != CODE:
                sys.exit(f'{m.name}: public in segment {body[0]}')
            i = 1
            while i < len(body):
                off = body[i] | body[i + 1] << 8
                n = body[i + 2]
                m.publics[body[i + 3:i + 3 + n].decode('ascii')] = off
                i += 4 + n
        elif rtype == EXTNAMES:
            m.externals = names(body, 1)
        elif rtype in (RELOC, EXTREF):
            if body[0] != BOTH:
                sys.exit(f'{m.name}: fixup of type {body[0]}')
            if rtype == RELOC:
                m.relocs |= {struct.unpack('<H', body[i:i + 2])[0]
                             for i in range(1, len(body), 2)}
            else:
                for i in range(1, len(body), 4):
                    index, off = struct.unpack('<HH', body[i:i + 4])
                    m.extrefs[off] = m.externals[index]
        elif rtype == MODEND:
            if not all(m.filled):
                sys.exit(f'{m.name}: content has gaps')
            modules[m.name] = m
            m = None
        elif rtype not in (LINENUM, LIBLOC, LIBNAMES, LIBDICT, LIBHDR, EOF):
            sys.exit(f'record at {pos:04X}: type {rtype:02X}')
    return modules


def link(modules, org):
    """Lay the modules out from org; the linked bytes."""
    publics = {}
    addr = org
    for m in modules:
        m.base = addr
        addr += m.size
        for name, off in m.publics.items():
            publics[name] = m.base + off
    image = bytearray()
    for m in modules:
        text = bytearray(m.text)
        for off in m.relocs:
            struct.pack_into('<H', text, off, (m.word(off) + m.base) & 0xFFFF)
        for off, name in m.extrefs.items():
            if name not in publics:
                sys.exit(f'{m.name}: {name} is not linked')
            struct.pack_into('<H', text, off,
                             (m.word(off) + publics[name]) & 0xFFFF)
        image += text
    return image


# 8080 instructions: opcode: (mnemonic, operand format, length). The
# formats: '' none, 'b' an immediate byte, 'w' an immediate word, 'a'
# an address; registers are part of the mnemonic text.
REG = 'BCDEHLMA'
PAIR = ['B', 'D', 'H', 'SP']
COND = ['NZ', 'Z', 'NC', 'C', 'PO', 'PE', 'P', 'M']


def opcodes():
    t = {}
    for op in range(0x40, 0x80):
        if op != 0x76:
            t[op] = (f'MOV {REG[op >> 3 & 7]},{REG[op & 7]}', '', 1)
    t[0x76] = ('HLT', '', 1)
    for i, alu in enumerate(['ADD', 'ADC', 'SUB', 'SBB', 'ANA', 'XRA',
                             'ORA', 'CMP']):
        for r in range(8):
            t[0x80 | i << 3 | r] = (f'{alu} {REG[r]}', '', 1)
    for i, alu in enumerate(['ADI', 'ACI', 'SUI', 'SBI', 'ANI', 'XRI',
                             'ORI', 'CPI']):
        t[0xC6 | i << 3] = (alu, 'b', 2)
    for r in range(8):
        t[0x04 | r << 3] = (f'INR {REG[r]}', '', 1)
        t[0x05 | r << 3] = (f'DCR {REG[r]}', '', 1)
        t[0x06 | r << 3] = (f'MVI {REG[r]}', 'b', 2)
    for p in range(4):
        t[0x01 | p << 4] = (f'LXI {PAIR[p]}', 'w', 3)
        t[0x03 | p << 4] = (f'INX {PAIR[p]}', '', 1)
        t[0x09 | p << 4] = (f'DAD {PAIR[p]}', '', 1)
        t[0x0B | p << 4] = (f'DCX {PAIR[p]}', '', 1)
        q = 'PSW' if p == 3 else PAIR[p]
        t[0xC1 | p << 4] = (f'POP {q}', '', 1)
        t[0xC5 | p << 4] = (f'PUSH {q}', '', 1)
    for c in range(8):
        t[0xC0 | c << 3] = (f'R{COND[c]}', '', 1)
        t[0xC2 | c << 3] = (f'J{COND[c]}', 'a', 3)
        t[0xC4 | c << 3] = (f'C{COND[c]}', 'a', 3)
        t[0xC7 | c << 3] = (f'RST {c}', '', 1)
    t.update({
        0x00: ('NOP', '', 1), 0x02: ('STAX B', '', 1),
        0x12: ('STAX D', '', 1), 0x0A: ('LDAX B', '', 1),
        0x1A: ('LDAX D', '', 1), 0x07: ('RLC', '', 1),
        0x0F: ('RRC', '', 1), 0x17: ('RAL', '', 1), 0x1F: ('RAR', '', 1),
        0x22: ('SHLD', 'a', 3), 0x2A: ('LHLD', 'a', 3),
        0x32: ('STA', 'a', 3), 0x3A: ('LDA', 'a', 3),
        0x27: ('DAA', '', 1), 0x2F: ('CMA', '', 1), 0x37: ('STC', '', 1),
        0x3F: ('CMC', '', 1), 0xC3: ('JMP', 'a', 3), 0xCD: ('CALL', 'a', 3),
        0xC9: ('RET', '', 1), 0xE3: ('XTHL', '', 1), 0xE9: ('PCHL', '', 1),
        0xEB: ('XCHG', '', 1), 0xF9: ('SPHL', '', 1),
        0xD3: ('OUT', 'b', 2), 0xDB: ('IN', 'b', 2), 0xF3: ('DI', '', 1),
        0xFB: ('EI', '', 1),
    })
    return t


OPCODES = opcodes()
ENDS = {0xC3, 0xC9, 0xE9, 0x76}    # no fall through: JMP RET PCHL HLT


def hexa(value, digits):
    text = f'{value:0{digits}X}H'
    return '0' + text if text[0] > '9' else text


class Disassembler:
    def __init__(self, modules):
        self.modules = modules
        self.local = {}         # (module, offset): label

    def trace(self, m):
        """Instruction starts reached from the module's entry points."""
        starts = set()
        work = sorted(m.publics.values())
        while work:
            off = work.pop()
            while 0 <= off < m.size and off not in starts:
                op = m.text[off]
                if op not in OPCODES:
                    sys.exit(f'{m.name}: undefined opcode {op:02X} at '
                             f'{off:04X}')
                _, fmt, n = OPCODES[op]
                if off + n > m.size:
                    sys.exit(f'{m.name}: instruction past the end at '
                             f'{off:04X}')
                starts.add(off)
                # Jumps and calls, and LXI of the return address an
                # error handler's PCHL comes back to.
                lxi = op & 0xCF == 0x01
                if off + 1 in m.relocs and (lxi or op & 0xC7 in (
                        0xC2, 0xC4) or op in (0xC3, 0xCD)):
                    work.append(m.word(off + 1))
                if op in ENDS:
                    break
                off += n
        return starts

    def label(self, m, off):
        if off in m.reverse:
            return m.reverse[off]
        return self.local.setdefault(
            (m.name, off), f'{m.name.lstrip("@")}_{off:03X}')

    def target(self, m, off):
        """The symbolic value of the fixup word at off."""
        value = m.word(off)
        if off in m.extrefs:
            name = m.extrefs[off]
            return name if value == 0 else f'{name}+{hexa(value, 4)}'
        start = max(s for s in m.points if s <= value) \
            if any(s <= value for s in m.points) else 0
        name = self.label(m, start)
        delta = value - start
        return name if delta == 0 else f'{name}+{delta}'

    def convert(self):
        for m in self.modules:
            m.reverse = {off: name for name, off in m.publics.items()}
            m.starts = self.trace(m) if m.name not in TEXT else set()
            data = [o for o in range(m.size) if not self.covered(m, o)]
            # Where a label may go: instruction starts and data bytes.
            m.points = sorted(m.starts | set(data))
            for off in sorted(m.relocs):
                self.target(m, off)     # makes the labels emit() needs
        out = []
        for m in self.modules:
            out += ['', f';;; {m.name}']
            out += self.emit(m)
        return out

    def covered(self, m, off):
        """Whether off is a byte of a traced instruction."""
        return any(off - k in m.starts and
                   OPCODES[m.text[off - k]][2] > k for k in range(3))

    def emit(self, m):
        out = []
        if m.name in TEXT:
            text = m.text.decode('ascii')
            label = m.reverse.get(0, m.name)
            return [f'{label}:', f"        db      '{text}'"]
        off = 0
        while off < m.size:
            names = []
            if off in m.reverse:
                names.append(m.reverse[off])
            if (m.name, off) in self.local:
                names.append(self.local[m.name, off])
            for name in names:
                out.append(f'{name}:')
            if off in m.starts:
                out.append(self.instruction(m, off))
                off += OPCODES[m.text[off]][2]
            elif off in m.relocs or off in m.extrefs:
                out.append(f'        dw      {self.target(m, off)}')
                off += 2
            else:
                out.append(f'        db      {hexa(m.text[off], 2)}')
                off += 1
        return out

    def instruction(self, m, off):
        text, fmt, _ = OPCODES[m.text[off]]
        mnemonic, _, regs = text.partition(' ')
        operands = [regs.lower()] if regs else []
        if fmt == 'b':
            operands.append(hexa(m.text[off + 1], 2))
        elif fmt in ('w', 'a'):
            if off + 1 in m.relocs or off + 1 in m.extrefs:
                operands.append(self.target(m, off + 1))
            else:
                operands.append(hexa(m.word(off + 1), 4))
        if not operands:
            return f'        {mnemonic.lower()}'
        return f'        {mnemonic.lower():<8}{",".join(operands)}'


def check(asm, path, image, tmp):
    src = os.path.join(tmp, 'check.asm')
    hexf = os.path.join(tmp, 'check.hex')
    with open(src, 'w') as f:
        f.write(f'        cpu     8080\n        org     {hexa(ORG, 4)}\n')
        f.write(f'        include "{os.path.abspath(path)}"\n')
    proc = subprocess.run([asm, '-o', hexf, src], capture_output=True,
                          text=True)
    if proc.returncode or proc.stdout.strip() or proc.stderr.strip():
        sys.exit(f'{path}:\n{proc.stdout}{proc.stderr}')
    got = {}
    for line in open(hexf):
        line = line.strip()
        n, addr, rtype = int(line[1:3], 16), int(line[3:7], 16), \
            int(line[7:9], 16)
        if rtype == 0:
            for i in range(n):
                got[addr + i] = int(line[9 + 2 * i:11 + 2 * i], 16)
    want = {ORG + i: b for i, b in enumerate(image)}
    if got != want:
        diff = sorted(set(got) ^ set(want) |
                      {a for a in got if a in want and got[a] != want[a]})
        sys.exit(f'{path}: assembles differently from {diff[0]:04X}')


HEADER = """\
;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Intel's 8080/8085 Floating-Point Arithmetic Library, FPAL.LIB v2.1,
;;; (c) Intel, converted from its object modules by
;;; debugger/i8080/tools/fpal-conv.py. Generated: not in the repository.
"""


def main():
    parser = argparse.ArgumentParser(
        description='FPAL.LIB as a libasm include')
    parser.add_argument('--asm', default='asm')
    parser.add_argument('dir')
    parser.add_argument('out')
    args = parser.parse_args()
    library = parse(download(args.dir))
    modules = [library[name] for name in MEMBERS]
    image = link(modules, ORG)
    lines = Disassembler(modules).convert()
    part = args.out + '.part'
    with open(part, 'w') as f:
        f.write(HEADER + '\n'.join(lines) + '\n')
    with tempfile.TemporaryDirectory(prefix='fpal-conv-') as tmp:
        check(args.asm, part, image, tmp)
    os.replace(part, args.out)


if __name__ == '__main__':
    main()
