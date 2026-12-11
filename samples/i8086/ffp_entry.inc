;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Entry points of our own fast floating point firmware, ffp.asm,
;;; through its jump table at FFP, 4 bytes a slot. A and the result are
;;; in DX:AX, B in CX:BX; see ffp.asm.
FFP:            equ     3000H
ffpAdd:         equ     FFP+0   ; A=A+B
ffpSub:         equ     FFP+4   ; A=A-B
ffpMul:         equ     FFP+8   ; A=A*B
ffpDiv:         equ     FFP+12  ; A=A/B
ffpCmp:         equ     FFP+16  ; flags=A-B as signed integers
ffpFlti:        equ     FFP+20  ; A=float(AX)
ffpFltl:        equ     FFP+24  ; A=float(DX:AX)
ffpFixi:        equ     FFP+28  ; AX=int(A)
ffpFixl:        equ     FFP+32  ; DX:AX=int(A)
