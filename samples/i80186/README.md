# 80186 samples

[`samples/i8086`](../i8086)'s programs for the 80C186XL board, with its interrupt controller
set up; `mandelbrot` has 80186 instructions of its own. The console is the i8251 at 40H.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `fmandel_ffp` | `fmandel` on the 8086's `ffp` |

## Running

Type `L i80186/mandelbrot.hex` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on the 8086's
[fast floating point](../../docs/samples.md#fast-floating-point), at 3000H. After the
program, load `i8086/ffp.hex`.
