# Debugger

The controller presents a single-letter command REPL over USB serial, built on
[libcli](https://github.com/tgtakaoka/libcli). Connect at **115200 8N1**.

<div align="center">
<img src="images/bionic-tms32010-demo.gif" alt="Debugging a TMS320C15" width="665">
<br><em>A <a href="https://asciinema.org/a/723753">TMS320C15 session</a> running the
same Mandelbrot program as every other target.</em>
</div>

## Commands

From the header of `debugger/debugger.cpp`:

| Key | Action |
|---|---|
| `R` | Reset CPU |
| `r` | Print CPU registers |
| `=` | Set a CPU register |
| `d` | Dump data memory — `addr [length]` |
| `p` | Dump program memory — `addr [length]` |
| `m` | Read/write data memory |
| `M` | Read/write program memory |
| `c` | Fill data memory — `addr n v...` |
| `C` | Fill program memory |
| `P` | Show/set the target's memory area |
| `D` | Disassemble |
| `A` | Assemble |
| `S` | Step one instruction, printing bus cycles |
| `G` | Go — run continuously — `[n]` backtrace lines after stopping (default: all) |
| `g` | Go until address — `addr [n]`, same backtrace |
| `B` | Set breakpoint |
| `b` | Show/clear breakpoints |
| `U` | Upload Intel HEX or Motorola S-record |
| `L` | Load Intel HEX or S-record file from SD card |
| `F` | List files on SD card |
| `O` | Mount a disk image — `drive file` mounts it on that drive, `drive` unmounts, Enter lists; `sync` and `cache [on\|off\|through\|back]` drive the [disk cache](#disk-cache) |
| `Y` | YMODEM a file onto or off the SD card — `put [file [offset [size]]]`, `get file [offset [len]]`; `crc file [chunk]` lists its CRC-32s, `rm file` deletes |
| `I` | Show I/O devices, Enter changing none; `dev` selects or turns one on, `-dev` turns it off, `dev addr rx [tx]` also sets its base and Rx/Tx interrupt vectors |
| `W` | Write identity EEPROM |
| `V` | Toggle verbose mode |
| `?` | Print version and usage |

Separate `d`/`p` and `m`/`M` pairs exist because Harvard-architecture targets have distinct
program and data address spaces. `P` sets an area of the target's memory
space, which the target names and gives its meaning: the Z86's protect
area, write-protected ROM, or the V20/V30's 8080EMU area, which holds 8080
code. It works only on targets whose memory has such an area; elsewhere
it prints `No area`.

On a CPU clocked from a timer (see [hardware.md](hardware.md#clocking-the-cpu)),
`K [kHz]`, which `?` doesn't list, shows the clock rate a run uses or sets it;
a rate the CPU can't take is answered with `?clock: not taken`. On a bus the
debugger clocks edge by edge, such as the MC9S12D's, `K` scales the bus cycle's
delays instead, as if the part ran at that rate: its rated clock leaves them
as built.

### Not in a stock build

`debugger/config_debugger.h` controls what is compiled in. By default:

```c
#define ENABLE_SDCARD
// #define WITH_ASSEMBLER
#define WITH_DISASSEMBLER
// #define ENABLE_SERIAL_HANDLER
```

So the **disassembler is present but the assembler is not**. `U` — upload over the serial
link — and `L`, from the SD card, get code in. Enable the assembler by uncommenting and
rebuilding; the firmware has room to spare.

## Verbose mode

`V` toggles printing of captured bus cycles. With it on, `R` and `S` show every cycle the
CPU performed, which is the whole point of the machine:

```
R A=0100 D=0002
W A=0100 D=0001
0500: 16FD    JNE  >04FC
04FC: DE41    MOVB R1, *R9+
R A=0102 D=0000
```

`R` marks a read the controller answered, `W` a write it captured. The instruction lines
come from the built-in disassembler.

## Registers

There is no debug port on a 1975 processor. Registers are recovered by **injecting
instructions** — the controller feeds the CPU a short sequence and captures what appears on
the bus. The same mechanism, run in reverse, writes them.

The same mechanism drives runtime variant detection — the firmware executes instructions
that behave differently on each die and reads back the result. See
[supported-cpus.md](supported-cpus.md) for which targets report which variants.

After every register dump the next instruction is disassembled automatically.

## Breakpoints

Four user breakpoints plus one temporary, used by `g` (go until address) —
`debugger/break_points.h`. They are implemented by patching a trap instruction into program
memory and restoring the original bytes afterwards; each target picks its own, for example
`RST 38H` on Z80.

## Memory

Emulated memory lives in the Teensy's RAM (`debugger/mems.cpp`):

| Region | Size | Backing |
|---|---|---|
| `DmaMemory` | 128 kB | `DMAMEM` |
| `ExtMemory` | 16 MB | `EXTMEM` — the Teensy 4.1's optional PSRAM |

Byte- and word-addressed CPUs are both supported, in either endianness, and the listing
radix can be octal for the PDP-8 and PDP-11 targets. What a target leaves of `EXTMEM` above its
address space holds the [disk cache](#disk-cache).

## I/O devices

`I` lists the emulated peripherals and selects the console one. `I dev addr` moves a
device in the address map, and `I dev addr rx [tx]` also sets its Rx and Tx interrupt
vectors (Tx defaults to Rx; 0 asserts no interrupt). The base reads back as the listing
prints it, however many digits. A program can set the vectors too, by writing them to
the device's third and fourth registers. These are the board's wiring, so `R` leaves them
alone; a reset clears only the device's own registers and pending interrupts.

- **MC6850 ACIA** — `debugger/mc6850.cpp`
- **i8251 USART** — `debugger/i8251.cpp`
- **ACIA2** (6809 family) — a second MC6850 at DF04 on the Teensy's third USB serial,
  1FFF04 with the MC6829s on: NitrOS-9's DriveWire line. As on the DL11B, a character is
  taken from the USB only once the program has read the last.
- **USART2** (8086 family) — a second i8251 at 48H on the Teensy's third USB serial,
  its Rx and Tx interrupt types at +2 and +3 as the console USART's: Minix's SLIP line.
  As on the DL11B, a character is taken from the USB only once the program has read the
  last.
- **DL11** (DCT11, DCJ11) — `debugger/pdp11/dl11.cpp`: the console at 177560, its
  vectors being the Rx and Tx interrupt names. `I DL11 177` masks each character to 7
  bits, as a console terminal's line was: Unix sends each character with a parity
  bit, which the terminal would have ignored. `I DL11 377` passes all 8 again.
- **DL11B** (DCJ11) — the same DL11 at 176500, vectors 300 and 304, on the Teensy's third
  USB serial: 2.11BSD's SLIP line. A character is taken from the USB only once the
  program has read the last, so the host waits instead of losing any.
- **KW11-L** (DCJ11) — `debugger/pdp11/kw11l.cpp`: `KW11L`, the 60 Hz line clock at
  177546, which `I -KW11L` turns off and `I KW11L` on. Its interrupt is the CPU's #EVENT.
- **RH70** (DCJ11) — `debugger/pdp11/rp.cpp`: `RH70`, a Massbus disk controller at
  176700, vector 254, with two RP06 drives, which `I -RH70` turns off and `I RH70` on;
  `debugger/pdp11/rh70.cpp` is the controller itself, which `test/test_rh70` runs on
  the host. It addresses 22 bits. Its drives, hp0 and hp1, take image files of a whole
  RP06 pack, 174423040 bytes; `O hp0 pack.dsk` mounts one and `O hp0` unmounts it.
  `L x.hex` mounts `x.dsk` as hp0 and `x1.dsk` as hp1 beside it. `samples/dcj11/rh70.asm`
  writes and reads back hp0's last block. [Unix V6](operating-systems.md#unix-v6-on-the-dcj11),
  [Unix V7](operating-systems.md#unix-v7-on-the-dcj11) and [2.11BSD](operating-systems.md#211bsd-on-the-dcj11)
  boot from `L dcj11/unix_v6.hex`, `L dcj11/unix_v7.hex` and `L dcj11/bsd211.hex`.
- **SWR** (DCJ11) — `debugger/pdp11/swr.h`: `SWR`, the console switch register at
  177570. `I SWR 173030` sets what it reads; that value, the default, starts Unix
  single-user.
- **Address mask** (Z380) — `debugger/z380/devs_z380.cpp`: `AMASK`, one port at
  0148H holding the number of address lines memory decodes, 32 after a reset. A 64K
  system writes 16, and an access above FFFFH then lands in its 64K.
- **Sector disk** (8080, 8085, Z80 family, 8086 family, Z8000, 68000 family) —
  `debugger/sector_disk.cpp`: `DISK`, a paravirtual CP/M disk 10H above the USART: port
  50H, or 0150H on the Z180, HD64180S, Z280, Z380 and Z8000; on the 68000 boards, byte registers
  at FFFFE0H. A command moves one sector while the CPU waits; DMAX (+7)
  extends DMA past 64K. Four drives are image files on the SD card, in the target's formats:
  `ibm-3740` (8" floppy, any image up to 256256 bytes) or `hd8` (exactly 8 MB); the
  8086 family adds the DOS floppies `fd360`, `fd720`, `fd1200` and `fd1440` and the
  32 MB hard disk `hd32`, each an image of exactly its size, and the 68000 family `hd32`. Other sizes are refused.
  DRIVE reads back the drive's format in bits 4-7.
  `L i8080/cpm80.hex` mounts `cpm80a.dsk`-`cpm80d.dsk` beside it as
  A-D, those that exist; `O B work.dsk` mounts a single drive and `O B` unmounts it; `I -DISK` turns the
  disk off and `I DISK` on. Each mount prints the drive's line as `O` lists it, such as
  `A    hd8       i8080/cpm80a.dsk`, and each drive dropped prints `B unmounted`.
- **Tick timer** (6809 and 68000 families, NS32016) — `debugger/tick.cpp`: `TICK`, a periodic
  interrupt for an OS's clock, at DF08 on the 6809 boards, FFFFE8 on the 68000 boards and
  FFFC10 on the NS32016 boards:
  STATUS (+0) bit 7 is set while a tick waits and reading it acknowledges the tick, a write
  runs the timer with bit 0 and acknowledges too, INTR (+1) is the interrupt name a tick
  raises, the vector number on the 68000, 0 for none, and RATE (+2) the ticks per second,
  60 after a reset. MISSED (+3) counts the ticks lost since its last read, up to 255: those
  that came while one waited, or while the board was halted. `I -TICK` turns it off and
  `I TICK` on. NitrOS-9's clock runs it.
- **RAM disk** (6809 family) — `debugger/ram_disk.cpp`: `DISK`, a disk for a CPU that
  cannot wait, at DF10 on the 6809 boards. Its four drives, D0-D3, are image files on the
  SD card, each read whole into the disk cache at its mount, or refused; a command then
  copies sectors between the cache and memory by DMA while the CPU runs on, and sets DONE,
  which raises the interrupt named in INTR (+7). The registers are DRIVE (+0, mounted
  drives in bits 4-7 as it reads back), a 24-bit LSN (+1 to +3), the buffer address (+4,
  +5), COMMAND (+6: 1 reads, 2 writes, 0 acknowledges), whose read is STATUS (bit 7 DONE,
  bit 0 BUSY, an error code in bits 1-3), COUNT (+8), the sectors a command moves, and
  ADDRX (+9), the buffer's bits 23-16, a physical address with the MC6829s on. The
  formats are NitrOS-9's RBF disks of 256-byte sectors: `coco35` (a 35-track CoCo `.dsk`, any
  image up to 161280 bytes), `os9-4m` (16384 sectors) and `os9-8m` (32768 sectors), images of
  exactly their size. `L mc6809/nitros9.s19` mounts `nitros9d0.dsk`-`nitros9d3.dsk` beside it
  as D0-D3, those that exist; `O D1 work.dsk` mounts a single drive and `O D1` unmounts it.
  Nothing reaches the card in a run: the first mount sets the cache to write-back, and the
  written blocks go to the card when the CPU stops, on `O sync` or at an unmount.
- **MC6829 MMUs** (6809 family) — `debugger/mc6809/mmu_mc6829.cpp`: `MMU`, eight MC6829s
  in parallel as the data sheet's Figure 6 wires them, 32 tasks over 2 MB of 2 KB pages,
  each chip modeled in `debugger/mc6809/mc6829.cpp`. `I MMU` puts them on the board and
  `I -MMU` takes them off; `R` resets them, mapping every address to the top 2 KB until
  their key values are written. The registers are task 0's FE00-FE7F (RA from A7-A10),
  each chip's key value at FE40-FE47 (KVA from A0-A2). With them on, the ACIA, the tick
  timer and the RAM disk move to physical 1FFF00, FF00 of the top 8 KB, and the I/O
  listing shows the keys and the maps of the task in control and of the access key's.
  Board logic, not the MC6829's, holds IRQ and FIRQ off for the first instruction after
  an SWI2 or SWI3 vector fetch. Memory commands take addresses in the task the CPU halted
  in. `samples/mc6809/mc6829.asm` sets them up as the data sheet's examples do, and
  [NitrOS-9 Level 2](operating-systems.md#nitros-9-level-2-on-the-mc6829) runs on them.
- **Block disk** (NS32016) — `debugger/ns32016/block_disk.cpp`: `DISK`, a paravirtual disk
  of 512-byte blocks at FFFC20. Its drives, bd0-bd3, are images on the SD card of exactly
  16, 32, 64 or 128 MB. A command moves up to 255 blocks while the CPU waits: UNIT (+0),
  COMMAND (+1: 1 reads, 2 writes, and reads back 0 if that worked), COUNT (+2), MOUNTED
  (+3, a bit for each drive), and 32 bits each of BLOCK (+4), DMA (+8, a physical address)
  and SIZE (+C). `L ns32016/netbsd20.hex` mounts `netbsd20d0.dsk`-`netbsd20d3.dsk` beside
  it, those that exist.
- **MMU** (NS32016) — `debugger/ns32016/mmu_ns32016.h`: `MMU`, address translation with the
  NS32532's two-level page tables of 4 KB pages, and aborts the CPU can repeat the
  instruction after. It is off at power-up: `I MMU` or `I -MMU`, then `R`, changes it, as
  the CPU takes the one bus or the other when reset ends. The registers are 32 bits each
  from FFFC40: PTB0, PTB1, IVAR0, IVAR1, TEAR, MCR and MSR as the NS32532's, and an ID that
  reads 532H only with the MMU on. It needs `#AT` on P55, as boards from rev 3 have it.
  [NetBSD](operating-systems.md#netbsd-20-on-the-ns32016) runs on it.
- **Second ACIA** (NS32016) — `ACIA2`, an MC6850 at FFFC04 on the Teensy's third USB
  serial, for an OS's network. It, the ACIA and the tick timer share `#INT`.
- **Timer** (8086 family) — `debugger/i8086/timer.cpp`: `TIMER`, the PC's 18.2 Hz
  tick on four ports from 58H: CTRL (+0) bit 0 starts it, TYPE (+1) is the interrupt
  type it raises INTR with, a write to EOI (+2) acknowledges a tick, and RATE (+3) sets
  the ticks a second, 0 the PC's 18.2 Hz, which reset restores. `I -TIMER` turns it off
  and `I TIMER` on. The PC BIOS (`samples/i8086/rombios.asm`) runs it as INT 8, and
  Minix at 60 Hz.
- **8087 INT** (D8087 board) — `debugger/i8086/devs_d8087.cpp`: `NPX`, disabled at
  power-up, `I NPX` turns it on and `I -NPX` off. While the 8087 holds INT high it requests
  interrupt type 2 by default, which raises NMI and stops the run in the debugger;
  `I NPX 0 type` makes it raise INTR with that type instead.

For microcontroller targets with a serial port on the die, a build with
`ENABLE_SERIAL_HANDLER` bridges that port to your terminal instead of an emulated chip.
Handlers exist for CDP1802, INS8060, INS8070, i8051, i8085 SIO, MC6801, MC68HC11,
MC68HC12, MC68HC05C0, TLCS-90, TMS7002, Z86 and Z88.

## Files on the SD card

`F` lists the card, `L` loads a HEX/S-record file from it and `O` mounts disk
images (see [I/O devices](#io-devices)). `Y` moves whole files between the card
and the host by YMODEM over the same console, while the CPU is halted:

- `Y put` then start a YMODEM upload in the terminal (minicom: `Ctrl-A S`,
  `ymodem`, the file); the card file takes the sender's name, in the card's
  root. `Y put path` names it instead, directories made on the way. The file
  is replaced: it ends where the received data does.
- `Y get path` then start a YMODEM download (`Ctrl-A R`, `ymodem`); the file
  arrives under its own name.
- `Y crc path` prints the file's size and the CRC-32 of each 4 KB chunk
  (zlib's), eight to a line after the offset of the first.
- `Y rm path` deletes a file; one a drive has mounted stays, and so do
  directories.

The board waits a minute for the transfer to start, and `^C` at the prompt
cancels it. A mounted disk image goes through the handle its drive holds, so
`Y put` refreshes an image in place with nothing out of step. The optional
numbers are hexadecimal: `Y put path offset` writes the received data at
`offset` and leaves the rest of the file alone, `offset size` also cuts the
file to `size`, `Y get path offset len` sends that slice, and `crc`'s `chunk`
is the chunk size (at least 200). Those serve `scripts/bionic-control.py`:
`sd put LOCAL REMOTE` and `sd get REMOTE LOCAL` move a file, checked by its
CRCs, `sd rm REMOTE` deletes one, and `sd sync LOCAL REMOTE` sends only the chunks whose CRC differs,
the cheap way to refresh a disk image of several MB with a few blocks
changed. The host side is lrzsz's `sb` and `rb`, which minicom uses too.

## Disk cache

Disk images are read and written through a cache of 512-byte blocks in the part
of `EXTMEM` the target's memory does not use (`debugger/disk_cache.cpp`, behind
`debugger/disk_image.cpp`): 15 MB on a 1 MB target such as the 8086 or Z180,
12 MB on the DCJ11, all 16 MB on the 8080 and 8085, whose memory is elsewhere.
The 68000 boards with 24 address
lines lend 800000-FF7FFF, below their I/O area, which reads 0 and drops writes too, and
a bus cycle there is a bus error, which stops the run with the address; the MC68008
boards lend what lies above their 20 or 22 lines. A target that keeps all 16 MB, such as
the Z280 and Z380, lends nothing and reads and writes the card directly. Drives sharing an
image file share its blocks. A sector read that hits costs no card access; a
miss reads the block in. A mount reads the image into the cache as far as the
free blocks go, about a second for 10 MB: the drive's line then ends in `cached`
when all of it is in, or in the MB that are, such as the first 11.8 MB of a 159 MB
BSD image, the rest filling on demand. `O`
lists the cache after the drives:

```
  cache 11.8 MB write-through: 4096 hits, 120 misses, 0 dirty
```

Writes follow one of two policies, write-through at power-up, except that the 6809
boards' RAM disk sets write-back as it mounts, since its CPU cannot wait for the card:

- `O cache through`: a sector write goes to the card at once, as it would
  without the cache, and only reads are served from memory.
- `O cache back`: a written block stays in memory, dirty, and reaches the card
  when the CPU stops (the halt switch, a breakpoint, `S`), when a full set has
  to evict it, when its drive is unmounted, or on `O sync`. The controller's own
  flush, after each CP/M sector or RH70 command, writes nothing then,
  so an OS `sync` followed by the halt switch still leaves everything on the
  card by the time the prompt returns. Power loss, a watchdog reboot or a reflash
  before the CPU stops loses the dirty blocks: use write-back for a session you
  will stop at the prompt, and expect a stop after much writing to take seconds.
  A block the card refuses stays dirty and is retried by the next sync; the
  prompt says `disk: 3 blocks not written to dcj11/bsd211.dsk`.

`O cache` shows the state, `O cache off` and `O cache on` turn the cache off
(writing dirty blocks first) and on for the session, and `O sync` writes the
dirty blocks and reports. A file's length is kept exact: a block written at the
end of a 256256-byte CP/M image extends the file by the sector, never to a
block boundary. `Y put` writes the card directly and drops the blocks it
overwrites; `Y rm` leaves a mounted image alone.

## Bus-cycle capture

`debugger/cycles.h` keeps a 128-entry ring of captured cycles, each recording the address,
the data, and whether the controller injected or captured it.

## Halting a running program

`G` runs the CPU freely. To get back, press the **HALT/RUN** switch on the base board, or
send any character on the second USB serial port — the software HALT. Both raise
`Pins::isrHaltSwitch()`.

After stopping, `G`/`g` disassemble the run — an optional `n` argument caps that backtrace
to the last `n` lines (`0` prints none of it), which keeps a long run's dump from scrolling
its real output off screen. Leave `n` empty for the long-standing default of printing all of
it.
