# CDP1802 samples

For the CDP1802; the CDP1804A runs them too. The console is the MC6850 at port 4.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `fmandel_mpm207fp` | `fmandel` on `mpm207fp` |

## Running

Type `L cdp1802/mandelbrot.hex` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See [Running
one](../../docs/samples.md#running-one).

## Floating point

`fmandel_mpm207fp` runs on [`mpm207fp.inc`](mpm207fp.inc), at 4000H. After the program, load
`cdp1802/mpm207fp.hex`. It is our own code in the number format of RCA's CDP18S827 package,
from its [manual](https://archive.org/details/mpm207full); RCA's code isn't online.

## Vintage software

`MCBASIC3.HEX` is BASIC3 V1.1 for the 1802, at 0000H-3FFFH. Its console is a serial line on
Q and #EF3, so it needs a firmware built for [on-chip serial
ports](../../docs/debugger.md#on-chip-serial-ports), and `I Q/#EF3` to switch to that line.
[`mandelbrot.bas`](mandelbrot.bas) is a program for a BASIC.
