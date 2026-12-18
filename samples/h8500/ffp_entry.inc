;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; The entry points of our own fast floating point, ffp.asm, through its
;;; jump table. Each takes A in R0:R1, B in R2:R3, returns in R0:R1 and
;;; may change R2-R6; FCMP changes only the flags. ffp.s19 loads at FFP;
;;; its code is position independent, and the includer sets FFP_AT to
;;; where it runs.
FFP:    equ     $4000
FFP_SIZE:       equ     $500    ; the most it takes
FADD:   equ     FFP_AT+0*4         ; R0:R1=R0:R1+R2:R3
FSUB:   equ     FFP_AT+1*4         ; R0:R1=R0:R1-R2:R3
FMUL:   equ     FFP_AT+2*4         ; R0:R1=R0:R1*R2:R3
FDIV:   equ     FFP_AT+3*4         ; R0:R1=R0:R1/R2:R3
FCMP:   equ     FFP_AT+4*4         ; flags=R0:R1 compared with R2:R3
FLTI:   equ     FFP_AT+5*4         ; R0:R1=float(R1)
FLTL:   equ     FFP_AT+6*4         ; R0:R1=float(R0:R1)
FIXI:   equ     FFP_AT+7*4         ; R1=int(R0:R1), R0 its sign extension
FIXL:   equ     FFP_AT+8*4         ; R0:R1=long(R0:R1)
