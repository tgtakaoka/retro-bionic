# Z86 samples

For the Z86C91. The console is the i8251 at %FF00.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `sio`, `sioir`, `sioitr` | `echo`, `echoir` and `echoitr` on the on-chip serial port |
| `fmandel_z8fp` | `fmandel` on Zilog's library |
| `z8671patch` | Console patch for the BASIC below |

## Running

Type `L z86/mandelbrot.hex` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_z8fp` runs on [Zilog's Z8 library](../z8), at %3000. After the program, load
`z86/z8fp.hex`.

## On-chip serial port

These programs need a firmware built for
[on-chip serial ports](../../docs/debugger.md#on-chip-serial-ports), and `I SIO` to switch
the console to that port.

## Vintage software

`z8671.HEX` is the Z8671's
[BASIC/Debug ROM](http://www.armory.com/~rstevew/Public/Micros/Z8/Z8671-BASIC/Z8671-BASIC_ROM_Main.htm),
at 0. Load `z8671patch.hex` over it; its console is the on-chip serial port.
[`mandelbrot.bas`](mandelbrot.bas) is a program for it.
