# Z80 samples

For the Z80, NSC800 and KL5C8400 (KC80); the Z80 family's other chips run most of them. The
console is the i8251 at 40H.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `mandelbrot_mode1` | `mandelbrot` with mode 1 interrupts, the only ones the KL5C8400 takes |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `cpm80` | CP/M 2.2's cold boot, the 8080's |

## Devices

| Device | Address | What it is |
|---|---|---|
| `USART` | 40H | i8251, the console |
| `DISK` | 50H | Drives A to D. An image is an 8" floppy of 256256 bytes or a hard disk of 8 MB |

`I` lists them on the board; see [Devices](../../docs/debugger.md#devices).

## Running

Type `L z80/mandelbrot.hex` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See [Running
one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.inc`](ffp.inc), at 4000H. After the program, load `z80/ffp.hex`.

## Operating systems

### CP/M 2.2

The [8080's CP/M](../i8080/README.md#cpm-22) on the Z80, NSC800 and KL5C80A12.

```sh
make cpm80-dsk
make -C .. sync-sd CARD=/run/media/$USER/<label> DISKS=1
```

The first command downloads the system and makes the disks, and the second copies them to
the [SD card](../../docs/samples.md#putting-them-on-an-sd-card). Then, on the board:

```
L z80/cpm80.hex
R
G
```

Besides what the 8080's disks have, user 2 of A: has [HI-TECH
C](https://github.com/agn453/HI-TECH-Z80-C) and its Z80 assembler:

| With | Type |
|---|---|
| HI-TECH C | `A>USER 2`, `A>C309-21 -LF -EB:FMANDEL.COM B:FMANDEL.C`, then `A>B:FMANDEL` |
| Its assembler | `A>ZAS -OB:MANDEL.OBJ B:MANDEL.ASM`, `A>LINQ -C100H -OB:MANDEL.COM B:MANDEL.OBJ`, then `A>B:MANDEL` |

Watch it:
[Z80](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z80/cpm80.cast),
[KL5C80A12](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z80/cpm80_kl5c80.cast).

`cpm80/` holds the Z80 files that go on the disks.
