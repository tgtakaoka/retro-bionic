;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; The zero page of the Rankin/Wozniak floating point routines
;;; (wozfp.inc), at the listing's addresses, and the entry points of
;;; their firmware, wozfp.asm, through its jump table at WOZFP.
SIGN    =       $03
X2      =       $04             ; exponent 2
M2      =       $05             ; mantissa 2, 3 bytes
X1      =       $08             ; exponent 1
M1      =       $09             ; mantissa 1, 3 bytes
E       =       $0C             ; scratch, 4 bytes
Z       =       $10             ; 4 bytes
T       =       $14             ; 4 bytes
SEXP    =       $18             ; 4 bytes
INT     =       $1C

WOZFP           =       $1C00
wozfpLog        =       WOZFP+0  ; X1/M1=ln(X1/M1)
wozfpLog10      =       WOZFP+3  ; X1/M1=log10(X1/M1)
wozfpExp        =       WOZFP+6  ; X1/M1=exp(X1/M1)
wozfpAdd        =       WOZFP+9  ; X1/M1=X1/M1+X2/M2
wozfpSub        =       WOZFP+12 ; X1/M1=X2/M2-X1/M1
wozfpMul        =       WOZFP+15 ; X1/M1=X1/M1*X2/M2
wozfpDiv        =       WOZFP+18 ; X1/M1=X2/M2/X1/M1
wozfpFloat      =       WOZFP+21 ; X1/M1=float(M1:M1+1)
wozfpFix        =       WOZFP+24 ; M1:M1+1=fix(X1/M1)
