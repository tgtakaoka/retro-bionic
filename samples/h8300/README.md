# H8/300 samples

For the H8/323. The console is the MC6850 at $FF80.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `sci` | `echo` on the chip's own serial port |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |

`sci` needs firmware built with the serial handler, which is off by default.

## Running

Type `L h8300/mandelbrot.s19` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.inc`](ffp.inc) and [`ffp_misc.inc`](ffp_misc.inc), at $4000. After the program, load
`h8300/ffp.s19`.
