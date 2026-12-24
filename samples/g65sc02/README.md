# G65SC02 samples

The programs that gain from the CMOS 6502's instructions, for the G65SC02, R65C02, W65C02S
and W65C816S, which also run the rest of [`samples/mos6502`](../mos6502). The console is the
MC6850 at $DF00.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith` | The [shared samples](../../docs/samples.md#the-programs) |

## Running

Type `L g65sc02/mandelbrot.s19` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).
