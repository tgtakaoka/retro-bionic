# MC9S12X samples

`mandelbrot` with the HCS12X's 16-bit X arithmetic (ASLX, ADDX), for the MC9S12XDP512, which
runs all of [`samples/mc68hc12`](../mc68hc12) but its `sci` programs. The console is the
MC6850 at $DF00.

| Program | What it is |
|---|---|
| `mandelbrot` | The [shared samples](../../docs/samples.md#the-programs) |

## Running

Type `L mc9s12x/mandelbrot.s19` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).
