#!/usr/bin/env python3
"""Fetch GmEsoft's FPLIB-51 and convert it into a package for libasm.

    debugger/i8051/tools/fplib51-convert.py [--code ADDR] [--data ADDR]
        [--xdata ADDR] DIR ASM

Downloads FPLIB.S03, the floating point library and its FP executive
written for IAR's 1990 8051 assembler, into DIR/ (kept, so later runs
work offline) and checks its sha256. ASM gets it in libasm's syntax: a
jump table at --code (4000H) followed by the library, its DATA at --data
(21H), its eight flags in the bit-addressable byte 20H, and its string
buffer in external memory at --xdata (3F00H). The serial I/O the library
borrows from INOUT.S03 only prints text and error messages, so stubs
stand in for it.

FPLIB-51 is GPL-3.0 (its source headers carry a BSD-style notice) and
not in the repository: the package is made from the download. It comes
from https://github.com/GmEsoft/FPLIB-51.
"""
import argparse
import hashlib
import os
import re
import shutil
import struct
import sys
import urllib.request

COMMIT = 'a5f5677e50511163f06d0e4495c3a39f07e86d55'
URL = f'https://raw.githubusercontent.com/GmEsoft/FPLIB-51/{COMMIT}/FPLIB/fplib.s03'
SHA256 = 'eacc9cb78d637f8e3a7590c75faae9c102b86c7ad8f3860a5cde432a31ed617c'

# Jump table entries, three bytes each from --code.
ENTRIES = ('fp_run_pc', 'fp_run_cdptr', 'fp_run_xdptr', 'fp_setstobuf',
           'fp_setstrbuf', 'testfp')

# IAR's predefined names that i8051.inc spells otherwise.
NAMES = {'acc': 'ACC', 'b': 'B', 'psw': 'PSW', 'sp': 'SP', 'dpl': 'DPL',
         'dph': 'DPH', 'f0': 'PSW.5', 'ov': 'PSW.2'}

# xmacro.inc's macros, \0 and \1 being the arguments.
MACROS = {
    '%ljz': ['jnz $+5', 'ljmp \\0'],
    '%ljnz': ['jz $+5', 'ljmp \\0'],
    '%ljc': ['jnc $+5', 'ljmp \\0'],
    '%ljnc': ['jc $+5', 'ljmp \\0'],
    '%ljb': ['jnb \\0, $+6', 'ljmp \\1'],
    '%ljnb': ['jb \\0, $+6', 'ljmp \\1'],
    '%xrl': ['jnb \\1, $+4', 'cpl \\0'],
}

# addfp and subfp give X+0 and X-0 the sign of 0 rather than of X, so
# fmandel's B=2*A*B+CB loses CB's sign when A is 0: both now exit through
# the "mov c,_Xsign" that sets the result's sign.
FIX = ';fix: keep the sign of @r0 (fplib51-convert.py)'
PATCHES = [
    (f'\tjz\t{op}fp_ret\t\t;if @r1 = 0 then exit\n',
     f'\tjz\t{op}fp_sign\t\t{FIX}\n') for op in ('add', 'sub')
] + [
    (f'{op}fp3:\tcall\taddx\t\t\t;@r0 <- @r0 + @r1\n\tmov\tc,_Xsign',
     f'{op}fp3:\tcall\taddx\t\t\t;@r0 <- @r0 + @r1\n{op}fp_sign:\tmov\tc,_Xsign')
    for op in ('add', 'sub')
]

# INOUT.S03 routines the library calls.
STUBS = '''
;;; No console in the package: stubs for INOUT.S03.
outcsp:                         ; skip the string after the call
        pop     DPH
        pop     DPL
outcsp_skip:
        clr     A
        movc    A, @A+DPTR
        inc     DPTR
        jnz     outcsp_skip
        jmp     @A+DPTR
outxdptr:
inxdptre:
outhexacc:
        ret
'''


def fetch(top):
    dl = os.path.join(top, 'dl')
    os.makedirs(dl, exist_ok=True)
    path = os.path.join(dl, 'fplib.s03')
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
    return data.decode('utf-8')


def patch(src):
    for old, new in PATCHES:
        if src.count(old) != 1:
            sys.exit(f'patch does not apply: {old!r}')
        src = src.replace(old, new)
    return src


def split_comment(line):
    """Split at the first ; outside quotes; " only prefixes a float."""
    quote = None
    for i, c in enumerate(line):
        if quote:
            if c == quote:
                quote = None
        elif c == "'":
            quote = c
        elif c == ';':
            return line[:i].rstrip(), line[i:]
    return line.rstrip(), ''


def operands(text):
    """Split operands at commas outside quotes and <>."""
    out, cur, quote, depth = [], '', None, 0
    for c in text:
        if quote:
            if c == quote:
                quote = None
        elif c == "'":
            quote = c
        elif c == '<':
            depth += 1
        elif c == '>':
            depth -= 1
        elif c == ',' and depth == 0:
            out.append(cur.strip())
            cur = ''
            continue
        cur += c
    if cur.strip():
        out.append(cur.strip())
    return out


def rename(op):
    if op.startswith("'"):
        return op
    return re.sub(r'\b([A-Za-z_][A-Za-z_0-9]*)\b',
                  lambda m: NAMES.get(m.group(1).lower(), m.group(1)), op)


def single(text):
    """IAR's "<decimal> float constant as big endian IEEE single."""
    m = re.fullmatch(r'"([-+0-9.eE]+)', text)
    if not m:
        raise ValueError(f'not a float constant: {text}')
    return ', '.join(f'{b:03X}H' for b in struct.pack('>f', float(m.group(1))))


def emit(out, label, mnem, ops, comment):
    head = f'{label}:' if label else ''
    body = f'{mnem:<8}{", ".join(ops)}' if ops else mnem
    line = f'{head:<16}{body}' if body else head
    if comment:
        line = f'{line:<39} {comment}' if line.strip() else comment
    out.append(line.rstrip())


def convert(src, code, data, xdata):
    out = [';;; FPLIB-51 (https://github.com/GmEsoft/FPLIB-51 '
           f'{COMMIT[:9]}) converted',
           ';;; by debugger/i8051/tools/fplib51-convert.py.',
           '        cpu     8051',
           '        include "i8051.inc"',
           '']
    seg = None
    bit = 0                     # next bit address in 20H
    data_size = 0
    in_macro = False
    for raw in src.splitlines():
        text, comment = split_comment(raw.expandtabs())
        if in_macro:
            in_macro = not re.match(r'\s+endmac\b', text, re.I)
            continue
        if not text.strip():
            out.append(comment)
            continue
        if text.startswith('$'):
            continue            # $file includes
        label = None
        if not text[0].isspace():
            label, _, text = re.match(r'(\S+?)(:?)(\s+.*|$)', text).groups()
        fields = text.split(None, 1)
        mnem = fields[0].lower() if fields else ''
        args = operands(fields[1]) if len(fields) > 1 else []
        if mnem == 'macro':
            in_macro = True
            continue
        if mnem in ('lstxrf', 'locsym+', 'public', 'extern'):
            continue
        if mnem == 'rseg':
            seg = args[0].lower()
            org = {'data': data, 'xdata': xdata, 'code': code}.get(seg)
            if org is not None:
                emit(out, None, 'org', [f'{org:04X}H'], comment)
            if seg == 'code':
                for name in ENTRIES:
                    emit(out, None, 'ljmp', [name], '')
            continue
        if seg == 'bit':
            if mnem != 'ds' or args != ['1']:
                sys.exit(f'unexpected in bit segment: {raw}')
            out.append(f'{label:<16}equ     {bit}       ; 20H.{bit}'
                       f'{"  " + comment if comment else ""}')
            bit += 1
            continue
        if seg == 'data' and mnem == 'ds':
            data_size += int(args[0])
        if mnem == 'equ':
            out.append(f'{label:<16}equ     {rename(args[0])}')
            continue
        if mnem == '%dvec':
            emit(out, label, 'db', [f'LOW({args[0]})',
                                            f'HIGH({args[0]})'], comment)
            continue
        if mnem in MACROS:
            for i, body in enumerate(MACROS[mnem]):
                for n, a in enumerate(args):
                    body = body.replace(f'\\{n}', rename(a))
                m, _, o = body.partition(' ')
                emit(out, label if i == 0 else None, m,
                     [o] if o else [], comment if i == 0 else '')
            continue
        if mnem.startswith('%'):
            sys.exit(f'unknown macro: {raw}')
        if mnem == 'dd':
            args = [single(a) for a in args]
            mnem = 'db'
        elif mnem == 'call':
            mnem = 'lcall'
        elif mnem == 'jmp' and args[0].lower() != '@a+dptr':
            mnem = 'ljmp'
        if mnem == 'end':
            out.append(STUBS)
        emit(out, label, mnem,
             [rename(a) for a in args], comment)
    if data + data_size > 0x80:
        sys.exit(f'DATA {data:02X}H+{data_size} passes 80H')
    if bit > 8:
        sys.exit(f'{bit} flags do not fit in 20H')
    return '\n'.join(out) + '\n'


def number(text):
    return int(text[:-1], 16) if text.upper().endswith('H') else int(text, 0)


def main():
    ap = argparse.ArgumentParser(
        description='Fetch FPLIB-51 and convert it for libasm.')
    ap.add_argument('--code', type=number, default=0x4000)
    ap.add_argument('--data', type=number, default=0x21)
    ap.add_argument('--xdata', type=number, default=0x3F00)
    ap.add_argument('dir', help='download directory')
    ap.add_argument('asm', help='converted source to write')
    args = ap.parse_args()
    asm = convert(patch(fetch(args.dir)), args.code, args.data, args.xdata)
    with open(args.asm, 'w') as f:
        f.write(asm)


if __name__ == '__main__':
    main()
