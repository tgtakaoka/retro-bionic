*** -*- mode: asm; mode: flyspell-prog; -*-
*** ../tms9900/ffp_entry.inc's entry points, for the TMS9995 library,
*** ffp.asm, whose FMUL reaches the bytes of the caller's registers in
*** its workspace, which must be on chip at FFP_WS.
        include "../tms9900/ffp_entry.inc"
FFP_WS: equ     >F000
