#!/usr/bin/env python3
"""Translate 8080 assembly to 8086 assembly, as Intel's CONV86 did.

    scripts/conv86.py [--asm ASM] [--org ADDR] IN OUT

IN is 8080 source in libasm's syntax: labels, instructions, db, dw, ds,
equ and org. OUT gets the same program for the 8086, each 8080
instruction replaced by 8086 code that leaves the 8080's registers,
memory and flags as the 8080 would: A is AL, BC CX, DE DX, HL BX and M
[BX], so the 8080 registers keep their pairs' byte order. AH, SI and
BP are scratch; S, Z, AC, P and C keep their bit positions in LAHF and
SAHF's AH, and the stack the 8080's layout. PUSH PSW pushes A over the
flags. Every segment register must be equal, since M, LDAX and XTHL
address memory the 8080 has only one of.

Where the 8086 instruction changes more flags than the 8080's, LAHF and
SAHF keep them: INX and DCX of BC, DE and SP, and DAD, which takes only
the carry; INX and DCX of HL are LEA. AC can differ after a subtract,
DCR or a logical instruction, so DAA is refused, as are IN, OUT and RST.

A conditional jump reaches 128 bytes. With --asm, OUT is assembled
with ASM at ADDR (default 0) and each conditional jump the assembler
finds out of reach becomes an inverted one over a JMP, until all
reach; RC, CC and their kin always go round a RET or CALL. With --even
as well, a NOP goes before each label the code reaches other than by a
jump in IN, so an entry, a CALL target or a label whose address is
taken, that would start at an odd address, so that a 16-bit bus
fetches its first instruction in one cycle.
"""
import argparse
import re
import subprocess
import sys
import tempfile
import os

R8 = {'a': 'al', 'b': 'ch', 'c': 'cl', 'd': 'dh', 'e': 'dl', 'h': 'bh',
      'l': 'bl', 'm': 'byte ptr [bx]'}
RP = {'b': 'cx', 'd': 'dx', 'h': 'bx', 'sp': 'sp'}
COND = {'nz': 'jnz', 'z': 'jz', 'nc': 'jnc', 'c': 'jc', 'po': 'jpo',
        'pe': 'jpe', 'p': 'jns', 'm': 'js'}
INVERT = {'jnz': 'jz', 'jz': 'jnz', 'jnc': 'jc', 'jc': 'jnc', 'jpo': 'jpe',
          'jpe': 'jpo', 'jns': 'js', 'js': 'jns'}
ALU = {'add': 'add', 'adc': 'adc', 'sub': 'sub', 'sbb': 'sbb', 'ana': 'and',
       'xra': 'xor', 'ora': 'or', 'cmp': 'cmp'}
ALUI = {'adi': 'add', 'aci': 'adc', 'sui': 'sub', 'sbi': 'sbb', 'ani': 'and',
        'xri': 'xor', 'ori': 'or', 'cpi': 'cmp'}
REFUSED = {'daa', 'in', 'out', 'rst', 'rim', 'sim'}

LINE = re.compile(r'^(?P<label>[A-Za-z_@?.][\w@?.]*:)?(?P<body>[^;]*?)'
                  r'(?P<comment>\s*;.*)?$')


class Translator:
    def __init__(self):
        self.labels = 0
        self.long = set()       # source line numbers of out-of-reach jumps
        self.pad = set()        # source line numbers of labels after a NOP

    def label(self):
        self.labels += 1
        return 'CONV86_%d' % self.labels

    def insn(self, op, args, lineno):
        """The 8086 lines for one 8080 instruction."""
        a = [x.strip() for x in args.split(',')] if args else []
        lo = [x.lower() for x in a]
        if op in REFUSED:
            raise ValueError('%s has no translation' % op)
        if op == 'mov':
            if lo[0] == 'm' or lo[1] == 'm':
                d = '[bx]' if lo[0] == 'm' else R8[lo[0]]
                s = '[bx]' if lo[1] == 'm' else R8[lo[1]]
                return ['mov %s, %s' % (d, s)]
            return ['mov %s, %s' % (R8[lo[0]], R8[lo[1]])]
        if op == 'mvi':
            return ['mov %s, %s' % (R8[lo[0]], a[1])]
        if op == 'lxi':
            return ['mov %s, %s' % (RP[lo[0]], a[1])]
        if op == 'lda':
            return ['mov al, [%s]' % a[0]]
        if op == 'sta':
            return ['mov [%s], al' % a[0]]
        if op == 'lhld':
            return ['mov bx, [%s]' % a[0]]
        if op == 'shld':
            return ['mov [%s], bx' % a[0]]
        if op in ('ldax', 'stax'):
            mov = 'mov al, [si]' if op == 'ldax' else 'mov [si], al'
            return ['mov si, %s' % RP[lo[0]], mov]
        if op == 'xchg':
            return ['xchg dx, bx']
        if op == 'xthl':
            return ['mov bp, sp', 'xchg bx, [bp]']
        if op == 'sphl':
            return ['mov sp, bx']
        if op == 'pchl':
            return ['jmp bx']
        if op in ALU:
            return ['%s al, %s' % (ALU[op], R8[lo[0]])]
        if op in ALUI:
            return ['%s al, %s' % (ALUI[op], a[0])]
        if op in ('inr', 'dcr'):
            return ['%s %s' % ('inc' if op == 'inr' else 'dec', R8[lo[0]])]
        if op in ('inx', 'dcx'):
            step = '+1' if op == 'inx' else '-1'
            if lo[0] == 'h':
                return ['lea bx, [bx%s]' % step]
            return ['lahf', '%s %s' % ('inc' if op == 'inx' else 'dec',
                                       RP[lo[0]]), 'sahf']
        if op == 'dad':
            # S, Z, AC and P stay; C is the add's.
            return ['lahf', 'and ah, 0FEH', 'add bx, %s' % RP[lo[0]],
                    'adc ah, 0', 'sahf']
        if op == 'push':
            if lo[0] == 'psw':
                return ['lahf', 'xchg al, ah', 'push ax', 'xchg al, ah']
            return ['push %s' % RP[lo[0]]]
        if op == 'pop':
            if lo[0] == 'psw':
                return ['pop ax', 'xchg al, ah', 'sahf']
            return ['pop %s' % RP[lo[0]]]
        if op == 'rlc':
            return ['rol al, 1']
        if op == 'rrc':
            return ['ror al, 1']
        if op == 'ral':
            return ['rcl al, 1']
        if op == 'rar':
            return ['rcr al, 1']
        if op == 'cma':
            return ['not al']
        if op in ('stc', 'cmc', 'nop', 'hlt', 'jmp', 'call', 'ret'):
            return [('%s %s' % (op, a[0])) if a else op]
        if op in ('ei', 'di'):
            return ['sti' if op == 'ei' else 'cli']
        if op[0] in 'jcr' and op[1:] in COND:
            j = COND[op[1:]]
            if op[0] == 'j' and lineno not in self.long:
                return ['%s %s' % (j, a[0])]
            skip = self.label()
            act = {'j': 'jmp %s' % (a[0] if a else ''), 'c': 'call %s' %
                   (a[0] if a else ''), 'r': 'ret'}[op[0]]
            return ['%s %s' % (INVERT[j], skip), act.strip(), skip + ':']
        raise ValueError('unknown instruction %s' % op)

    def translate(self, lines):
        """OUT's lines, each with the IN line number it comes from."""
        self.labels = 0
        out = []
        for n, text in enumerate(lines, 1):
            text = text.rstrip('\n')
            m = LINE.match(text)
            body = m.group('body').strip() if m else ''
            label = m.group('label') if m else None
            comment = (m.group('comment') or '').strip() if m else ''
            op, _, args = body.partition(' ')
            op, args = op.lower(), args.strip()
            if n in self.pad:
                out.append(('        nop', n))
            if not body or op in ('db', 'dw', 'ds', 'equ', 'org', 'end',
                                  'include', 'align'):
                out.append((text, n))
                continue
            try:
                code = self.insn(op, args, n)
            except (ValueError, KeyError, IndexError) as e:
                sys.exit('line %d: %s: %s' % (n, text.strip(), e))
            if label:
                out.append((label, n))
            for i, c in enumerate(code):
                if c.endswith(':'):
                    out.append((c, n))
                    continue
                mn, _, rest = c.partition(' ')
                s = '        %-8s%s' % (mn, rest)
                if i == 0 and comment:
                    s = '%-32s%s' % (s, comment)
                out.append((s.rstrip(), n))
        return out


def assemble(asm, path, org, origin):
    """IN's lines whose conditional jumps are out of reach in OUT, and
    OUT's label addresses."""
    with tempfile.TemporaryDirectory() as d:
        top = os.path.join(d, 'conv86.asm')
        with open(top, 'w') as f:
            f.write('        cpu     8086\n        org     %s\n'
                    '        include "%s"\n        end\n' %
                    (org, os.path.abspath(path)))
        lst = os.path.join(d, 'o.lst')
        r = subprocess.run([asm, '-l', lst, '-o', os.path.join(d, 'o.hex'),
                            top], capture_output=True, text=True)
        addr = {}
        if os.path.exists(lst):
            for line in open(lst):
                m = re.match(r'^\(\d+\)\s*([0-9A-F]+) :\s+([\w@?.]+):', line)
                if m:
                    addr[m.group(2)] = int(m.group(1), 16)
    name = os.path.basename(path)
    far, other = set(), []
    for line in (r.stdout + r.stderr).splitlines():
        m = re.match(r'^(\S+):(\d+):\d+: error: (.*)$', line)
        if not m:
            continue
        if os.path.basename(m.group(1)) == name and \
                m.group(3).startswith('Operand too far'):
            far.add(origin[int(m.group(2)) - 1])
        else:
            other.append(line)
    if other:
        sys.exit('\n'.join(other))
    return far, addr


def called(lines):
    """IN's labels, by line, that the code reaches other than by a jump
    in IN."""
    defs, jumped = {}, set()
    for n, text in enumerate(lines, 1):
        m = LINE.match(text.rstrip('\n'))
        if not m:
            continue
        if m.group('label'):
            defs[m.group('label')[:-1]] = n
        op, _, args = m.group('body').strip().partition(' ')
        op = op.lower()
        if op == 'jmp' or (op[:1] == 'j' and op[1:] in COND):
            jumped.add(args.strip())
    refs = set()
    for text in lines:
        m = LINE.match(text.rstrip('\n'))
        op, _, args = (m.group('body').strip() if m else '').partition(' ')
        op = op.lower()
        if op != 'jmp' and not (op[:1] == 'j' and op[1:] in COND):
            refs.update(re.findall(r'[A-Za-z_@?.][\w@?.]*', args))
    return {n: name for name, n in defs.items()
            if name in refs or name not in jumped}


def main():
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('--asm', help='assembler resolving out-of-reach jumps')
    p.add_argument('--org', default='0', help='where --asm assembles OUT')
    p.add_argument('--even', action='store_true',
                   help='start labels reached other than by a jump even')
    p.add_argument('input')
    p.add_argument('output')
    args = p.parse_args()
    lines = open(args.input).readlines()
    t = Translator()
    even = called(lines) if args.even else {}
    while True:
        out = t.translate(lines)
        text = [line for line, _ in out]
        note = ';;; Translated to the 8086 by scripts/conv86.py from %s.' % \
            os.path.basename(args.input)
        at = 1 if text and text[0].startswith(';;; -*-') else 0
        with open(args.output, 'w') as f:
            f.write('\n'.join(text[:at] + [note] + text[at:]) + '\n')
        if not args.asm:
            break
        origin = [n for _, n in out]
        far, addr = assemble(args.asm, args.output, args.org,
                             origin[:at] + [0] + origin[at:])
        if far - t.long:
            t.long |= far
            continue
        if far:
            sys.exit('jumps out of reach at IN lines %s' % sorted(far))
        # one odd label at a time, the first, as a NOP moves those after it
        odd = sorted((addr[name], n) for n, name in even.items()
                     if name in addr and addr[name] & 1)
        if not odd:
            break
        n = odd[0][1]
        t.pad ^= {n}


if __name__ == '__main__':
    main()
