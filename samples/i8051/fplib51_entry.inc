;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; GmEsoft's FPLIB-51 as debugger/i8051/tools/fplib51-convert.py places
;;; it: a jump table at 4000H, the FP executive's registers in internal
;;; RAM 21H-4EH and its flags in 20H.
fp_run_pc:      equ     4000H   ; run the P-code after the call
fp_run_cdptr:   equ     4003H   ; run the P-code at DPTR in program memory
fp_data:        equ     20H     ; internal RAM the package uses
fp_data_end:    equ     4FH

;;; FP executive P-code on a stack of X, Y, Z and T. A float is IEEE
;;; single precision high byte first.
FP_RET:         equ     01H     ; back to the caller
FP_PUSH:        equ     03H     ; roll the stack up, keeping X
FP_STOX:        equ     04H     ; +addr(2): store X to external memory
FP_RCLX:        equ     05H     ; +addr(2): push from external memory
FP_ADD:         equ     08H     ; X=Y+X, pop
FP_SUB:         equ     09H     ; X=Y-X, pop
FP_MUL:         equ     0AH     ; X=Y*X, pop
FP_CHS:         equ     0DH     ; X=-X
FP_ENTER:       equ     20H     ; +float(4): push an immediate
