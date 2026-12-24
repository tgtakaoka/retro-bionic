# Debugger

The debugger runs on the Teensy, and you talk to it over USB with any terminal program; see
[Serial ports](build.md#serial-ports). The CPU itself is real, and the memory and devices
around it are emulated, so the debugger can stop it at any time and look at everything.

A command is one letter, with arguments for some; `[ ]` marks those you may leave out.
Numbers are in hexadecimal, or in octal for the PDP-8 and PDP-11. `?` prints the whole list
on the board.

- [CPU](#cpu)
- [Execution](#execution)
- [Memory](#memory)
- [Loading binaries](#loading-binaries)
- [Devices](#devices)
- [Disks](#disks)
- [Board](#board)

## CPU

| Command | What it does |
|---|---|
| `R` | Resets the CPU |
| `r` | Prints the registers, and the next instruction |
| `= reg value` | Sets a register |
| `K [kHz]` | Shows or sets the CPU's clock, on the boards that allow it |

A vintage CPU has no way to show its registers. The debugger feeds it a few instructions that
store them, and reads the values off the bus.

## Execution

| Command | What it does |
|---|---|
| `S` | Runs one instruction |
| `G [n]` | Runs until something stops it, then prints the last *n* lines |
| `g addr [n]` | Runs until the CPU reaches an address |
| `B addr` | Sets a breakpoint, up to four |
| `b [index]` | Lists the breakpoints, and clears one |
| `V` | Turns verbose mode on or off, which also shows the debugger's own bus cycles |

To stop a running program, flip the base board's HALT/RUN switch, or send any character to
the [second USB serial port](build.md#serial-ports). The debugger then prints a backtrace:
the instructions that led there, taken from the last bus cycles.

Each step shows what the CPU did on its bus, then the registers and the next instruction. `R`
is a read by the CPU and `W` a write, with the address and the data.

With `V` on, a step also shows how the debugger loads the CPU's registers before it, and
saves them after it. Here is the same step of an MC6809 both ways:

```
Normal                         Verbose
> Step                         > Step
                                R A=0391 D=10   c=3 m=0       the debugger loads the registers
                                R A=0392 D=CE   c=3 m=0
                                ... 15 more
                                R A=0FFC D=15   c=3 m=0
                                R A=0FFD D=12   c=3 m=0
 R A=0315 D=34                  R A=0315 D=34   c=3 m=0       the CPU reads PSHS X,B
 R A=0316 D=14                  R A=0316 D=14   c=3 m=0
 R A=FFFF D=00                  R A=FFFF D=00   c=3 m=0
 R A=FFFF D=00                  R A=FFFF D=00   c=3 m=0
 R A=0FFD D=01                  R A=0FFD D=01   c=3 m=0
 W A=0FFC D=00                  W A=0FFC D=00   c=1 m=0       and pushes X and B
 W A=0FFB D=20                  W A=0FFB D=20   c=1 m=0
 W A=0FFA D=80                  W A=0FFA D=80   c=1 m=0
                                R A=0317 D=6F   c=3 m=0       the debugger saves the registers
                                R A=0317 D=6F   c=3 m=0
                                ... 15 more
                               VR A=FFFD D=91   c=7 m=0
                                R A=FFFF D=00   c=3 m=0
PC=0317 S=0FFA X=2000 ...      PC=0317 S=0FFA X=2000 ...      the registers
0317: 6F 80        CLR   ,X+   0317: 6F 80        CLR   ,X+   the next instruction
```

`VR` is the read of an interrupt vector. `c` and `m` are details for working on the debugger
itself.

## Memory

| Command | What it does |
|---|---|
| `d addr [length]` | Shows data memory |
| `p addr [length]` | Shows program memory |
| `m addr byte...` | Writes data memory |
| `M addr byte...` | Writes program memory |
| `c addr n byte...` | Fills data memory with *n* copies |
| `C addr n byte...` | Fills program memory with *n* copies |
| `D addr [n]` | Disassembles *n* instructions |
| `A addr` | Assembles what you type into memory, a line at a time |
| `P [from to]` | Shows or sets a special area: ROM on the Z86, 8080 code on the V20 and V30 |

Data and program memory are the same on most CPUs. They differ on those that keep the two
apart, such as the 8051. `D` and `A` work on program memory, and `A` is a
[build option](#build-options).

## Loading binaries

| Command | What it does |
|---|---|
| `U` | Loads a file that you paste or send from your PC into memory |
| `L file` | Loads a file from the SD card into memory |
| `F [path]` | Lists the files on the SD card |
| `Y put [path]` | Receives a file from your PC onto the SD card |
| `Y get path` | Sends a file from the SD card to your PC |
| `Y crc path` | Prints the size and checksums of a file on the SD card |
| `Y rm path` | Deletes a file from the SD card |

`U` and `L` take Intel HEX and Motorola S-record files. These can hold anything that goes
into memory: a program, a library, a ROM image or data. After loading a program, type `R`, so
that the CPU starts at it.

`Y` moves files of any kind, such as disk images, by the
[YMODEM](https://en.wikipedia.org/wiki/YMODEM) protocol. After the command, start the transfer
in your terminal; in `minicom` that is `Ctrl-A S` or `Ctrl-A R`.
[`scripts/bionic-control.py`](../scripts/README.md) does both sides from your PC's command
line.

## Devices

| Command | What it does |
|---|---|
| `I` | Lists the board's devices |
| `I dev` | Turns a device on |
| `I -dev` | Turns a device off |
| `I dev addr` | Moves a device to another address |
| `I dev addr rx [tx]` | Also sets its interrupt vectors |

The Teensy plays the devices a program needs:

- a **serial port**, whose other end is your terminal
- **disks**, whose contents are files on the SD card
- a **timer**, for an operating system's clock
- a **second serial port**, for the [network](networking.md)
- a **memory management unit**, on the 6809 and NS32016

Each CPU gets a serial chip of its time, such as the MC6850, the i8251 or DEC's DL11. The
[README of each samples directory](samples.md) tells what its CPU's board has.

### On-chip serial ports

Many microcontrollers have a serial port of their own, and some CPUs have a pin or two that
serve as one. The debugger can connect that port to your terminal instead of the emulated
one. This is a [build option](#build-options).

## Disks

| Command | What it does |
|---|---|
| `O` | Lists the drives, and the cache |
| `O drive file` | Puts a disk image in a drive |
| `O drive` | Takes it out |
| `O sync` | Writes what is still in the cache to the card |
| `O cache through` | Writes to the card at once; the default |
| `O cache back` | Writes to the card later; faster, but a power loss loses data |
| `O cache on`, `O cache off` | Turns the cache on or off |

A disk is an image file on the SD card. `L` also mounts the images beside a boot program:
`L i8080/cpm80.hex` mounts `cpm80a.dsk` as drive A, `cpm80b.dsk` as B, and so on.

### Disk cache

Disks are read and written through a cache in the part of the Teensy's memory that the CPU
doesn't use. With `O cache back`, data reaches the card when the CPU stops, when the drive is
unmounted, or on `O sync`.

## Board

| Command | What it does |
|---|---|
| `?` | Prints the board's name, the registers and the list of commands |
| `W +name` | Writes the board's name to its [identity EEPROM](hardware.md#identity-eeprom) |

## Build options

[`debugger/config_debugger.h`](../debugger/config_debugger.h) chooses what the firmware
includes. The assembler (`WITH_ASSEMBLER`) and the on-chip serial ports
(`ENABLE_SERIAL_HANDLER`) are left out. To have them, uncomment the line and
[build](build.md#build-and-flash).

## See it work

<div align="center">
<img src="images/bionic-tms32010-demo.gif" alt="Debugging a TMS320C15" width="665">
<br><em>A TMS320C15 drawing a Mandelbrot set.</em>
</div>
