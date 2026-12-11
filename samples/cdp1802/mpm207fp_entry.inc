;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; The registers of mpm207fp (mpm207fp.inc), named as in RCA's MPM-207,
;;; and the entry points of its firmware, mpm207fp.asm, through its jump
;;; table at MPM207FP. Each is called by SCRT, SEP R5 with an inline
;;; address, and returns by SEP R6.
fMA:    equ     R12             ; the address of operand #2
fMQ:    equ     R13             ; exponent and mantissa bits 23-16
fAC:    equ     R14             ; mantissa bits 15-0

MPM207FP:       equ     X'4000'
FADD:           equ     MPM207FP+0      ; MQ;AC=MQ;AC+M(MA)
FSUB:           equ     MPM207FP+3      ; MQ;AC=MQ;AC-M(MA)
FMPY:           equ     MPM207FP+6      ; MQ;AC=MQ;AC*M(MA)
FFLT:           equ     MPM207FP+9      ; MQ;AC=float(R7)
