# W65C816 samples

For the W65C816S, which also runs [`samples/mos6502`](../mos6502) and
[`samples/g65sc02`](../g65sc02). The console is the MC6850 at $DF00.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `detect` | Tells the 6502 variants apart: leaves the answer in A and loops, printing nothing |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |

## Running

Type `L w65c816/mandelbrot.s19` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.inc`](ffp.inc), at $4000, in native mode with 16-bit registers. After the program, load
`w65c816/ffp.s19`.
