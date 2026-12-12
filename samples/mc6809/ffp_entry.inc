;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Entry points of our own fast floating point firmware, ffp.asm,
;;; through its jump table at FFP, 3 bytes a slot. A and the result are
;;; in D:X, B is the float Y points to; see ffp.inc.
FFP:            equ     $4000
ffpAdd:         equ     FFP+0   ; A=A+B
ffpSub:         equ     FFP+3   ; A=A-B
ffpMul:         equ     FFP+6   ; A=A*B
ffpDiv:         equ     FFP+9   ; A=A/B
ffpCmp:         equ     FFP+12  ; CC=A-B as signed integers
ffpFlti:        equ     FFP+15  ; A=float(D)
ffpFltl:        equ     FFP+18  ; A=float(D:X)
ffpFixi:        equ     FFP+21  ; D=int(A)
ffpFixl:        equ     FFP+24  ; D:X=int(A)
