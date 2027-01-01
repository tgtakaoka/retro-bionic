;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; samples/arith/fmandel.c in float, by calls to our own fast floating
;;; point, ffp.inc, through the jump tables of ffp_entry.inc. The calls
;;; keep no register but SP, so every variable lives at VARS.

;;; Print one 79x25 frame of the Mandelbrot set in float: each point is
;;; its escape iteration in hex, or a space if it does not escape in 16.
;;; Halts to system when a NUL is received.
fmandel:
        mov.b   #-12&$FF, r0l
        mov.b   r0l, @vY:8      ; Y=-12
fmandel_y:
        mov.b   @vY:8, r1l
        mov.w   #kCB>>16, r2
        mov.w   #kCB&$FFFF, r3
        bsr     scale
        mov.w   r0, @vCB
        mov.w   r1, @vCB+2      ; CB=Y*0.08333
        mov.b   #-49&$FF, r0l
        mov.b   r0l, @vX:8      ; X=-49
fmandel_x:
        mov.b   @vX:8, r1l
        mov.w   #kCA>>16, r2
        mov.w   #kCA&$FFFF, r3
        bsr     scale
        mov.w   r0, @vCA
        mov.w   r1, @vCA+2      ; CA=X*0.0458
        mov.w   r0, @vA
        mov.w   r1, @vA+2       ; A=CA
        mov.w   @vCB, r0
        mov.w   @vCB+2, r1
        mov.w   r0, @vB
        mov.w   r1, @vB+2       ; B=CB
        mov.b   #0, r0l
        mov.b   r0l, @vI:8      ; I=0
        bra     fmandel_i

;;; R0:R1=float(R1L)*R2:R3
scale:
        mov.b   #0, r1h
        mov.b   r1l, r1l
        bpl     scale_positive
        dec.b   r1h
scale_positive:
        push    r2
        push    r3
        jsr     @FLTI
        pop     r3
        pop     r2
        jmp     @FMUL

fmandel_i:
        mov.w   @vB, r0
        mov.w   @vB+2, r1
        mov.w   r0, r2
        mov.w   r1, r3
        jsr     @FMUL
        mov.w   r0, @vT
        mov.w   r1, @vT+2       ; T=B*B
        mov.w   @vA, r0
        mov.w   @vA+2, r1
        mov.w   r0, r2
        mov.w   r1, r3
        jsr     @FMUL           ; A*A
        mov.w   @vT, r2
        mov.w   @vT+2, r3
        jsr     @FSUB           ; A*A-B*B
        mov.w   @vCA, r2
        mov.w   @vCA+2, r3
        jsr     @FADD
        mov.w   r0, @vT
        mov.w   r1, @vT+2       ; T=A*A-B*B+CA
        mov.w   @vA, r0
        mov.w   @vA+2, r1
        mov.w   @vB, r2
        mov.w   @vB+2, r3
        jsr     @FMUL           ; A*B
        mov.w   r0, r2
        mov.w   r1, r3
        jsr     @FADD           ; 2*A*B
        mov.w   @vCB, r2
        mov.w   @vCB+2, r3
        jsr     @FADD
        mov.w   r0, @vB
        mov.w   r1, @vB+2       ; B=2*A*B+CB
        mov.w   @vT, r2
        mov.w   @vT+2, r3
        mov.w   r2, @vA
        mov.w   r3, @vA+2       ; A=T
        mov.w   r0, r2
        mov.w   r1, r3
        jsr     @FMUL
        mov.w   r0, @vT
        mov.w   r1, @vT+2       ; T=B*B
        mov.w   @vA, r0
        mov.w   @vA+2, r1
        mov.w   r0, r2
        mov.w   r1, r3
        jsr     @FMUL           ; A*A
        mov.w   @vT, r2
        mov.w   @vT+2, r3
        jsr     @FADD           ; A*A+B*B
        mov.w   #k4>>16, r2
        mov.w   #k4&$FFFF, r3
        jsr     @FCMP
        bgt     print_i         ; if A*A+B*B>4
        mov.b   @vI:8, r0l
        inc.b   r0l
        mov.b   r0l, @vI:8      ; I+=1
        cmp.b   #16, r0l
        bhs     print_space
        jmp     @fmandel_i      ; if I<16
print_space:
        mov.b   #" ", r0l
        bra     print_char
print_i:
        mov.b   @vI:8, r0l
        add.b   #"0", r0l
        cmp.b   #"9"+1, r0l
        blo     print_char      ; if I<10
        add.b   #"A"-"9"-1, r0l
print_char:
        jsr     @putchar
        jsr     @getchar
        bcc     next_x          ; no char
        mov.b   r0l, r0l
        bne     next_x          ; not NUL
        jsr     @@VEC_HALT      ; halt to system
next_x:
        mov.b   @vX:8, r0l
        inc.b   r0l
        mov.b   r0l, @vX:8      ; X+=1
        cmp.b   #30, r0l
        beq     next_y
        jmp     @fmandel_x      ; if X<30
next_y:
        jsr     @newline
        mov.b   @vY:8, r0l
        inc.b   r0l
        mov.b   r0l, @vY:8      ; Y+=1
        cmp.b   #13, r0l
        beq     fmandel_return
        jmp     @fmandel_y      ; if Y<13
fmandel_return:
        rts

;;; 0.0458, 0.08333 and 4.0 in float
kCA:    equ     $3D3B98C8
kCB:    equ     $3DAAA8EB
k4:     equ     $40800000

;;; Workspace at VARS, which @aa:8 reaches: floats, then bytes
vA:     equ     VARS+$00
vB:     equ     VARS+$04
vCA:    equ     VARS+$08
vCB:    equ     VARS+$0C
vT:     equ     VARS+$10
vY:     equ     VARS+$14
vX:     equ     VARS+$15
vI:     equ     VARS+$16

;;; Local Variables:
;;; mode: asm
;;; End:
;;; vim: set ft=asm et ts=4 sw=4:
