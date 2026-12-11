;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Entry points of the Z8 floating point library firmware, z8fp.asm,
;;; through its jump table at Z8FP. Each routine works in the working
;;; register group current at the call; see z8fp.inc.
Z8FP:           equ     %3000
z8fpFlo:        equ     Z8FP+0  ; A=float(A1:A2), a sign and 15 bits
z8fpInt:        equ     Z8FP+3  ; A1:A2=int(A)
z8fpNorm:       equ     Z8FP+6  ; normalize A
z8fpAdd:        equ     Z8FP+9  ; A=A+B
z8fpSub:        equ     Z8FP+12 ; A=A-B
z8fpMul:        equ     Z8FP+15 ; A=A*B
z8fpDiv:        equ     Z8FP+18 ; A=A/B
