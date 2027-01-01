# MC6809 samples

For the MC6809 and MC6809E; the HD6309 and HD6309E run them too, and have [their
own](../hd6309). The console is the MC6850 at $DF00.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `mc6x09` | Tells an MC6809 from an HD6309, and halts without printing |
| `mc6829` | Checks the MC6829 MMUs, which `I MMU` turns on, and prints PASS or FAIL |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |
| `fmandel_mc6839` | `fmandel` on the MC6839 ROM |
| `nitros9`, `nitros9l2` | NitrOS-9 bootstraps |

## Devices

| Device | Address | What it is |
|---|---|---|
| `ACIA` | $DF00 | MC6850, the console |
| `ACIA2` | $DF04 | MC6850, the network line |
| `TICK` | $DF08 | A clock interrupt, 60 times a second, or as the program sets it |
| `DISK` | $DF10 | Drives D0 to D3, with NitrOS-9 images. The 6809 can't wait for a disk, so an image stays in memory while it is mounted |
| `MMU` |  | Eight MC6829 memory management units, for 2 MB of memory; `I MMU` and `R` turn them on |

`I` lists them on the board; see [Devices](../../docs/debugger.md#devices). What a program
writes to a disk reaches the SD card when the CPU stops, on `O sync`, or when the disk is
unmounted.

## Running

Type `L mc6809/mandelbrot.s19` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See [Running
one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.inc`](ffp.inc), at $4000. After the program, load `mc6809/ffp.s19`.

`fmandel_mc6839` runs on [`mc6839.inc`](mc6839.inc), Motorola's MC6839 floating-point ROM
converted from its [public-domain sources](https://github.com/brouhaha/fp09), at $4000.
After the program, load `mc6809/mc6839.s19`.

## Operating systems

### NitrOS-9 Level 1

[NitrOS-9](https://github.com/nitros9project/nitros9) is a multitasking system descended
from Microware's [OS-9](https://en.wikipedia.org/wiki/OS-9), as the Tandy Color Computer ran
it. [The port](nitros9) is for the MC6809 and MC6809E boards, and the HD6309 boards run it
too. Like NitrOS-9 it is under the GNU GPL version 2.

```sh
make nitros9-dsk
make -C .. sync-sd CARD=/run/media/$USER/<label> DISKS=1
```

The first command downloads the system and makes the disks, and the second copies them to
the [SD card](../../docs/samples.md#putting-them-on-an-sd-card). Then, on the board:

```
L mc6809/nitros9.s19
R
G
```

It asks the date and time and gives a shell. `basic09 fmandel.b09` draws the Mandelbrot set,
and `halt` stops the system.

`make nitros9net-dsk` makes a disk for the [network](../../docs/networking.md). Put it in
the first drive with `O D0 mc6809/nitros9netd0.dsk`.

Watch it:
[MC6809](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc6809/nitros9_mc6809.cast),
[on the
network](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc6809/nitros9_net_mc6809.cast).

### NitrOS-9 Level 2

[Level 2](nitros9l2) gives each program an address space of its own, in 2 MB of memory. It
needs the emulated MMU, so turn that on first.

```sh
make nitros9l2-dsk
make -C .. sync-sd CARD=/run/media/$USER/<label> DISKS=1
```

The first command downloads the system and makes the disks, and the second copies them to
the [SD card](../../docs/samples.md#putting-them-on-an-sd-card). Then, on the board:

```
I MMU
L mc6809/nitros9l2.s19
R
G
```

`pmap` shows the memory of each program, and `mmap` all of it.

Watch it:
[MC6809](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc6809/nitros9l2_mc6809.cast).

## Vintage software

- `ASSIST09.S19`: Motorola's ASSIST09 monitor, on the MC6850.
- `BASIC9.S19`: Microsoft's 6809 Extended BASIC, on the MC6850.
  [`mandelbrot.bas`](mandelbrot.bas) is a program for it.
