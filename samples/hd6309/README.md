# HD6309 samples

[`samples/mc6809`](../mc6809)'s programs rewritten with HD6309 instructions, for the HD6309
and HD6309E. The console is the MC6850 at $DF00.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `mc6x09` | Tells an MC6809 from an HD6309, and halts without printing |
| `hd6309cycles` | Runs every instruction in emulation mode, then in native mode, and halts without printing |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |
| `nitros9`, `nitros9l2` | NitrOS-9 bootstraps |

## Running

Type `L hd6309/mandelbrot.s19` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See [Running
one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.inc`](ffp.inc), at $4000. After the program, load `hd6309/ffp.s19`. It is the
[MC6809's](../mc6809) with HD6309 instructions.

## Operating systems

### NitrOS-9

The [MC6809's NitrOS-9](../mc6809/README.md#nitros-9-level-1), built for the HD6309's faster
native mode.

```sh
make nitros9-dsk
make -C .. sync-sd CARD=/run/media/$USER/<label> DISKS=1
```

The first command downloads the system and makes the disks, and the second copies them to
the [SD card](../../docs/samples.md#putting-them-on-an-sd-card). Then, on the board:

```
L hd6309/nitros9.s19
R
G
```

`make nitros9net-dsk` makes the disk for the [network](../../docs/networking.md). `make
nitros9l2-dsk` makes [Level 2](../mc6809/README.md#nitros-9-level-2), whose boot image is
`hd6309/nitros9l2.s19`.

Watch it:
[HD6309](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/hd6309/nitros9_hd6309.cast),
[on the
network](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/hd6309/nitros9_net_hd6309.cast).
