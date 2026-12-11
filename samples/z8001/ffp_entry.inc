;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; The entry points of our own fast floating point, ffp.asm, through its
;;; jump table at FFP, segmented. Each takes A in RR0, B in RR2, returns
;;; in RR0 and may change R0-R7; FCMP changes only the flags.
FFP:    equ     00005000H       ; segment 0
FADD:   equ     FFP+0*6         ; RR0=RR0+RR2
FSUB:   equ     FFP+1*6         ; RR0=RR0-RR2
FMUL:   equ     FFP+2*6         ; RR0=RR0*RR2
FDIV:   equ     FFP+3*6         ; RR0=RR0/RR2
FCMP:   equ     FFP+4*6         ; flags=RR0 compared with RR2
FLTI:   equ     FFP+5*6         ; RR0=float(R1)
FLTL:   equ     FFP+6*6         ; RR0=float(RR0)
FIXI:   equ     FFP+7*6         ; R1=int(RR0)
FIXL:   equ     FFP+8*6         ; RR0=long(RR0)
