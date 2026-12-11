;;; HC11FP behind the MC6839 interface, to load at 4000 in place of
;;; mc6839.s19: the same fmandel_mc6839.s19 runs with either.
        cpu     6809
FPACC1EX:       equ     0
FPACC1MN:       equ     1
MANTSGN1:       equ     4
FPACC2EX:       equ     5
FPACC2MN:       equ     6
MANTSGN2:       equ     9

        org     $4000
        include "hc11fp_mc6839.inc"
        include "hc11fp_mc6809.inc"
