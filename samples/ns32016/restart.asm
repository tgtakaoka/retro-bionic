;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Page faults under every kind of instruction. Needs the MMU: I MMU,
;;; then R. Each body runs once with its pages there and then with none: the
;;; abort handler brings in a page at a time and returns to the instruction.
;;; Registers, flags and memory must come out the same. The code lies across
;;; a page boundary, split at each of its first |splits| bytes. First in user
;;; mode, then in supervisor mode on SP1.
        include "ns32016.inc"
        include "../mc6800/mc6850.inc"

MMU:    equ     0xFFFC40        ; NS32532 page tables
PTB0:   equ     MMU+0
PTB1:   equ     MMU+4
IVAR0:  equ     MMU+8
TEAR:   equ     MMU+16
MCR:    equ     MMU+20
MSR:    equ     MMU+24

PG_V:   equ     0x001
PG_KW:  equ     0x003           ; valid, supervisor read and write
PG_UW:  equ     0x007           ; valid, user read and write

stack:  equ     0x4000          ; SP0
pd:     equ     0x8000          ; page directory, 4 MB an entry
pt0:    equ     0x9000
pt1:    equ     0xA000
pt2:    equ     0xB000
pt3:    equ     0xC000

;;; The second page of each pair; the body's memory is |reach| bytes on
;;; either side of it. The frames are neither in order nor adjacent.
SRC:    equ     0x5A4000
DST:    equ     0xA5D000
STK:    equ     0x6F8000
COD:    equ     0x936000
reach:  equ     64
SRC0F:  equ     0x23000
SRC1F:  equ     0x20000
DST0F:  equ     0x26000
DST1F:  equ     0x29000
STK0F:  equ     0x2F000
STK1F:  equ     0x2C000
COD0F:  equ     0x32000
COD1F:  equ     0x35000

splits: equ     16
results:        equ     12      ; R0-R7, FP, SP1, where it ended, PSR
max_faults:     equ     40

        org     0
        br      init

        org     0x10
module: .double 0               ; static base
        .double 0               ; link base
        .double 0               ; program base
        .double 0

        org     0x20
dispatch:
        .word   module, isr_other ; NVI
        .word   module, isr_other ; NMI
        .word   module, isr_abt   ; ABT
        .word   module, isr_other ; SLAVE
        .word   module, isr_other ; ILL
        .word   module, isr_svc   ; SVC
        .word   module, isr_other ; DVZ
        .word   module, isr_other ; FLG
        .word   module, halt_to_system ; BPT
        .word   module, isr_other ; TRC
        .word   module, isr_other ; UND

        org     0x80
module_u:
        .double DST-32          ; the body's SB
        .double 0
        .double 0
        .double 0

        org     0x100
init:
        lprd    sp, stack
        lprd    intbase, dispatch
        lprw    mod, module
        setcfg  []
        movb    CDS_RESET_gc, @ACIA_control ; Master reset
        movb    WSB_8N1_gc, @ACIA_control   ; 8 bits + No Parity + 1 Stop Bits

        movd    0, @MCR
        bsr     make_tables
        movd    pd, @PTB0
        movd    pd, @PTB1
        movd    3, @MCR         ; translate user and supervisor
        addr    @text_start, r1
        bsr     puts

        movqd   0, @bad
        movqd   0, @all_faults
        movqd   0, @sb_user
        movw    PSR_U|PSR_S, @mode
        addr    @text_user, r1
        bsr     puts
        bsr     run_tests
        movw    PSR_S, @mode
        addr    @text_super, r1
        bsr     puts
        bsr     run_tests

        addr    @text_faults, r1
        bsr     puts
        movd    @all_faults, r1
        bsr     print_dec
        addr    @text_sb, r1
        bsr     puts
        movd    @sb_user, r1
        bsr     print_dec
        addr    @text_bad, r1
        bsr     puts
        movd    @bad, r1
        bsr     print_dec
        bsr     newline
halt_to_system:
        movd    0, @MCR
        bpt

;;; Every test of the table
run_tests:
        addr    @tests, @test
        addr    @pages, @map_at
run_test:
        movd    @test, r6
        movd    0(r6), @body
        cmpqd   0, @body
        beq     run_tests_done
        movd    4(r6), @body_end
        movqd   0, @faults
        movqd   0, @wrong

        movqd   1, @present     ; the run to compare with
        movqd   0, @split
        bsr     run_body
        bsr     save_result

        movqd   0, @present
        movqd   1, @split
run_split:
        bsr     run_body
        bsr     compare_result
        addqd   1, @split
        cmpd    @split, splits
        ble     run_split

        movd    @test, r1
        movd    12(r1), r1
        bsr     puts
        addr    @text_space, r1
        bsr     puts
        movd    @faults, r1
        bsr     print_dec
        addd    @faults, @all_faults
        cmpqd   0, @faults
        beq     run_test_bad    ; no page was ever missing
        cmpqd   0, @wrong
        beq     run_test_ok
run_test_bad:
        addqd   1, @bad
        addr    @text_wrong, r1
        bsr     puts
        movd    @wrong, r1
        bsr     print_dec
        addr    @text_at, r1
        bsr     puts
        movd    @wrong_split, r1
        bsr     print_dec
        addr    @text_what, r1
        bsr     puts
        movd    @wrong_what, r1
        bsr     print_dec
run_test_ok:
        bsr     newline
        addd    16, @test
        br      run_test
run_tests_done:
        ret     0

;;; Run @body at COD-@split, or COD+32 if @split is 0, in @mode with the
;;; pages valid or not; the outcome in |result|
run_body:
        bsr     fill_memory
;;; copy the body into its frames a byte at a time
        movd    @body, r1
        movd    COD+32, r2
        cmpqd   0, @split
        beq     run_body_place
        movd    COD, r2
        subd    @split, r2
run_body_place:
        movd    r2, @start
run_body_copy:
        movd    r2, r3          ; its frame: by hand, the page may be absent
        andd    0xFFF, r3
        cmpd    r2, COD
        bge     run_body_high
        addd    COD0F, r3
        br      run_body_byte
run_body_high:
        addd    COD1F, r3
run_body_byte:
        movb    0(r1), 0(r3)
        addqd   1, r1
        addqd   1, r2
        cmpd    r1, @body_end
        blt     run_body_copy

        movd    PG_UW, r0
        cmpqd   0, @present
        bne     run_body_map
        movd    PG_UW-PG_V, r0
run_body_map:
        bsr     map_pages
        movqd   0, @count

        bispsrw PSR_S
        lprd    sp, STK+8
        bicpsrw PSR_S
        movw    @mode, tos      ; the frame RETT takes
        movw    module_u, tos
        movd    @start, tos
        lprd    fp, SRC-16
        movd    5, r0
        movd    SRC-6, r1
        movd    DST-6, r2
        movd    0x12345678, r3
        movd    3, r4
        movd    SRC-4, r5
        movd    DST-4, r6
        movd    0x89ABCDEF, r7
        rett    0

;;; The body is done: its registers, flags and the rest
isr_svc:
        movd    r0, @result+0
        movd    r1, @result+4
        movd    r2, @result+8
        movd    r3, @result+12
        movd    r4, @result+16
        movd    r5, @result+20
        movd    r6, @result+24
        movd    r7, @result+28
        sprd    fp, @result+32
        bispsrw PSR_S
        sprd    sp, r0
        bicpsrw PSR_S
        movd    r0, @result+36
        movd    0(sp), r0
        subd    @start, r0      ; where it ended
        movd    r0, @result+40
        movzwd  6(sp), r0       ; PSR
        movd    r0, @result+44
        adjspb  -8              ; drop the frame
        addd    @count, @faults
        movd    PG_UW, r0       ; all pages back, to look at them
        bsr     map_pages
        ret     0

;;; Translation fault or protection violation: bring the page in, and on
isr_abt:
        save    [r0,r1,r2]
        addqd   1, @count
        cmpd    @count, max_faults
        bgt     abt_fatal
        movd    @TEAR, r0
        movd    r0, r1
        lshd    -12, r1
        cmpqd   0, r1
        beq     abt_low
        addr    @pages, r2
abt_find:
        cmpqd   0, 0(r2)
        beq     abt_fatal
        cmpd    r1, 0(r2)
        beq     abt_found
        addd    12, r2
        br      abt_find
abt_found:
        movd    4(r2), r1       ; its entry
        tbitb   0, 0(r1)
        bfs     abt_fatal       ; was there
        sbitb   0, 0(r1)
        movd    r0, @IVAR0
        restore [r0,r1,r2]
        rett    0
;;; Page 0: RETT's read of the module descriptor, if as the user
abt_low:
        tbitb   3, @MSR
        bfc     abt_fatal
        addqd   1, @sb_user
        addqd   -1, @count
        movd    PG_UW, @pt0
        movd    r0, @IVAR0
        restore [r0,r1,r2]
        rett    0

abt_fatal:
        addr    @text_abt, r1
        br      fatal
isr_other:
        save    [r0,r1,r2]
        addr    @text_trap, r1
;;; A trap nobody can go on from. SP0 holds r0-r2 and the frame.
fatal:
        bsr     puts
        movd    12(sp), r1
        bsr     print_hex
        addr    @text_start_at, r1
        bsr     puts
        movd    @start, r1
        bsr     print_hex
        addr    @text_tear, r1
        bsr     puts
        movd    @TEAR, r1
        bsr     print_hex
        addr    @text_msr, r1
        bsr     puts
        movd    @MSR, r1
        bsr     print_hex
        bsr     newline
        br      halt_to_system

;;; The memory around each boundary back to its pattern
;;; @clobber R0 R1 R2 R3
fill_memory:
        movd    0x01234567, r3
        addr    @regions, r2
fill_region:
        movd    0(r2), r1
        cmpqd   0, r1
        beq     fill_pointer
        movd    reach/4, r0
fill_double:
        movd    r3, 0(r1)
        addd    0x1F3D5B79, r3
        addqd   4, r1
        addqd   -1, r0
        cmpqd   0, r0
        bne     fill_double
        addqd   4, r2
        br      fill_region
fill_pointer:
        movd    DST+4, @SRC1F+32 ; a pointer, for memory relative
        ret     0

;;; The reference: registers and memory
;;; @clobber R0 R1 R2 R3
save_result:
        addr    @result, r1
        addr    @expect, r2
        movd    results, r0
        movsd   []
        addr    @expect_memory, r2
        addr    @regions, r3
save_region:
        movd    0(r3), r1
        cmpqd   0, r1
        beq     save_done
        movd    reach/4, r0
        movsd   []
        addqd   4, r3
        br      save_region
save_done:
        ret     0

;;; @clobber R0 R1 R2 R3 R4
compare_result:
        movqd   1, r4           ; what differs: 1 to 12 a register
        addr    @result, r1
        addr    @expect, r2
compare_register:
        cmpd    0(r1), 0(r2)
        bne     compare_wrong
        addqd   4, r1
        addqd   4, r2
        addqd   1, r4
        cmpd    r4, results
        ble     compare_register
        movd    100, r4         ; 100 on: a region
        addr    @expect_memory, r2
        addr    @regions, r3
compare_region:
        movd    0(r3), r1
        cmpqd   0, r1
        beq     compare_done
        movd    reach/4, r0
        cmpsd   []
        bne     compare_wrong
        addqd   4, r3
        addqd   1, r4
        br      compare_region
compare_wrong:
        addqd   1, @wrong
        movd    @split, @wrong_split
        movd    r4, @wrong_what
compare_done:
        ret     0

;;; The eight pages' entries: their frames and |flags|
;;; @param R0 flags
;;; @clobber R1 R2 R3
map_pages:
        addr    @pages, r2
map_page:
        movd    0(r2), r1
        cmpqd   0, r1
        beq     map_done
        ashd    12, r1
        movd    8(r2), r3
        ord     r0, r3
        movd    4(r2), r2
        movd    r3, 0(r2)
        movd    r1, @IVAR0
        addd    12, @map_at
        movd    @map_at, r2
        br      map_page
map_done:
        addr    @pages, @map_at
        ret     0

;;; The first 256 KB and the devices' page map to themselves for the
;;; supervisor; the rest is not there
make_tables:
        movd    pd, r1
        movd    0x5000/4, r0
make_clear:
        movqd   0, 0(r1)
        addqd   4, r1
        addqd   -1, r0
        cmpqd   0, r0
        bne     make_clear
        movd    pt0|PG_UW, @pd+0
        movd    pt1|PG_UW, @pd+4
        movd    pt2|PG_UW, @pd+8
        movd    pt3|PG_UW, @pd+12
        movd    pt0, r1
        movd    PG_KW, r2
        movd    64, r0
make_low:
        movd    r2, 0(r1)
        addd    0x1000, r2
        addqd   4, r1
        addqd   -1, r0
        cmpqd   0, r0
        bne     make_low
        movd    0xFFF000|PG_KW, @pt3+0xFFC
        ret     0

print_hex:
        save    [r0,r2,r3]
        movd    r1, r3
        movd    6, r2
        lshd    8, r3
print_hex_digit:
        movd    r3, r0
        lshd    -28, r0
        lshd    4, r3
        addd    '0', r0
        cmpd    r0, '9'
        ble     print_hex_put
        addd    'A'-'9'-1, r0
print_hex_put:
        bsr     putchar
        addqd   -1, r2
        cmpqd   0, r2
        bne     print_hex_digit
        restore [r0,r2,r3]
        ret     0

;;; Print unsigned decimal
;;; @param R1
;;; @clobber R0 R1 R2
print_dec:
        movqd   0, r2
print_dec_digit:
        movd    r1, r0
        quod    10, r1
        movd    r1, tos
        muld    10, r1
        subd    r1, r0
        addd    '0', r0
        movd    tos, r1
        movd    r0, tos
        addqd   1, r2
        cmpqd   0, r1
        bne     print_dec_digit
print_dec_put:
        movd    tos, r0
        bsr     putchar
        addqd   -1, r2
        cmpqd   0, r2
        bne     print_dec_put
        ret     0

;;; Print NUL terminated string
;;; @param R1
;;; @clobber R0 R1
puts:
        movb    0(r1), r0
        cmpqb   0, r0
        beq     puts_exit
        bsr     putchar
        addqd   1, r1
        br      puts
puts_exit:
        ret     0

newline:
        movb    0x0D, r0
        bsr     putchar
        movb    0x0A, r0
;;; Put character
;;; @param R0
putchar:
        tbitb   1, @ACIA_status ; TDRE
        bfc     putchar
        movb    r0, @ACIA_data
        ret     0

;;; The bodies. R0 5, R1 SRC-6, R2 DST-6, R3 12345678, R4 3, R5 SRC-4,
;;; R6 DST-4, R7 89ABCDEF, FP SRC-16, SB DST-32 and SP1 STK+8: an operand
;;; at 2(r5) or 2(r6) lies across the boundary. SVC ends each.
body_read:
        movd    2(r5), r3
        svc
body_read_end:
body_write:
        movd    r3, 2(r6)
        svc
body_write_end:
body_copy:
        movd    2(r5), 2(r6)
        svc
body_copy_end:
body_add:
        addd    2(r5), 2(r6)
        svc
body_add_end:
body_subc:
        subcd   2(r5), 2(r6)
        svc
body_subc_end:
body_mul:
        muld    2(r5), 2(r6)
        svc
body_mul_end:
body_quo:
        quod    2(r5), 2(r6)
        svc
body_quo_end:
body_rem:
        remd    2(r5), 2(r6)
        svc
body_rem_end:
body_mod:
        modd    2(r5), 2(r6)
        svc
body_mod_end:
body_mei:
        meid    2(r5), 2(r6)
        svc
body_mei_end:
body_dei:
        movqd   0, r3
        deid    2(r5), r2
        svc
body_dei_end:
body_movm:
        movmd   2(r5), 2(r6), 4
        svc
body_movm_end:
body_cmpm:
        cmpmd   2(r5), 2(r6), 4
        svc
body_cmpm_end:
body_movs:
        movsd   []
        svc
body_movs_end:
body_movsb:
        movd    13, r0
        movsb   []
        svc
body_movsb_end:
body_movs_back:
        movd    SRC+10, r1
        movd    DST+10, r2
        movsd   [b]
        svc
body_movs_back_end:
body_cmps:
        cmpsb   []
        svc
body_cmps_end:
body_skps:
        skpsw   []
        svc
body_skps_end:
body_save:
        save    [r0,r1,r2,r3,r4,r5,r6,r7]
        movqd   0, r3
        movqd   0, r7
        restore [r0,r1,r2,r3,r4,r5,r6,r7]
        svc
body_save_end:
body_enter:
        enter   [r3,r7], 16
        movd    r3, -8(fp)
        movqd   0, r7
        exit    [r3,r7]
        svc
body_enter_end:
body_bsr:
        bsr     body_bsr_1f
        movqd   0, -4(sp)
        svc
body_bsr_1f:
        movd    r3, 2(r6)
        ret     0
body_bsr_end:
body_push:
        movd    2(r5), tos
        movd    2(r5), tos
        movd    2(r5), tos
        movd    r3, tos
        svc
body_push_end:
body_pop:
        movd    tos, 2(r6)
        movd    tos, r7
        svc
body_pop_end:
body_tos_rmw:
        movd    r3, tos
        movd    r3, tos
        movd    r3, tos
        addd    2(r5), 0(sp)
        addd    tos, 2(r6)
        negd    tos, tos
        svc
body_tos_rmw_end:
body_mem_rel:
        movd    0(48(fp)), r3
        addd    r3, -2(48(fp))
        svc
body_mem_rel_end:
body_sb_rel:
        movd    30(sb), r3
        addqd   1, 30(sb)
        svc
body_sb_rel_end:
body_index:
        movd    -10(r5)[r4:d], r3
        addd    r3, -10(r6)[r4:d]
        svc
body_index_end:
body_sbit:
        sbitd   r4, 3(r6)
        ibitb   r4, 4(r6)
        cbitw   r4, 3(r6)
        svc
body_sbit_end:
body_ext:
        extd    r4, 3(r5), r3, 23
        svc
body_ext_end:
body_ins:
        insd    r4, r3, 2(r6), 23
        svc
body_ins_end:
body_exts:
        extsd   3(r5), r3, 5, 20
        inssd   r3, 3(r6), 5, 20
        svc
body_exts_end:
body_extend:
        movzwd  3(r5), r3
        movxwd  3(r5), 2(r6)
        svc
body_extend_end:
body_shift:
        ashd    3, 2(r6)
        lshd    -5, 2(r6)
        rotd    7, 2(r6)
        svc
body_shift_end:
body_unary:
        negd    2(r5), 2(r6)
        comd    2(r6), 2(r6)
        absd    2(r6), 2(r6)
        svc
body_unary_end:
body_scond:
        cmpd    2(r5), 2(r6)
        sgtd    2(r6)
        svc
body_scond_end:
body_acb:
        acbd    -1, 2(r6), body_acb_2f
body_acb_2f:
        svc
body_acb_end:
body_check:
        checkd  r0, 0(r5), 2(r6)
        svc
body_check_end:
body_lpr:
        sprd    fp, 2(r6)
        lprd    fp, 2(r5)
        svc
body_lpr_end:
body_byte_swap:
        movd    2(r6), r7
        movd    2(r5), 2(r6)
        movd    r7, 2(r5)
        svc
body_byte_swap_end:
body_overlap:
        movd    2(r5), 0(r5)
        addd    0(r5), 2(r5)
        svc
body_overlap_end:

        .align  4
tests:
        .double body_read, body_read_end, 0, name_body_read
        .double body_write, body_write_end, 0, name_body_write
        .double body_copy, body_copy_end, 0, name_body_copy
        .double body_add, body_add_end, 0, name_body_add
        .double body_subc, body_subc_end, 0, name_body_subc
        .double body_mul, body_mul_end, 0, name_body_mul
        .double body_quo, body_quo_end, 0, name_body_quo
        .double body_rem, body_rem_end, 0, name_body_rem
        .double body_mod, body_mod_end, 0, name_body_mod
        .double body_mei, body_mei_end, 0, name_body_mei
        .double body_dei, body_dei_end, 0, name_body_dei
        .double body_movm, body_movm_end, 0, name_body_movm
        .double body_cmpm, body_cmpm_end, 0, name_body_cmpm
        .double body_movs, body_movs_end, 0, name_body_movs
        .double body_movsb, body_movsb_end, 0, name_body_movsb
        .double body_movs_back, body_movs_back_end, 0, name_body_movs_back
        .double body_cmps, body_cmps_end, 0, name_body_cmps
        .double body_skps, body_skps_end, 0, name_body_skps
        .double body_save, body_save_end, 0, name_body_save
        .double body_enter, body_enter_end, 0, name_body_enter
        .double body_bsr, body_bsr_end, 0, name_body_bsr
        .double body_push, body_push_end, 0, name_body_push
        .double body_pop, body_pop_end, 0, name_body_pop
        .double body_tos_rmw, body_tos_rmw_end, 0, name_body_tos_rmw
        .double body_mem_rel, body_mem_rel_end, 0, name_body_mem_rel
        .double body_sb_rel, body_sb_rel_end, 0, name_body_sb_rel
        .double body_index, body_index_end, 0, name_body_index
        .double body_sbit, body_sbit_end, 0, name_body_sbit
        .double body_ext, body_ext_end, 0, name_body_ext
        .double body_ins, body_ins_end, 0, name_body_ins
        .double body_exts, body_exts_end, 0, name_body_exts
        .double body_extend, body_extend_end, 0, name_body_extend
        .double body_shift, body_shift_end, 0, name_body_shift
        .double body_unary, body_unary_end, 0, name_body_unary
        .double body_scond, body_scond_end, 0, name_body_scond
        .double body_acb, body_acb_end, 0, name_body_acb
        .double body_check, body_check_end, 0, name_body_check
        .double body_lpr, body_lpr_end, 0, name_body_lpr
        .double body_byte_swap, body_byte_swap_end, 0, name_body_byte_swap
        .double body_overlap, body_overlap_end, 0, name_body_overlap
        .double 0

;;; The pages: number, entry and frame
pages:
        .double SRC/0x1000-1, pt1+0x1A3*4, SRC0F
        .double SRC/0x1000, pt1+0x1A4*4, SRC1F
        .double DST/0x1000-1, pt2+0x25C*4, DST0F
        .double DST/0x1000, pt2+0x25D*4, DST1F
        .double STK/0x1000-1, pt1+0x2F7*4, STK0F
        .double STK/0x1000, pt1+0x2F8*4, STK1F
        .double COD/0x1000-1, pt2+0x135*4, COD0F
        .double COD/0x1000, pt2+0x136*4, COD1F
        .double 0

;;; The memory to compare, where the supervisor sees it
regions:
        .double SRC0F+0x1000-reach, SRC1F, DST0F+0x1000-reach, DST1F
        .double STK0F+0x1000-reach, STK1F, 0

name_body_read:
        .byte   "read", 0
name_body_write:
        .byte   "write", 0
name_body_copy:
        .byte   "copy", 0
name_body_add:
        .byte   "add", 0
name_body_subc:
        .byte   "subc", 0
name_body_mul:
        .byte   "mul", 0
name_body_quo:
        .byte   "quo", 0
name_body_rem:
        .byte   "rem", 0
name_body_mod:
        .byte   "mod", 0
name_body_mei:
        .byte   "mei", 0
name_body_dei:
        .byte   "dei", 0
name_body_movm:
        .byte   "movm", 0
name_body_cmpm:
        .byte   "cmpm", 0
name_body_movs:
        .byte   "movs", 0
name_body_movsb:
        .byte   "movsb", 0
name_body_movs_back:
        .byte   "movs back", 0
name_body_cmps:
        .byte   "cmps", 0
name_body_skps:
        .byte   "skps", 0
name_body_save:
        .byte   "save", 0
name_body_enter:
        .byte   "enter", 0
name_body_bsr:
        .byte   "bsr", 0
name_body_push:
        .byte   "push", 0
name_body_pop:
        .byte   "pop", 0
name_body_tos_rmw:
        .byte   "tos rmw", 0
name_body_mem_rel:
        .byte   "mem rel", 0
name_body_sb_rel:
        .byte   "sb rel", 0
name_body_index:
        .byte   "index", 0
name_body_sbit:
        .byte   "sbit", 0
name_body_ext:
        .byte   "ext", 0
name_body_ins:
        .byte   "ins", 0
name_body_exts:
        .byte   "exts", 0
name_body_extend:
        .byte   "extend", 0
name_body_shift:
        .byte   "shift", 0
name_body_unary:
        .byte   "unary", 0
name_body_scond:
        .byte   "scond", 0
name_body_acb:
        .byte   "acb", 0
name_body_check:
        .byte   "check", 0
name_body_lpr:
        .byte   "lpr", 0
name_body_byte_swap:
        .byte   "byte swap", 0
name_body_overlap:
        .byte   "overlap", 0
text_start:     .byte   "page faults under each instruction", 0x0D, 0x0A, 0
text_user:      .byte   "user mode", 0x0D, 0x0A, 0
text_super:     .byte   "supervisor mode", 0x0D, 0x0A, 0
text_space:     .byte   " ", 0
text_wrong:     .byte   " WRONG ", 0
text_at:        .byte   " split ", 0
text_what:      .byte   " what ", 0
text_faults:    .byte   "faults ", 0
text_sb:        .byte   " sb as user ", 0
text_bad:       .byte   " bad tests ", 0
text_abt:       .byte   "?abort at ", 0
text_trap:      .byte   "?trap at ", 0
text_start_at:  .byte   " body at ", 0
text_tear:      .byte   " tear ", 0
text_msr:       .byte   " msr ", 0

vars:   equ     0x5000
test:           equ     vars+0
body:           equ     vars+4
body_end:       equ     vars+8
faults:         equ     vars+12
wrong:          equ     vars+16
wrong_split:    equ     vars+20
wrong_what:     equ     vars+24
present:        equ     vars+28
split:          equ     vars+32
start:          equ     vars+36
count:          equ     vars+40
mode:           equ     vars+44
bad:            equ     vars+48
all_faults:     equ     vars+52
sb_user:        equ     vars+56
map_at:         equ     vars+60
result:         equ     vars+64
expect:         equ     vars+128
expect_memory:  equ     vars+256
