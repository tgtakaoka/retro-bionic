*** -*- mode: asm; mode: flyspell-prog; -*-
        include "tms9995.inc"
        include "ffp_entry.inc"

*** ../tms9900/ffp.inc and ffp_misc.inc, our own fast floating point,
*** with ffp_fmul.inc, an FMUL for the TMS9995, as firmware entered
*** through a jump table at FFP in ffp_entry.inc's order. fmandel_ffp
*** loads it off the SD card as tms9995/ffp.hex.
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

        include "../tms9900/ffp.inc"
        include "ffp_fmul.inc"
        include "../tms9900/ffp_misc.inc"
