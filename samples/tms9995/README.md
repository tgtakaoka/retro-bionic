# TMS9995 samples

With the TMS9995's own instructions and on-chip workspaces; the TMS99105 runs them too, and
the TMS9995 also runs [`samples/tms9900`](../tms9900). The console is the MC6850 at >0080.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith` | The [shared samples](../../docs/samples.md#the-programs) |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |

## Running

Type `L tms9995/mandelbrot.hex` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on the TMS9900's [`ffp.inc`](../tms9900/ffp.inc), our
[fast floating point](../../docs/samples.md#fast-floating-point), with a
[multiply](ffp_fmul.inc) of its own, at >3000. After the program, load `tms9995/ffp.hex`.
