*** -*- mode: asm; mode: flyspell-prog; -*-
        include "tms9900.inc"
        include "ffp_entry.inc"

*** ffp.inc as firmware, entered through a jump table at FFP in
*** ffp_entry.inc's order. fmandel_ffp loads it off the SD card as
*** tms9900/ffp.hex; it runs on the TMS9980, TMS9981, TMS9995 and
*** TMS99105 too, below the TMS9980's 16 KB.
        org     FFP
        b       @ffp_fadd
        b       @ffp_fsub
        b       @ffp_fmul
        b       @ffp_fdiv
        b       @ffp_fcmp
        b       @ffp_flti
        b       @ffp_fltl
        b       @ffp_fixi
        b       @ffp_fixl

        include "ffp.inc"
        include "ffp_fmul.inc"
        include "ffp_misc.inc"
