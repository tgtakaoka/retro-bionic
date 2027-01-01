# PDP-11 samples

In base PDP-11 instructions, for the DCT11 and DCJ11; the DCJ11 has
[more of its own](../dcj11). The console is the DL11 at 177560.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |

## Running

Type `L pdp11/mandelbrot.hex` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.asm`](ffp.asm), at 20000. After the program, load `pdp11/ffp.hex`.
