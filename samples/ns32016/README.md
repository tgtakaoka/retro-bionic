# NS32016 samples

For the NS32016, alone or with an NS32081. The console is the MC6850 at 0xFFFC00.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |
| `chase` | Checks that the debugger doesn't take a data access for a trap |
| `svcint` | System calls while a fast tick interrupts |
| `restart` | Page faults under every kind of instruction; needs `I MMU`, then `R` |
| `blkdisk` | The block disk and tick timer; needs images on bd0 and bd1 with blocks to spare |
| `netbsd20` | NetBSD's boot loader |

## Devices

| Device | Address | What it is |
|---|---|---|
| `ACIA` | 0xFFFC00 | MC6850, the console |
| `ACIA2` | 0xFFFC04 | MC6850, the network line |
| `TICK` | 0xFFFC10 | A clock interrupt, 60 times a second, or as the program sets it |
| `DISK` | 0xFFFC20 | Drives bd0 to bd3, of 16, 32, 64 or 128 MB |
| `MMU` |  | Memory management as in the later NS32532; `I MMU` and `R` turn it on. It needs a board of revision 3 or later |

`I` lists them on the board; see [Devices](../../docs/debugger.md#devices).

## Running

Type `L ns32016/mandelbrot.hex` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See [Running
one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.inc`](ffp.inc), at 0x1000. After the program, load `ns32016/ffp.hex`.

## Operating systems

### NetBSD 2.0

[NetBSD](https://www.netbsd.org/) is a modern Unix; this is its [release of
2004](https://www.netbsd.org/releases/formal-2.0/). The [port](netbsd20) starts from the one
for the [pc532](https://en.wikipedia.org/wiki/PC532), a computer with the later NS32532. The
board has no memory management unit, so the debugger emulates one.

The build downloads 150 MB of sources and compiles it all in about five minutes. It needs a
C compiler, `patch`, `bash`, Python and 2 GB of disk.

```sh
make netbsd20-dsk
make -C .. sync-sd CARD=/run/media/$USER/<label> DISKS=1
```

The first command downloads the sources and makes the disks, and the second copies them to
the [SD card](../../docs/samples.md#putting-them-on-an-sd-card). Then, on the board:

```
I MMU
L ns32016/netbsd20.hex
R
G
```

Log in as `root`, without a password. In the home directory of `guest`, `cc -o imandel
imandel.c` and `./imandel` draw the Mandelbrot set. Type `halt` before you stop the board.
It can use the [network](../../docs/networking.md).

The same disks run with and without an NS32081. `make netbsd20-dsk FPU=1` builds programs
that use one.

Watch it:
[NS32016](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/ns32016/netbsd20_ns32016.cast),
[with an
NS32081](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/ns32016/netbsd20_ns32081.cast).
