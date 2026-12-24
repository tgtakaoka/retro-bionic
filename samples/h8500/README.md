# H8/500 samples

For the H8/510 and H8/536. The console is the MC6850 at $F000.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `encoding` | Probes the encodings on which the manuals and the assemblers differ, and prints what the chip does |
| `fmandel_ffp` | `fmandel` on `ffp` |

## Running

Type `L h8500/mandelbrot.s19` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.inc`](ffp.inc), at $4000. After the program, load `h8500/ffp.s19`. It copies the
library to $F680, which is fast on-chip RAM on the H8/536.
