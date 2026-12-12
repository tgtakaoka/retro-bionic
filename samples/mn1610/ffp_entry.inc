*** -*- mode: asm; mode: flyspell-prog; -*-
*** Entry points of our own fast floating point firmware, ffp.asm. A
*** float is two words, the high word first; A and the result are R0:R1,
*** B the two words X1 points to, an integer R0 and a long R0:R1; see
*** ffp.asm.
***
*** The firmware owns the zero page from FFPZ to X'FF': ffp.hex loads
*** its entry vectors and constants there, so a program must not use it.
*** A program calls an entry through its vector, BAL (ffpMul), or through
*** the jump table at FFP, two words a slot.
FFP:    equ     X'4000'
FFPZ:   equ     X'00C0'
ffpAdd: equ     FFPZ+0          A=A+B
ffpSub: equ     FFPZ+1          A=A-B
ffpMul: equ     FFPZ+2          A=A*B
ffpDiv: equ     FFPZ+3          A=A/B
ffpCmp: equ     FFPZ+4          R2=-1, 0 or 1 as A<B, A=B or A>B
ffpFlti:        equ     FFPZ+5  A=float(R0)
ffpFltl:        equ     FFPZ+6  A=float(R0:R1)
ffpFixi:        equ     FFPZ+7  R0=int(A)
ffpFixl:        equ     FFPZ+8  R0:R1=int(A)
