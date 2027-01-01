# H8/300 samples

For the H8/323. The console is the MC6850 at $FF80.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `sci` | `echo` on the chip's own serial port |

`sci` needs firmware built with the serial handler, which is off by default.

## Running

Type `L h8300/mandelbrot.s19` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).
