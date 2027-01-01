# MC68HC12 samples

For the MC68HC912BD32, MC9S12DG128 and MC9S12XDP512. The console is the MC6850 at $DF00.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `sci_*`, `sciir_*`, `sciitr_*` | `echo`, `echoir` and `echoitr` on the on-chip SCI0, `mc68hc12b` for the MC68HC912BD32 and `mc9s12d` for the MC9S12DG128 |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |

## Running

Type `L mc68hc12/mandelbrot.s19` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.inc`](ffp.inc), at $6000. After the program, load `mc68hc12/ffp.s19`.

## On-chip serial port

These programs need a firmware built for
[on-chip serial ports](../../docs/debugger.md#on-chip-serial-ports), and `I SCI` to switch
the console to that port.
