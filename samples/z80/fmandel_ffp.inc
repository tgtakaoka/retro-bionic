;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in single precision by calls to our own
;;; fast floating point firmware (ffp.asm), in the order of
;;; ../mc68000's calls to MC68343 FFP: 2*A*B is A*B added to itself.
;;; A is DE:HL and B the float IX points to, each float 4 bytes in
;;; memory, the low byte first. Z80 code, which the Z180, Z280 and Z380
;;; harnesses share; a NUL from the console halts to the debugger.

        align   2
;;; 32-bit float variables
vCA:    ds      4
vCB:    ds      4
vA:     ds      4
vB:     ds      4
vQ:     ds      4
vT:     ds      4
;;; 8-bit integer variables
vY:     ds      1
vX:     ds      1
vI:     ds      1

        align   2
kCA:    dw      98C8H, 3D3BH    ; 0.0458
kCB:    dw      0A8EBH, 3DAAH   ; 0.08333
k4:     dw      0000H, 4080H    ; 4.0

        align   2
fmandel:
        ld      A, -12
        ld      (vY), A         ; Y=-12
fmandel_y:
        ld      A, -49
        ld      (vX), A         ; X=-49
fmandel_x:
        ld      A, (vX)
        call    fp_int8
        ld      IX, kCA
        call    ffpMul
        ld      (vCA), HL
        ld      (vCA+2), DE     ; CA=X*0.0458
        ld      (vA), HL
        ld      (vA+2), DE      ; A=CA
        ld      A, (vY)
        call    fp_int8
        ld      IX, kCB
        call    ffpMul
        ld      (vCB), HL
        ld      (vCB+2), DE     ; CB=Y*0.08333
        ld      (vB), HL
        ld      (vB+2), DE      ; B=CB
        xor     A
        ld      (vI), A         ; I=0
fmandel_i:
        ld      HL, (vB)
        ld      DE, (vB+2)
        ld      IX, vB
        call    ffpMul
        ld      (vQ), HL
        ld      (vQ+2), DE      ; Q=B*B
        ld      HL, (vA)
        ld      DE, (vA+2)
        ld      IX, vA
        call    ffpMul          ; A*A
        ld      IX, vQ
        call    ffpSub          ; A*A-B*B
        ld      IX, vCA
        call    ffpAdd
        ld      (vT), HL
        ld      (vT+2), DE      ; T=A*A-B*B+CA
        ld      HL, (vA)
        ld      DE, (vA+2)
        ld      IX, vB
        call    ffpMul
        ld      (vQ), HL
        ld      (vQ+2), DE      ; Q=A*B
        ld      IX, vQ
        call    ffpAdd          ; 2*A*B
        ld      IX, vCB
        call    ffpAdd
        ld      (vB), HL
        ld      (vB+2), DE      ; B=2*A*B+CB
        ld      HL, (vT)
        ld      (vA), HL
        ld      HL, (vT+2)
        ld      (vA+2), HL      ; A=T
        ld      HL, (vB)
        ld      DE, (vB+2)
        ld      IX, vB
        call    ffpMul
        ld      (vQ), HL
        ld      (vQ+2), DE      ; Q=B*B
        ld      HL, (vA)
        ld      DE, (vA+2)
        ld      IX, vA
        call    ffpMul          ; A*A
        ld      IX, vQ
        call    ffpAdd          ; A*A+B*B
        ld      IX, k4
        call    ffpCmp
        jr      Z, fmandel_next_i
        jr      NC, fmandel_print_i ; if A*A+B*B>4
fmandel_next_i:
        ld      HL, vI
        inc     (HL)            ; I+=1
        ld      A, (HL)
        cp      16
        jp      C, fmandel_i    ; if I<16
        ld      A, ' '
        jr      fmandel_print_char
fmandel_print_i:
        ld      A, (vI)
        ld      HL, fmandel_table
        add     A, L
        ld      L, A
        ld      A, H
        adc     A, 0
        ld      H, A
        ld      A, (HL)
fmandel_print_char:
        call    putchar
        call    getchar
        jr      NC, fmandel_next_x ; no input
        or      A
        jr      NZ, fmandel_next_x
        jp      halt_to_system  ; NUL received
fmandel_next_x:
        ld      HL, vX
        inc     (HL)            ; X+=1
        ld      A, (HL)
        cp      30
        jp      NZ, fmandel_x   ; if X<30
        call    newline
        ld      HL, vY
        inc     (HL)            ; Y+=1
        ld      A, (HL)
        cp      13
        jp      NZ, fmandel_y   ; if Y<13
        ret

fmandel_table:
        db      '0123456789ABCDEF'

        align   2
;;; Float of an 8-bit integer
;;; @param A integer
;;; @return DE:HL float
fp_int8:
        ld      L, A
        rla
        sbc     A, A
        ld      H, A
        jp      ffpFlti
