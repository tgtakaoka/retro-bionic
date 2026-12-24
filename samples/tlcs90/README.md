# TLCS-90 samples

For the TMP90C802 and TMP90P802. The console is the i8251 at 0FFF0H.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `uart`, `uartir`, `uartitr` | `echo`, `echoir` and `echoitr` on the on-chip serial port |
| `prefetch` | Exercises instruction prefetch on the bus; prints nothing and never ends |

## Running

Type `L tlcs90/mandelbrot.hex` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## On-chip serial port

These programs need a firmware built for
[on-chip serial ports](../../docs/debugger.md#on-chip-serial-ports), and `I UART` to switch
the console to that port.
