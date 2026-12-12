;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Entry points of our own fast floating point firmware, ffp.asm,
;;; through its jump table at FFP, 3 bytes a slot. A and the result are
;;; FPA, a float in the direct page; B is the float X points to; see
;;; ffp.inc. FFPW is the firmware's working storage, also in the direct
;;; page, which the program must leave alone.
FFP:            equ     $4000
FPA:            equ     $60     ; 4 bytes
FFPW:           equ     $64     ; to $7F
ffpAdd:         equ     FFP+0   ; FPA=FPA+B
ffpSub:         equ     FFP+3   ; FPA=FPA-B
ffpMul:         equ     FFP+6   ; FPA=FPA*B
ffpDiv:         equ     FFP+9   ; FPA=FPA/B
ffpCmp:         equ     FFP+12  ; CC=TST of the sign of FPA-B
ffpFlti:        equ     FFP+15  ; FPA=float(A:B)
ffpFltl:        equ     FFP+18  ; FPA=float(A:B:X)
ffpFixi:        equ     FFP+21  ; A:B=int(FPA)
ffpFixl:        equ     FFP+24  ; A:B:X=int(FPA)
