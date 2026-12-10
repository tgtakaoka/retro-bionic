********************************************************************
* FDebug - F$Debug for the Bionic MC6809 boards
*
* The super user's F$Debug: A=255 resets the board, any other code
* stops the CPU at the debugger's prompt, which writes the disks'
* dirty blocks to the card first. The stop is an SWI whose vector is
* FFFA itself, the debugger's halt to system. Anyone else gets
* E$UnkSvc. Level 1's Clock and Level 2's KrnP4 install it.
*
* This file is part of NitrOS-9's Bionic port and is distributed under
* the GNU General Public License version 2, like NitrOS-9 itself.

FDebug              ldx       <D.Proc             the caller's process
                    ldd       P$User,x
                    bne       DbgErr@             not the super user
                    orcc      #IntMasks
                    lda       R$A,u
                    inca                          255?
                    bne       DbgHalt@
                    jmp       [$FFFE]             reset
DbgHalt@            ldd       #$FFFA
                    std       >$FFFA              the SWI vector: itself
                    swi                           stop at the prompt; G stops again
DbgErr@             comb
                    ldb       #E$UnkSvc
                    rts
