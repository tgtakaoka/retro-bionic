#!/usr/bin/env python3
"""Convert the MC68343 Fast Floating-Point Firmware's sources for libasm.

    debugger/mc68000/tools/mc68343-conv.py SRCDIR OUT

SRCDIR holds the files of Motorola's release 1.2 distribution diskette,
as mc68343-fetch.py unpacks them; OUT becomes one libasm include of the
library's modules, the FFP functions and their IEEE equivalents, with
the copyright stub last as in the library. The desk calculators and the
demo are left out.

The sources are for Motorola's VERSAdos assembler; the conversion
follows what the modules' stated sizes and DRI's assembly of an earlier
release show it made of them:
- Labels get colons, comments semicolons; d(An) and d(PC) become (d,An)
  and (d,PC). A word alone on a comment's continuation line, which
  VERSAdos took for a label, is a comment.
- A reference to a label of the module is PC-relative under OPT PCS,
  any other absolute long. A branch without a size within the module is
  as short as it can be, one to another module 16-bit.
- ADD, SUB and MOVE.L of a small constant are ADDQ, SUBQ and MOVEQ; an
  immediate to memory, and EOR's, the immediate instruction; to an
  address register, the address instruction.
- Shifts and logical operations bind tighter than arithmetic, as
  VERSAdos evaluates them, so they get parentheses; ! is |, and a
  constant of several characters its value.
- A local name two modules define gets its module's name as a prefix,
  as does a name libasm reserves.
- MOVE from CCR, which only the MC68010 has, is DC.W.
"""
import os
import re
import sys

PROGRAMS = {'FFPCALC', 'FFPDEMO', 'IEFCALC'}
LAST = 'FFPCPYRT'
RESERVED = {'NAN', 'INF'}   # libasm's floating-point constants
NO_OPERAND = {'RTS', 'RTE', 'RTR', 'NOP', 'RESET', 'TRAPV', 'ILLEGAL',
              'PAGE', 'END', 'TTL'}
COMMENTED = {'TTL', 'IDNT', 'XDEF', 'XREF', 'OPT', 'SECTION'}
DROPPED = {'PAGE', 'END'}
BRANCHES = {'BRA', 'BSR', 'BHI', 'BLS', 'BCC', 'BCS', 'BNE', 'BEQ', 'BVC',
            'BVS', 'BPL', 'BMI', 'BGE', 'BLT', 'BGT', 'BLE', 'BHS', 'BLO'}
UNSIZED = {'SWAP', 'EXG', 'LEA', 'PEA', 'JMP', 'JSR', 'MOVEQ', 'LINK',
           'UNLK', 'TRAP', 'NBCD', 'TAS'}
PC_SOURCE = {'JMP', 'JSR', 'LEA', 'PEA'}
IMMEDIATE = {'ADD', 'SUB', 'CMP', 'AND', 'OR', 'EOR'}
DATA = re.compile(r'(?i)^d[0-7]$')
ADDRESS = re.compile(r'(?i)^(?:a[0-7]|sp)$')
REGISTER = re.compile(r'(?i)^(?:[ad][0-7]|sp|usp|sr|ccr)'
                      r'(?:[-/](?:[ad][0-7]|sp))*$')
INDIRECT = re.compile(r'(?i)^-?\((?:a[0-7]|sp)\)\+?$')
INDEXED = re.compile(r'(?i)^(.*)\(((?:a[0-7]|sp|pc))'
                     r'(?:,((?:[ad][0-7]|sp))(\.[wl])?)?\)$')
TOKEN = re.compile(r"\s*(\$[0-9A-Fa-f]+|%[01]+|\d+|'[^']*'|[A-Za-z_.][\w.]*"
                   r"|<<|>>|[-+*/&!()])")
# VERSAdos's binary operators, tightest first; left to right within one
LEVELS = [('<<', '>>'), ('&', '!'), ('*', '/'), ('+', '-')]
APPLY = {'<<': lambda a, b: a << b, '>>': lambda a, b: a >> b,
         '&': lambda a, b: a & b, '!': lambda a, b: a | b,
         '*': lambda a, b: a * b, '/': lambda a, b: a // b,
         '+': lambda a, b: a + b, '-': lambda a, b: a - b}


class Expression:
    """A VERSAdos expression, as libasm text and, when constant, its value."""

    def __init__(self, text, rename, equates=None):
        self.tokens = []
        pos = 0
        while pos < len(text):
            m = TOKEN.match(text, pos)
            if not m:
                raise ValueError(f'expression {text}')
            self.tokens.append(m.group(1))
            pos = m.end()
        self.tokens.append(None)
        self.at = 0
        self.rename = rename
        self.equates = equates or {}
        self.text, self.value = self.binary(len(LEVELS) - 1)
        if self.tokens[self.at] is not None:
            raise ValueError(f'expression {text}')

    def take(self):
        self.at += 1
        return self.tokens[self.at - 1]

    def primary(self):
        t = self.take()
        if t == '(':
            text, value = self.binary(len(LEVELS) - 1)
            self.take()
            return f'({text})', value
        if t == '-':
            text, value = self.primary()
            return '-' + text, None if value is None else -value
        if t == '*':
            return '*', None
        if t[0] == "'":
            value = int.from_bytes(t[1:-1].encode('latin-1'), 'big')
            return (t if len(t) == 3 else f'${value:X}'), value
        if t[0] == '$':
            return t, int(t[1:], 16)
        if t[0] == '%':
            return t, int(t[1:], 2)
        if t[0].isdigit():
            return t, int(t)
        return self.rename.get(t, t), self.equates.get(t)

    def binary(self, level):
        if level < 0:
            return self.primary()
        text, value = self.binary(level - 1)
        while self.tokens[self.at] in LEVELS[level]:
            op = self.take()
            right, rvalue = self.binary(level - 1)
            value = None if value is None or rvalue is None else \
                APPLY[op](value, rvalue)
            text = f'{text}{op}{right}' if op in '+-' else \
                f'({text}{"|" if op == "!" else op}{right})'
        return text, value


class Line:
    def __init__(self, text):
        self.text = text
        self.label = self.op = self.size = self.operand = self.comment = ''
        self.kind = 'blank' if not text.strip() else \
            'comment' if text.lstrip().startswith('*') else 'code'
        if self.kind != 'code':
            return
        i = 0
        if text[0] not in ' \t':
            while i < len(text) and text[i] not in ' \t':
                i += 1
            self.label = text[:i].rstrip(':')
        fields = text[i:].split(None, 1)
        if not fields:
            return
        rest = fields[1] if len(fields) > 1 else ''
        self.op, _, self.size = fields[0].upper().partition('.')
        if self.op in NO_OPERAND:
            self.comment = rest.strip()
            return
        quote = False
        j = 0
        while j < len(rest) and (quote or rest[j] not in ' \t'):
            if rest[j] == "'":
                quote = not quote
            j += 1
        self.operand = rest[:j]
        self.comment = rest[j:].strip()


def split_operands(text):
    out, depth, quote, start = [], 0, False, 0
    for i, c in enumerate(text):
        if c == "'":
            quote = not quote
        elif not quote and c == '(':
            depth += 1
        elif not quote and c == ')':
            depth -= 1
        elif not quote and not depth and c == ',':
            out.append(text[start:i])
            start = i + 1
    out.append(text[start:])
    return out


class Module:
    def __init__(self, name, path):
        self.name = name
        text = open(path, 'rb').read().decode('latin-1')
        self.lines = [Line(t.rstrip()) for t in
                      text.replace('\r', '').split('\n')]
        for prev, line in zip(self.lines, self.lines[1:]):
            if prev.kind == 'comment' and line.kind == 'code' and \
                    line.label and not line.op:
                line.kind = 'comment'
        self.xdef = set()
        self.labels = set()
        self.relative = set()   # labels of code and data
        equates = {}
        for line in self.lines:
            if line.kind != 'code':
                continue
            if line.op == 'XDEF':
                self.xdef |= set(line.operand.upper().split(','))
            if line.label and line.op != 'IDNT':
                self.labels.add(line.label)
                if line.op == 'EQU' and line.operand != '*':
                    equates[line.label] = line.operand
                else:
                    self.relative.add(line.label)
        self.equates = {}
        for name, text in equates.items():
            value = Expression(text, {}, self.equates).value
            if value is not None:
                self.equates[name] = value
        self.rename = {}

    def expr(self, text):
        return Expression(text, self.rename, self.equates)


class Converter:
    def __init__(self, srcdir):
        paths = {f.split('.')[0]: os.path.join(srcdir, f)
                 for f in os.listdir(srcdir)
                 if re.fullmatch(r'(FFP|IEF)\w+\.(SA|A)', f)}
        names = sorted(n for n in paths if n not in PROGRAMS and n != LAST)
        self.modules = [Module(n, paths[n]) for n in names + [LAST]]
        count = {}
        for m in self.modules:
            for label in m.labels:
                count[label] = count.get(label, 0) + 1
        self.relative = set()
        for m in self.modules:
            m.rename = {label: f'{m.name}_{label}' for label in m.labels
                        if label in RESERVED or
                        count[label] > 1 and label not in m.xdef}
            self.relative |= {m.rename.get(s, s) for s in m.relative}

    def operand(self, m, op, index, last, text, pcs):
        if text.startswith('#'):
            return '#' + m.expr(text[1:]).text
        if REGISTER.match(text) or INDIRECT.match(text):
            return text.lower()
        x = INDEXED.match(text)
        if x:
            disp = m.expr(x.group(1)).text if x.group(1) else '0'
            regs = [x.group(2).lower()]
            if x.group(3):
                regs.append(x.group(3).lower() + (x.group(4) or '').lower())
            return f'({disp},{",".join(regs)})'
        expr = m.expr(text).text
        name = re.match(r'[A-Za-z_.][\w.]*', expr)
        if not name or name.group(0) not in self.relative:
            sys.exit(f'{m.name}: absolute address {text}')
        local = name.group(0) in {m.rename.get(s, s) for s in m.relative}
        source = op in PC_SOURCE or index < last
        return f'({expr},pc)' if pcs and local and source else f'({expr}).l'

    def instruction(self, m, line, pcs):
        op, size = line.op, line.size
        operands = split_operands(line.operand) if line.operand else []
        if op in BRANCHES:
            target = operands[0]
            if size == 'S':
                suffix = '.s'
            elif size in ('L', 'W') or target not in m.labels:
                suffix = '.w'
            else:
                suffix = ''
            return op.lower() + suffix, [m.expr(target).text]
        if op.startswith('DB'):
            return op.lower(), [operands[0].lower(), m.expr(operands[1]).text]
        if op == 'EQU':
            return 'equ', [m.expr(operands[0]).text]
        if op == 'DC':
            return f'dc.{size.lower()}', \
                [o if o[0] == "'" else m.expr(o).text for o in operands]
        if op == 'MOVE' and operands[0].upper() == 'CCR':
            return 'dc.w', [f'${0x42C0 | int(operands[1][1]):04X}']
        if op == 'MOVE' and size == 'L' and DATA.match(operands[1]) and \
                self.constant(m, operands[0], -128, 127):
            op, size = 'MOVEQ', ''
        elif op in ('ADD', 'SUB') and self.constant(m, operands[0], 1, 8):
            op += 'Q'
        elif op in ('ADD', 'SUB', 'CMP') and ADDRESS.match(operands[-1]):
            op += 'A'
        elif op in IMMEDIATE and operands[0].startswith('#') and \
                (op == 'EOR' or not DATA.match(operands[1])):
            op += 'I'
        mnemonic = op.lower()
        if size and op not in UNSIZED:
            mnemonic += '.' + size.lower()
        return mnemonic, [self.operand(m, op, i, len(operands) - 1, o, pcs)
                          for i, o in enumerate(operands)]

    @staticmethod
    def constant(m, operand, low, high):
        if not operand.startswith('#'):
            return False
        value = m.expr(operand[1:]).value
        return value is not None and low <= value <= high

    def convert(self):
        out = []
        for m in self.modules:
            out += ['', f';;; {m.name}']
            pcs = False
            for line in m.lines:
                if line.kind == 'blank':
                    out.append('')
                    continue
                if line.kind == 'comment':
                    text = line.text.lstrip()
                    out.append(';' + text[1:] if text[0] == '*' else
                               '; ' + text)
                    continue
                if line.op == 'OPT':
                    pcs |= 'PCS' in line.operand.upper().split(',')
                if line.op in DROPPED:
                    continue
                if line.op in COMMENTED:
                    out.append('; ' + line.text.strip())
                    continue
                label = m.rename.get(line.label, line.label)
                if not line.op:
                    out.append(f'{label}:')
                    continue
                mnemonic, operands = self.instruction(m, line, pcs)
                head = f'{label + ":" if label else "":<8}'
                if len(head) > 8:
                    head += ' '
                text = f'{head}{mnemonic:<8}{",".join(operands)}'
                if line.comment:
                    text = f'{text:<32} ; {line.comment}'
                out.append(text.rstrip())
        return out


HEADER = """\
;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; The MC68343 Fast Floating-Point Firmware, release 1.2 of July 1983,
;;; (c) Motorola, converted from its sources by
;;; debugger/mc68000/tools/mc68343-conv.py. Generated: not in the
;;; repository.
"""


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    text = HEADER + '\n'.join(Converter(sys.argv[1]).convert()) + '\n'
    with open(sys.argv[2], 'w') as f:
        f.write(text)


if __name__ == '__main__':
    main()
