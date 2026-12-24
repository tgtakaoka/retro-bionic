# MCS-51 samples

For the P8051, P80C51 and P80C52. The console is the i8251 at 0FFF0H.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `uart`, `uartir`, `uartitr` | `echo`, `echoir` and `echoitr` on the on-chip serial port |
| `fmandel_fplib51` | `fmandel` on FPLIB-51; not in the repository |

## Running

Type `L i8051/mandelbrot.hex` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See [Running
one](../../docs/samples.md#running-one).

## On-chip serial port

These programs need a firmware built for [on-chip serial
ports](../../docs/debugger.md#on-chip-serial-ports), and `I UART` to switch the console to
that port.

## Floating point

`fmandel_fplib51` runs on GmEsoft's [FPLIB-51](https://github.com/GmEsoft/FPLIB-51)
(GPL-3.0), at 4000H. `make fmandel_fplib51` downloads and converts it; then load
`i8051/fplib51.hex` after the program.
