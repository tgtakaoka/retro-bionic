# MN1610 samples

In MN1610 instructions, run on the MN1613 and MN1613A. The console is the i8251 at X'80'.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |

## Running

Type `L mn1610/mandelbrot.hex` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.asm`](ffp.asm), at X'4000'. After the program, load `mn1610/ffp.hex`.
