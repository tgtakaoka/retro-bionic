;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Print characters, strings and hex through a polled ACIA.

;;; Print R3 as 8 hex digits
;;; @clobber R0 R3 R5
put_hex32:
        mov.b   #8, r5
        bra     put_hex_loop
        align   2
;;; Print R3's low byte as 2 hex digits
;;; @clobber R0 R3 R5
put_hex8:
        swap.w  r3
        shll.l  #8, r3          ; the low byte to bits 31-24
        mov.b   #2, r5
put_hex_loop:
        rotl.l  #4, r3
        mov.b   r3, r0
        bsr     put_hex4
        sub.b   #1, r5
        bne     put_hex_loop
        rts
        align   2
put_hex4:
        and.b   #$0F, r0
        cmp.b   #10, r0
        blo     put_hex4_dec
        add.b   #'A'-10, r0
        bra     putchar
put_hex4_dec:
        add.b   #'0', r0
        bra     putchar

;;; Print a string
;;; @param R1 the string, NUL-terminated
;;; @clobber R0 R1
puts:
        mov.b   @r1+, r0
        beq     puts_end
        bsr     putchar
        bra     puts
puts_end:
        rts

        align   2
newline:
        mov.b   #$0D, r0
        bsr     putchar
        mov.b   #$0A, r0
        bra     putchar

        align   2
putchar:
        btst.b  #1, @ACIA_status        ; TDRE
        beq     putchar
        mov.b   r0, @ACIA_data
        rts
