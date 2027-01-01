# H16 samples

For the HD641016. The console is the MC6850 at $FFDF00.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `encoding` | Probes the opcodes on which the manual and the assemblers differ, and prints what the chip does |
| `ringbank` | An Ackermann function on the ring register banks, overflowing to the stack |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |

## Running

Type `L h16/mandelbrot.s19` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.inc`](ffp.inc), at $4000. After the program, load `h16/ffp.s19`.
