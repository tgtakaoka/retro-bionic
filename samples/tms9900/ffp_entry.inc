*** -*- mode: asm; mode: flyspell-prog; -*-
*** The entry points of our own fast floating point, ffp.asm, through
*** its jump table at FFP, called by BL. A and the result are in R0:R1,
*** B in R2:R3, a float's high word in R0 or R2. Each entry may change
*** R0-R8, keeps R9-R15 but R11, the link; FCMP keeps every register.
FFP:    equ     >3000
FADD:   equ     FFP+0*4         R0:R1=R0:R1+R2:R3
FSUB:   equ     FFP+1*4         R0:R1=R0:R1-R2:R3
FMUL:   equ     FFP+2*4         R0:R1=R0:R1*R2:R3
FDIV:   equ     FFP+3*4         R0:R1=R0:R1/R2:R3
FCMP:   equ     FFP+4*4         ST=R0:R1 compared with R2:R3
FLTI:   equ     FFP+5*4         R0:R1=float(R1)
FLTL:   equ     FFP+6*4         R0:R1=float(R0:R1)
FIXI:   equ     FFP+7*4         R1=int(R0:R1)
FIXL:   equ     FFP+8*4         R0:R1=long(R0:R1)
