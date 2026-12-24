# TMS7000 samples

For the TMS7000, TMS7001, TMS7002, TMS70C00 and TMS70C02. The console is the MC6850 at
>01F0.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `nmos`, `nmosir`, `nmositr` | `echo`, `echoir` and `echoitr` on the TMS7001's and TMS7002's serial port |
| `cmos`, `cmosir`, `cmositr` | The same on the TMS70C02's |

## Running

Type `L tms7000/mandelbrot.hex` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## On-chip serial port

These programs need a firmware built for
[on-chip serial ports](../../docs/debugger.md#on-chip-serial-ports), and `I Serial` to
switch the console to that port.
