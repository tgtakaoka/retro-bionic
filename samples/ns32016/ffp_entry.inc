;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; The entry points of our own fast floating point, ffp.asm, through its
;;; jump table at FFP. Each takes A in R0, B in R1, returns in R0 and may
;;; change R0-R5; FCMP changes only the flags.
FFP:    equ     0x1000          ; above the stack; a short BSR reaches it
FADD:   equ     FFP+0*4         ; R0=R0+R1
FSUB:   equ     FFP+1*4         ; R0=R0-R1
FMUL:   equ     FFP+2*4         ; R0=R0*R1
FDIV:   equ     FFP+3*4         ; R0=R0/R1
FCMP:   equ     FFP+4*4         ; flags=R0 compared with R1
FLTI:   equ     FFP+5*4         ; R0=float(R0.W)
FLTL:   equ     FFP+6*4         ; R0=float(R0)
FIXI:   equ     FFP+7*4         ; R0=int(R0), a word sign extended
FIXL:   equ     FFP+8*4         ; R0=long(R0)
