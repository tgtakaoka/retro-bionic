# 8080 samples

For the P8080, and most for the P8085, Z80 family and the V20/V30's 8080 emulation. The
console is the i8251 at 40H.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `mandelbrot_mode1` | `mandelbrot` with interrupts in Z80 mode 1, the only ones the KL5C8400 takes |
| `mandelbrot_mode2` | `mandelbrot` with interrupts in Z80 mode 2, for the KL5C80A12, which has no mode 0 |
| `fmandel_fpal` | `fmandel` on Intel's FPAL; not in the repository |
| `cpm80`, `cpm80bios` | CP/M 2.2's cold boot and BIOS |

## Devices

| Device | Address | What it is |
|---|---|---|
| `USART` | 40H | i8251, the console |
| `DISK` | 50H | Drives A to D. An image is an 8" floppy of 256256 bytes or a hard disk of 8 MB |

`I` lists them on the board; see [Devices](../../docs/debugger.md#devices).

## Running

Type `L i8080/mandelbrot.hex` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See [Running
one](../../docs/samples.md#running-one).

## Floating point

`fmandel_fpal` runs on Intel's [8080/8085 Floating-Point Arithmetic
Library](https://github.com/ogdenpm/intel80tools), at 4000H. `make fmandel_fpal` downloads
and converts it; then load `i8080/fpal.hex` after the program.

## Operating systems

### CP/M 2.2

[CP/M](https://en.wikipedia.org/wiki/CP/M) was the standard system of 8-bit computers around
1980. This one is Digital Research's, from [The Unofficial CP/M Web
Site](http://www.cpm.z80.de/), on [a BIOS](cpm80bios.inc) written for the board. It also
runs on the P8085.

```sh
make cpm80-dsk
make -C .. sync-sd CARD=/run/media/$USER/<label> DISKS=1
```

The first command downloads the system and makes the disks, and the second copies them to
the [SD card](../../docs/samples.md#putting-them-on-an-sd-card). Then, on the board:

```
L i8080/cpm80.hex
R
G
```

A: has the CP/M tools, [BDS C](https://www.bdsoft.com/), MBASIC and, in user 1, [Aztec
C](https://www.aztecmuseum.ca/). B: is yours, with programs that draw the Mandelbrot set:

| With | Type |
|---|---|
| MBASIC | `B>A:MBASIC FMANDEL` |
| BDS C | `A>SUBMIT BDSC IMANDEL`, then `A>B:IMANDEL` |
| The assembler | `A>ASM B:MANDEL`, `A>LOAD B:MANDEL`, then `A>B:MANDEL` |
| Aztec C | `A>USER 1`, `A>CC B:FMANDEL.C`, `A>AS B:FMANDEL.ASM`, `A>LN B:FMANDEL.O M.LIB C.LIB`, then `A>B:FMANDEL` |

Watch it:
[8080](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8080/cpm80.cast),
[8085](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8080/cpm80_p8085.cast).

`cpm80/` holds the files that go on the disks.

## Vintage software

`NascomBasic.HEX` is Microsoft's NASCOM ROM BASIC 4.7 at E000H, and `bios.HEX` (from
[`bios.ASM`](bios.ASM)) its console and reset entry. Load both, and move the console to the
port they use with `I USART 0`. [`mandelbrot.bas`](mandelbrot.bas) is a program for it.
