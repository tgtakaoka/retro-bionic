;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Entry points of the 8086 port of the Z8 floating point library
;;; firmware, z8fp.asm, through its jump table at Z8FP, whose slots are
;;; 4 bytes so that each starts at an even address. A is DX:SI and B
;;; BX:DI; see z8fp_i8086.inc.
Z8FP:           equ     3000H
z8fpFlo:        equ     Z8FP+0  ; A=float(SI), a sign and 15 bits
z8fpInt:        equ     Z8FP+4  ; SI=int(A)
z8fpNorm:       equ     Z8FP+8  ; normalize A
z8fpAdd:        equ     Z8FP+12 ; A=A+B
z8fpSub:        equ     Z8FP+16 ; A=A-B
z8fpMul:        equ     Z8FP+20 ; A=A*B
z8fpDiv:        equ     Z8FP+24 ; A=A/B
