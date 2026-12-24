# MN1613 samples

With the MN1613's multiply, divide and floating-point instructions, for the MN1613 and
MN1613A. The console is the i8251 at X'80'.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `farith` | Tests the floating-point instructions |
| `fmandel` | Single precision on the floating-point instructions |

## Running

Type `L mn1613/mandelbrot.hex` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).
