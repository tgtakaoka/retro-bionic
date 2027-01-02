;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Entry points of our own fast floating point firmware, ffp.asm,
;;; through its jump table at FFP, 3 bytes a slot. A and the result are
;;; FPA, a float in the zero page, low byte first; B is the float in the
;;; zero page that X points to; see ffp.inc. FFPW is the firmware's
;;; working storage, also in the zero page, which the program must leave
;;; alone.
FFP     =       $4000
FPA     =       $60             ; 4 bytes
FFPW    =       $64             ; to $7F
ffpAdd  =       FFP+0           ; FPA=FPA+B
ffpSub  =       FFP+3           ; FPA=FPA-B
ffpMul  =       FFP+6           ; FPA=FPA*B
ffpDiv  =       FFP+9           ; FPA=FPA/B
ffpCmp  =       FFP+12          ; A, N and Z=-1, 0 or 1, the sign of FPA-B
ffpFlti =       FFP+15          ; FPA=float(X:A)
ffpFltl =       FFP+18          ; FPA=float(FPA as a long)
ffpFixi =       FFP+21          ; X:A=int(FPA)
ffpFixl =       FFP+24          ; FPA=long(FPA)
