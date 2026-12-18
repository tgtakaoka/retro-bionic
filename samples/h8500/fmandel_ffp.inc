;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; samples/arith/fmandel.c in float, by calls to our own fast floating
;;; point, ffp.inc, through the jump table of ffp_entry.inc. The calls
;;; keep no register but SP, so every variable lives in the page VARS,
;;; which BR points at: @aa:8 reaches it in two bytes. fmandel to
;;; fmandel_end runs anywhere it is copied.

;;; Print one 79x25 frame of the Mandelbrot set in float: each point is
;;; its escape iteration in hex, or a space if it does not escape in 16.
;;; Halts to system when a NUL is received.
        align   2               ; copied by words
fmandel:
        mov.w   #-12, @vY:8     ; Y=-12
fmandel_y:
        mov.w   #-49, @vX:8     ; X=-49
fmandel_x:
        mov.w   @vX:8, r1
        jsr     @FLTI
        mov.w   #kCA>>16, r2
        mov.w   #kCA&$FFFF, r3
        jsr     @FMUL
        mov.w   r0, @vCA:8
        mov.w   r1, @vCA+2:8    ; CA=X*0.0458
        mov.w   r0, @vA:8
        mov.w   r1, @vA+2:8     ; A=CA
        mov.w   @vY:8, r1
        jsr     @FLTI
        mov.w   #kCB>>16, r2
        mov.w   #kCB&$FFFF, r3
        jsr     @FMUL
        mov.w   r0, @vCB:8
        mov.w   r1, @vCB+2:8    ; CB=Y*0.08333
        mov.w   r0, @vB:8
        mov.w   r1, @vB+2:8     ; B=CB
        clr.w   @vI:8           ; I=0
fmandel_i:
        mov.w   @vB:8, r0
        mov.w   @vB+2:8, r1
        mov.w   r0, r2
        mov.w   r1, r3
        jsr     @FMUL
        mov.w   r0, @vT:8
        mov.w   r1, @vT+2:8     ; T=B*B
        mov.w   @vA:8, r0
        mov.w   @vA+2:8, r1
        mov.w   r0, r2
        mov.w   r1, r3
        jsr     @FMUL           ; A*A
        mov.w   @vT:8, r2
        mov.w   @vT+2:8, r3
        jsr     @FSUB           ; A*A-B*B
        mov.w   @vCA:8, r2
        mov.w   @vCA+2:8, r3
        jsr     @FADD
        mov.w   r0, @vT:8
        mov.w   r1, @vT+2:8     ; T=A*A-B*B+CA
        mov.w   @vA:8, r0
        mov.w   @vA+2:8, r1
        mov.w   @vB:8, r2
        mov.w   @vB+2:8, r3
        jsr     @FMUL           ; A*B
        mov.w   r0, r2
        mov.w   r1, r3
        jsr     @FADD           ; 2*A*B
        mov.w   @vCB:8, r2
        mov.w   @vCB+2:8, r3
        jsr     @FADD
        mov.w   r0, @vB:8
        mov.w   r1, @vB+2:8     ; B=2*A*B+CB
        mov.w   @vT:8, r2
        mov.w   r2, @vA:8
        mov.w   @vT+2:8, r2
        mov.w   r2, @vA+2:8     ; A=T
        mov.w   r0, r2
        mov.w   r1, r3
        jsr     @FMUL
        mov.w   r0, @vT:8
        mov.w   r1, @vT+2:8     ; T=B*B
        mov.w   @vA:8, r0
        mov.w   @vA+2:8, r1
        mov.w   r0, r2
        mov.w   r1, r3
        jsr     @FMUL           ; A*A
        mov.w   @vT:8, r2
        mov.w   @vT+2:8, r3
        jsr     @FADD           ; A*A+B*B
        mov.w   #k4>>16, r2
        mov.w   #k4&$FFFF, r3
        jsr     @FCMP
        bgt     print_i         ; if A*A+B*B>4
        add.w   #1, @vI:8       ; I+=1
        cmp.w   #16, @vI:8
        blt     fmandel_i       ; if I<16
        mov.b   #" ", r0
        bra     print_char
print_i:
        mov.w   @vI:8, r0
        cmp.b   #10, r0
        bhs     print_i2        ; if I>=10
        add.b   #"0", r0
        bra     print_char
print_i2:
        add.b   #"A"-10, r0
print_char:
        jsr     @putchar
        jsr     @getchar
        bcc     next_x          ; no char
        tst.b   r0
        bne     next_x          ; not NUL
        trapa   #15             ; halt to system
next_x:
        add.w   #1, @vX:8       ; X+=1
        cmp.w   #30, @vX:8
        blt     fmandel_x       ; if X<30
        jsr     @newline
        add.w   #1, @vY:8       ; Y+=1
        cmp.w   #13, @vY:8
        blt     fmandel_y       ; if Y<13
        rts
fmandel_end:

;;; 0.0458, 0.08333 and 4.0 in float
kCA:    equ     $3D3B98C8
kCB:    equ     $3DAAA8EB
k4:     equ     $40800000

;;; Workspace in the page VARS: floats, then words
vA:     equ     VARS+$00
vB:     equ     VARS+$04
vCA:    equ     VARS+$08
vCB:    equ     VARS+$0C
vT:     equ     VARS+$10
vY:     equ     VARS+$14
vX:     equ     VARS+$16
vI:     equ     VARS+$18

;;; Local Variables:
;;; mode: asm
;;; End:
;;; vim: set ft=asm et ts=4 sw=4:
