# V20 and V30 samples

8080 programs in the V20 and V30's 8080 emulation mode; in native mode both run
[`samples/i8086`](../i8086). The console is the i8251 at 40H.

| Program | What it is |
|---|---|
| `mandelbrot_8080emu` | [`samples/i8080`](../i8080)'s `mandelbrot`, unchanged, under a native harness |
| `cpm80` | The 8080's CP/M cold boot under one |

## Running

Type `L v30/mandelbrot_8080emu.hex` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See [Running
one](../../docs/samples.md#running-one).

## Operating systems

### CP/M 2.2

The [8080's CP/M](../i8080/README.md#cpm-22), from the same disks, in 8080 emulation mode.

```sh
make cpm80-dsk
make -C .. sync-sd CARD=/run/media/$USER/<label> DISKS=1
```

The first command downloads the system and makes the disks, and the second copies them to
the [SD card](../../docs/samples.md#putting-them-on-an-sd-card). Then, on the board:

```
L v30/cpm80.hex
R
G
```

Watch it:
[V30](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/v30/cpm80.cast).
