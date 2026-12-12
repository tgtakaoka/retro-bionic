;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Entry points of our own fast floating point firmware, ffp.asm,
;;; through its jump table at FFP, 4 bytes a slot. A and the result are
;;; in E:D, B is the float X points to; see ffp.inc.
FFP:            equ     $4000
ffpAdd:         equ     FFP+0   ; A=A+B
ffpSub:         equ     FFP+4   ; A=A-B
ffpMul:         equ     FFP+8   ; A=A*B
ffpDiv:         equ     FFP+12  ; A=A/B
ffpCmp:         equ     FFP+16  ; CC=A-B as signed integers
ffpFlti:        equ     FFP+20  ; A=float(D)
ffpFltl:        equ     FFP+24  ; A=float(E:D)
ffpFixi:        equ     FFP+28  ; D=int(A)
ffpFixl:        equ     FFP+32  ; E:D=int(A)
