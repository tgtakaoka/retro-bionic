# 80296SA samples

[`samples/i8096`](../i8096)'s programs for the S80296SA in 64-Kbyte mode, with its own
`mandelbrot`. The console is the i8251 at 0400H.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `cycles` | Runs every instruction form once to check the debugger's bus-cycle matcher, and halts without printing |

## Running

Type `L i80296/mandelbrot.hex` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).
