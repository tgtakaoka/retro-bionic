                    ifne      BIONICL2.D-1
BIONICL2.D          set       1

********************************************************************
* bionicl2.d - NitrOS-9 Level 2 Definitions for the Bionic MC6809
* boards with eight MC6829 MMUs (debugger/mc6809/mmu_mc6829.h)
*
* 2 MB of RAM in 1024 pages of 2 KB, which the kernel handles as 256
* blocks of 8 KB, four pages each, in the Pico-Thing port's memory
* model: 32 tasks of 8 slots, slot 7 ($E000-$FFFF) the kernel block in
* every task. The MC6829 itself switches to task 0 at every vector
* fetch; the kernel enters a task by its operate key and fuse.
*
*     $0000----> ==================================
*               |  System globals, stack, modules  |
*     $E000---->|==================================|
*               |  window page for the SWI entry   |
*     $E800---->|==================================|
*               |  Krn                             |
*     $FC00---->|==================================|
*               |  the bootstrap (reset page)      |
*     $FE00---->|==================================|
*               |  MC6829 registers (task 0 only)  |
*     $FF00---->|==================================|
*               |  I/O page                        |
*     $FFF0---->|==================================|
*               |  vectors                         |
*                ==================================
*
* The MC6829 comes out of reset mapping every address to page $3FF,
* $1FF800-$1FFFFF, the top 2 KB of the kernel block, where the
* bootstrap waits; the I/O page is physical $1FFF00.
*
* This file is part of NitrOS-9's Bionic port and is distributed under
* the GNU General Public License version 2, like NitrOS-9 itself.
*
* Edt/Rev  YYYY/MM/DD  Modified by
* Comment
* ------------------------------------------------------------------
*          2026/12/08  Tadashi G. Takaoka
* Created for the Bionic MC6809 boards' MC6829 MMUs

                    nam       bionicl2.d
                    ttl       NitrOS-9 Level 2 Definitions for the Bionic MC6809

* The kernel takes the Pico-Thing's paths, with the MC6829's own code
* where they touch the hardware.
TkPerSec            SET       60

HW.Page             EQU       $FF       the I/O page
IO.Base             EQU       HW.Page*256

********************************************************************
* MC6829 MMUs: task 0's registers at $FE00 (RA from A7-A10), each
* chip's key value at MMU.KV+n (KVA from A0-A2)
*
MMU                 EQU       $FE00     the access key's task's 32 pages
MMU.KV              EQU       MMU+$40   key values of MMU0-MMU7
MMU.SB              EQU       MMU+$48   S-bit (read only)
MMU.FU              EQU       MMU+$49   fuse
MMU.AK              EQU       MMU+$4A   access key
MMU.OK              EQU       MMU+$4B   operate key
* The window page the SWI entry borrows in task 0: $E000-$E7FF, unused
* below Krn in the kernel block.
MMU.WinPg           EQU       $E000/2048
MMU.WinPA           EQU       $3FC      its own page, the kernel block's first

* Maps block B into slot \1 of the access key's task: its four pages.
* No stack, so a slot that holds the stack can change; clobbers D.
MMUSLOT             macro
                    clra
                    lslb
                    rola
                    lslb
                    rola
                    std       >MMU+\1*8
                    incb
                    std       >MMU+\1*8+2
                    incb
                    std       >MMU+\1*8+4
                    incb
                    std       >MMU+\1*8+6
                    endm

* Slot 0 back to block 0, the system block, with register \1 (a or b).
MMUBLK0             macro
                    clr\1
                    st\1      >MMU
                    st\1      >MMU+1
                    st\1      >MMU+2
                    st\1      >MMU+4
                    st\1      >MMU+6
                    inc\1
                    st\1      >MMU+3
                    inc\1
                    st\1      >MMU+5
                    inc\1
                    st\1      >MMU+7
                    endm

* B = the block in slot \1 of the access key's task, A = 0.
MMUGETB             macro
                    ldd       >MMU+\1*8
                    lsra
                    rorb
                    lsra
                    rorb
                    endm

********************************************************************
* DAT, in the kernel's terms
*
DAT.BlCt            EQU       8         blocks per address space
DAT.BlSz            EQU       (256/DAT.BlCt)*256 block size
DAT.ImSz            EQU       DAT.BlCt*2 16 bytes per DAT image
DAT.Task            EQU       MMU.OK    the task a write enters with the fuse
DAT.TkCt            EQU       32        number of tasks
DAT.BlMx            EQU       $FD       max allocatable block: below the junk block
DAT.Free            EQU       $33FF     free block marker
DAT.Junk            EQU       $FE       what a free slot maps
DAT.BMSz            EQU       $100      block map size
DAT.WrPr            EQU       0         write protect (not used)
DAT.WrEn            EQU       0         write enable (not used)
KrnBlk              SET       $FF       the kernel block
UserMemLimit        equ       $FE00

********************************************************************
* MC6850 ACIA, the console (debugger/mc6850.cpp)
*
ACIABase            EQU       IO.Base+$00
HwBASE              EQU       ACIABase  term_sc6850's port address
ACIA.Ctrl           EQU       ACIABase+0 status (read) / control (write)
ACIA.Data           EQU       ACIABase+1 receive (read) / transmit (write)
ACIA.Intr           EQU       ACIABase+2 the interrupt name a receive raises

********************************************************************
* The second MC6850, ACIA2, DriveWire's line to the host
*
AuxBase             EQU       IO.Base+$04
Aux.Ctrl            EQU       AuxBase+0 status (read) / control (write)
Aux.Data            EQU       AuxBase+1 receive (read) / transmit (write)

********************************************************************
* Tick timer (debugger/tick.cpp): as the Pico-Thing's, reading the
* status acknowledges a tick and bit 0 of the control runs it
*
TICKBase            EQU       IO.Base+$08
TICK.Stat           EQU       TICKBase+0 read: bit 7 tick pending, cleared by the read
TICK.Ctrl           EQU       TICKBase+0 write: bit 0 run, and acknowledge
TICK.Intr           EQU       TICKBase+1 the interrupt name a tick raises
TICK.Rate           EQU       TICKBase+2 ticks per second

********************************************************************
* RAM disk (debugger/ram_disk.cpp), DMA to physical addresses
*
DISKBase            EQU       IO.Base+$10
DISK.Drv            EQU       DISKBase+0 write: drive 0-3; read: mounted drives in bits 4-7
DISK.LSN            EQU       DISKBase+1 24-bit logical sector number, high byte first
DISK.Addr           EQU       DISKBase+4 buffer address bits 15-0, high byte first
DISK.Cmd            EQU       DISKBase+6 write: 1 read, 2 write, 0 acknowledge
DISK.Stat           EQU       DISKBase+6 read: bit 7 DONE, bit 0 BUSY, bits 1-3 error
DISK.Intr           EQU       DISKBase+7 the interrupt name DONE raises
DISK.Count          EQU       DISKBase+8 sectors per command
DISK.AddrX          EQU       DISKBase+9 buffer address bits 23-16
DISK.Read           EQU       1
DISK.Write          EQU       2
DISK.Ack            EQU       0
DISK.Done           EQU       %10000000
DISK.Busy           EQU       %00000001
DISK.ErrMsk         EQU       %00001110

* The interrupt names: the low byte of the vector a line serves.
IRQ.Name            EQU       $F8
FIRQ.Name           EQU       $F6
* What sysgo assembles for a port it does not know.
PIA0Base            EQU       $FF00
SHIFTBIT            EQU       0         no shift key on a serial console

********************************************************************
* Boot: the bootstrap loads OS9Boot, found through LSN0, so that it
* ends at Bt.End, and enters krn with its start in X and size in Y.
*
BtPreld             EQU       1         the bootstrap preloads the bootfile
KrnFixW             EQU       1         slot 7 is always the kernel block
Bt.End              EQU       $FC00     the bootfile ends here
RAMBlks             EQU       $100      fixed RAM: 2 MB in 8 KB blocks
Bt.Start            EQU       $E800     where krn sits

                    endc
