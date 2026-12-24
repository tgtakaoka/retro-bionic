# Z88 samples

For the Z88C00 (Super8). The console is the i8251 at %FF00.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `uart`, `uartir`, `uartitr` | `echo`, `echoir` and `echoitr` on the on-chip UART |
| `fmandel_z8fp` | `fmandel` on Zilog's library |

## Running

Type `L z88/mandelbrot.hex` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_z8fp` runs on [Zilog's Z8 library](../z8), at %3000. After the program, load
`z88/z8fp.hex`.

## On-chip serial port

These programs need a firmware built for
[on-chip serial ports](../../docs/debugger.md#on-chip-serial-ports), and `I UART` to switch
the console to that port.
