********************************************************************
* KrnP4 - Level 2's F$Debug for the Bionic MC6809 boards
*
* KrnP3 links KrnP4 and runs it as the kernel starts: it installs
* fdebug_bionic.asm's F$Debug over the kernel's.
*
* This file is part of NitrOS-9's Bionic port and is distributed under
* the GNU General Public License version 2, like NitrOS-9 itself.

                    nam       KrnP4
                    ttl       F$Debug for the Bionic MC6809 boards

                    ifp1
                    use       defsfile
                    endc

tylg                set       Systm+Objct
atrv                set       ReEnt+rev
rev                 set       0
edition             set       1

                    mod       eom,name,tylg,atrv,start,0

name                fcs       /KrnP4/
                    fcb       edition

SvcTbl              fcb       F$Debug
                    fdb       FDebug-*-2
                    fcb       $80

start               leay      <SvcTbl,pcr
                    os9       F$SSvc
                    rts

                    use       fdebug_bionic.asm

                    emod
eom                 equ       *
                    end
