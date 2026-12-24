# MCS-48 samples

For the 8048 family: P8039, MSM80C39 and P8048. The console is the i8251 at FCH of external
data memory.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `detect` | Tells an MSM80C39 from an 8048, and halts without printing |

## Running

Type `L i8048/mandelbrot.hex` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).
