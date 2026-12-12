;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Entry points of our own fast floating point firmware, ffp.asm,
;;; through its jump table at FFP, 4 bytes a slot. A float is two words,
;;; the high word first; A and the result are R0:R1, B R2:R3, an integer
;;; R1 and a long R0:R1; see ffp.asm.
FFP     =       20000
ffpAdd  =       FFP+0           ; A=A+B
ffpSub  =       FFP+4           ; A=A-B
ffpMul  =       FFP+10          ; A=A*B
ffpDiv  =       FFP+14          ; A=A/B
ffpCmp  =       FFP+20          ; N,Z=TST of the sign of A-B
ffpFlti =       FFP+24          ; A=float(R1)
ffpFltl =       FFP+30          ; A=float(R0:R1)
ffpFixi =       FFP+34          ; R1=int(A)
ffpFixl =       FFP+40          ; R0:R1=int(A)
