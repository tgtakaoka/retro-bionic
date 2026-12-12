;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Entry points of our own fast floating point firmware, ffp.asm,
;;; through its jump table at FFP, 4 bytes a slot. A and the result are
;;; in DE:HL, B is the float IX points to; see ffp.inc.
FFP:            equ     4000H
ffpAdd:         equ     FFP+0   ; A=A+B
ffpSub:         equ     FFP+4   ; A=A-B
ffpMul:         equ     FFP+8   ; A=A*B
ffpDiv:         equ     FFP+12  ; A=A/B
ffpCmp:         equ     FFP+16  ; F.Z=(A=B), F.C=(A<B)
ffpFlti:        equ     FFP+20  ; A=float(HL)
ffpFltl:        equ     FFP+24  ; A=float(DE:HL)
ffpFixi:        equ     FFP+28  ; HL=int(A)
ffpFixl:        equ     FFP+32  ; DE:HL=int(A)
