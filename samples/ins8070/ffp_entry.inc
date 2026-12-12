;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Entry points of our own fast floating point firmware, ffp.asm,
;;; through its jump table at FFP, 3 bytes a slot. A and the result are
;;; FPA, a float in on-chip RAM; B is the float P3 points to; see
;;; ffp.inc. FFPW is the firmware's working storage, also on-chip, which
;;; the program must leave alone.
FFP     =       X'4000
FPA     =       X'FFC0          ; 4 bytes
FFPW    =       X'FFC4          ; to FFDC
ffpAdd  =       FFP+0           ; FPA=FPA+B
ffpSub  =       FFP+3           ; FPA=FPA-B
ffpMul  =       FFP+6           ; FPA=FPA*B
ffpDiv  =       FFP+9           ; FPA=FPA/B
ffpCmp  =       FFP+12          ; A=sign(FPA-B): 1, 0 or -1
ffpFlti =       FFP+15          ; FPA=float(EA)
ffpFltl =       FFP+18          ; FPA=float(EA:T)
ffpFixi =       FFP+21          ; EA=int(FPA)
ffpFixl =       FFP+24          ; EA:T=int(FPA)
