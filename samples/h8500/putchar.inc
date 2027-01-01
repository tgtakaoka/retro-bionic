;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Print characters, strings and hex through a polled ACIA.

;;; Print a NUL-terminated string
;;; @param R2 string
;;; @clobber R0 R2
puts:
        mov.b   @r2+, r0
        beq     puts_end
        bsr     putchar
        bra     puts
puts_end:
        rts

;;; Print uint16_t in hex
;;; @param R0 value
;;; @clobber R0
put_hex16:
        mov.w   r0, @-sp
        swap    r0
        bsr     put_hex8
        mov.w   @sp+, r0
put_hex8:
        mov.w   r0, @-sp
        shlr.b  r0
        shlr.b  r0
        shlr.b  r0
        shlr.b  r0
        bsr     put_hex4
        mov.w   @sp+, r0
put_hex4:
        and.b   #$0F, r0
        cmp.b   #10, r0
        blo     put_hex4_dec
        add.b   #"A"-10, r0
        bra     putchar
put_hex4_dec:
        add.b   #"0", r0
        bra     putchar

newline:
        mov.b   #$0D, r0
        bsr     putchar
        mov.b   #$0A, r0
putchar:
        btst.b  #1, @ACIA_status        ; TDRE
        beq     putchar
        mov.b   r0, @ACIA_data:16
        rts
