# TMS99105 samples

With the TMS99105's own instructions, for the TMS99105 and TMS99110; both also run
[`samples/tms9900`](../tms9900). The console is the MC6850 at >0080.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith` | The [shared samples](../../docs/samples.md#the-programs) |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |

## Running

Type `L tms99105/mandelbrot.hex` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.inc`](ffp.inc), at >3000. After the program, load `tms99105/ffp.hex`.
