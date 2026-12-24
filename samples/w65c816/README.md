# W65C816 samples

For the W65C816S, which also runs [`samples/mos6502`](../mos6502) and
[`samples/g65sc02`](../g65sc02). The console is the MC6850 at $DF00.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `detect` | Tells the 6502 variants apart: leaves the answer in A and loops, printing nothing |

## Running

Type `L w65c816/mandelbrot.s19` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).
