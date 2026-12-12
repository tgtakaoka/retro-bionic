*** -*- mode: asm; mode: flyspell-prog; -*-
        include "tms99105.inc"
        include "../tms9900/ffp_entry.inc"

*** ffp.inc and ffp_fmul.inc, our own fast floating point with the
*** TMS99105's double-word instructions, and ../tms9900/ffp_misc.inc,
*** as firmware entered through a jump table at FFP in ffp_entry.inc's
*** order. fmandel_ffp loads it off the SD card as tms99105/ffp.hex.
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
        include "../tms9900/ffp_misc.inc"
