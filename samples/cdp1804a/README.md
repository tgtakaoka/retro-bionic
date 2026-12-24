# CDP1804A samples

The CDP1802's programs with CDP1804A instructions, such as SCAL/SRET for subroutine calls.
The console is the MC6850 at port 4.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `fmandel_mpm207fp` | `fmandel` on `mpm207fp_1804a` |

## Running

Type `L cdp1804a/mandelbrot.hex` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_mpm207fp` runs on [`mpm207fp.inc`](mpm207fp.inc), [`samples/cdp1802`](../cdp1802)'s
library with CDP1804A instructions, at 4000H. After the program, load
`cdp1804a/mpm207fp_1804a.hex`.
