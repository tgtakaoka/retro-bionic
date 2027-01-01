# 8086 samples

For the 80C86, 80C88, V20 and V30. The console is the i8251 at 40H. The programs are `.inc`
files that the `samples/i8087` and `samples/i80186` harnesses include too, so they stay in
the 8086 instruction set.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `mandelbrot_i80186` | `mandelbrot` with 80186 instructions, for the V20 and V30 |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |
| `fmandel_e8087` | The 8087's `fmandel` on Intel's emulator; not in the repository |
| `cpm86`, `cpm86bios` | CP/M-86's cold boot and BIOS |
| `rombios`, `mbr`, `msdosboot`, `msdosbio` | The PC BIOS, and MS-DOS's boot code and IO.SYS half |

## Devices

| Device | Address | What it is |
|---|---|---|
| `USART` | 40H | i8251, the console |
| `USART2` | 48H | i8251, the network line |
| `TIMER` | 58H | A clock interrupt, 18.2 times a second as on a PC, or as the program sets it |
| `DISK` | 50H | Drives A to D: 8" floppies, DOS floppies from 360 KB to 1.44 MB, and hard disks of 8 or 32 MB |

`I` lists them on the board; see [Devices](../../docs/debugger.md#devices).

## Running

Type `L i8086/mandelbrot.hex` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See [Running
one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.asm`](ffp.asm), at 3000H. After the program, load `i8086/ffp.hex`.

`fmandel_e8087` runs the 8087's `fmandel` without an 8087, on Intel's
[E8087](https://mark-ogden.uk/files/intel/Intel86/libraries.86/), at 4000H. `make e8087`
downloads it and turns each FWAIT and escape of the program into an INT to it; then load
`i8086/e8087.hex` after the program.

## Operating systems

Each system here is made and started the same way:

```sh
make cpm86-dsk
make -C .. sync-sd CARD=/run/media/$USER/<label> DISKS=1
```

The first command downloads the system and makes its disks, and the second copies them to
the [SD card](../../docs/samples.md#putting-them-on-an-sd-card). Then, on the board:

```
L i8086/cpm86.hex
R
G
```

| System | Make | Load |
|---|---|---|
| [CP/M-86 1.1](#cpm-86-11) | `cpm86-dsk` | `i8086/cpm86.hex` |
| [MS-DOS 2.0](#ms-dos-20) | `msdos200-dsk` | `i8086/msdos200.hex` |
| [MS-DOS 2.11](#ms-dos-211) | `msdos211-dsk` | `i8086/msdos211.hex` |
| [Minix 2.0.4](#minix-204) | `minix2-dsk` | `i8086/minix2.hex` |

### CP/M-86 1.1

[CP/M-86](https://en.wikipedia.org/wiki/CP/M-86) is Digital Research's CP/M for the 8086,
from [The Unofficial CP/M Web Site](http://www.cpm.z80.de/), on [a BIOS](cpm86bios.asm)
written for the board. A: has the system, CBASIC and Personal BASIC in user 0, Digital
Research's C in user 1, and Aztec C in user 2. B: is yours, with programs that draw the
Mandelbrot set:

| With | Type |
|---|---|
| Personal BASIC | On B:, `A:BASIC`, `OLD FMANDEL.PB`, `RUN` |
| CBASIC | `A>CB86 B:FMANDEL`, `A>LINK86 B:FMANDEL=B:FMANDEL,CB86.L86[S]`, then `A>B:FMANDEL` |
| Digital Research C | `A>USER 1`, `A>DRC B:IMANDEL`, `A>LINK86 B:IMANDEL=IMANDEL`, then `A>B:IMANDEL` |
| Aztec C, with an 8087 | `A>USER 2`, `A>CC -I2/A: B:FMANDEL.C`, `A>LN -O B:FMANDEL.CMD B:FMANDEL.O M87.LIB C.LIB`, then `A>B:FMANDEL` |
| The assembler | `A>ASM86 B:FMANDEL`, `A>GENCMD B:FMANDEL`, then `A>B:FMANDEL` |

Watch it: [80C86 and
8087](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/cpm86_80c86_8087.cast),
[80C88](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/cpm86_80c88.cast).

### MS-DOS 2.0

[MS-DOS](https://en.wikipedia.org/wiki/MS-DOS) as Microsoft [published
it](https://github.com/microsoft/MS-DOS), on a small [PC BIOS](rombios.asm) written for the
board, with your terminal as the screen and keyboard. It asks the date and time and prompts
`A>`. A: is the boot floppy, B: a blank one, and C: a 32 MB hard disk with every utility.

Watch it:
[80C86](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/msdos200_80c86.cast),
[80C88](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/msdos200_80c88.cast).

### MS-DOS 2.11

Microsoft published this version as source only, so the board assembles it, under MS-DOS 2.0
and with Microsoft's assembler. The sources are [John Elliott's completed
ones](https://www.seasip.info/DOS/). Put 2.0's disks on the card first, and keep the board
connected while `make` runs.

C: also has the assembler, the linker and Microsoft C 5.10. On B:, `MSC` and then `CL
FMANDEL.C` build a program that draws the Mandelbrot set.

Watch it: [80C86 and
8087](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/msdos211_80c86_8087.cast),
[80C88](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/msdos211_80c88.cast).

### Minix 2.0.4

[Minix](https://en.wikipedia.org/wiki/Minix) is Andrew Tanenbaum's small Unix, written to
teach operating systems. It runs on the same PC BIOS, with [a console driver and a
clock](minix2) of our own, and is compiled from its [sources](http://www.minix3.org/) on
your PC.

It asks the date as MMDDYYhhmmss. Log in as `root`, without a password. `mount /dev/c0d1p0
/mnt` mounts your disk, where `cc -o imandel imandel.c` and `./imandel` draw the Mandelbrot
set. `shutdown -h now` halts it. For the [network](../../docs/networking.md), choose `n` in
the boot monitor.

Watch it:
[80C86](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/minix2_80c86.cast),
[on the
network](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/minix2_net_80c86.cast).
