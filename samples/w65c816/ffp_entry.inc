;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Entry points of our own fast floating point firmware, ffp.asm,
;;; through its jump table at FFP, 3 bytes a slot, called in native mode
;;; with 16-bit registers. A and the result are FPA, a float in the
;;; direct page, low byte first; B is the float in bank 0 that X points
;;; to; see ffp.inc. The rest of $60 to $7F is the firmware's working
;;; storage, which the program must leave alone.
FFP     =       $4000
FFPW    =       $60             ; to $7F, FPA included
FPA     =       $64             ; 4 bytes
ffpAdd  =       FFP+0           ; FPA=FPA+B
ffpSub  =       FFP+3           ; FPA=FPA-B
ffpMul  =       FFP+6           ; FPA=FPA*B
ffpDiv  =       FFP+9           ; FPA=FPA/B
ffpCmp  =       FFP+12          ; A, N and Z=-1, 0 or 1, the sign of FPA-B
ffpFlti =       FFP+15          ; FPA=float(A)
ffpFltl =       FFP+18          ; FPA=float(FPA as a long)
ffpFixi =       FFP+21          ; A=int(FPA)
ffpFixl =       FFP+24          ; FPA=long(FPA)
