********************************************************************
* halt - stop the CPU at the debugger's prompt
*
* halt
*
* Calls F$Debug, which stops the CPU at the Bionic debugger's prompt
* once the disks' dirty blocks are on the card; for the super user only.
*
* This file is part of NitrOS-9's Bionic port and is distributed under
* the GNU General Public License version 2, like NitrOS-9 itself.

                    nam       halt
                    ttl       program module

                    section   __os9
type                equ       Prgrm
lang                equ       Objct
attr                equ       ReEnt
rev                 equ       $00
edition             equ       1
stack               equ       200
                    endsect

                    section   code

__start             clra                          not 255, the reset
                    os9       F$Debug
                    os9       F$Exit              B: the error

                    endsect
