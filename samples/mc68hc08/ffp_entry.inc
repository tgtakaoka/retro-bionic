;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Entry points of our own fast floating point firmware, ffp.asm,
;;; through its jump table at FFP, 3 bytes a slot, and the page 0 it
;;; works in. The A register points to the float A and X to the float B,
;;; both in page 0; the result goes to FPA. See ffp.inc.
FFP:            equ     $4000
ffpAdd:         equ     FFP+0   ; FPA=A+B
ffpSub:         equ     FFP+3   ; FPA=A-B
ffpMul:         equ     FFP+6   ; FPA=A*B
ffpDiv:         equ     FFP+9   ; FPA=A/B
ffpCmp:         equ     FFP+12  ; CC=A-B as CMP of unsigned integers
ffpFlti:        equ     FFP+15  ; FPA=float(X:A)
ffpFltl:        equ     FFP+18  ; FPA=float(32-bit integer at X)
ffpFixi:        equ     FFP+21  ; X:A=int(float at X)
ffpFixl:        equ     FFP+24  ; FPA=32-bit int(float at X)

;;; Page 0 the firmware owns: FPA and its working space
FFP_WORK:       equ     $50
FFP_WORK_SIZE:  equ     $20
FPA:            equ     FFP_WORK ; the result, 4 bytes
