;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; The entry points of our own fast floating point, ffp.asm, through its
;;; jump table. Each takes A in R0:R1, B in R2:R3, returns in R0:R1 and
;;; may change R2-R6; FCMP changes only the flags. ffp.s19 loads and
;;; runs at FFP.
FFP:    equ     $4000
FADD:   equ     FFP+0*4     ; R0:R1=R0:R1+R2:R3
FSUB:   equ     FFP+1*4     ; R0:R1=R0:R1-R2:R3
FMUL:   equ     FFP+2*4     ; R0:R1=R0:R1*R2:R3
FDIV:   equ     FFP+3*4     ; R0:R1=R0:R1/R2:R3
FCMP:   equ     FFP+4*4     ; flags=R0:R1 compared with R2:R3
FLTI:   equ     FFP+5*4     ; R0:R1=float(R1)
FLTL:   equ     FFP+6*4     ; R0:R1=float(R0:R1)
FIXI:   equ     FFP+7*4     ; R1=int(R0:R1), R0 its sign extension
FIXL:   equ     FFP+8*4     ; R0:R1=long(R0:R1)
