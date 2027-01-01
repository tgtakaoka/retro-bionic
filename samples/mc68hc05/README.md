# MC68HC05 samples

For the MC68HC05C0; the MC68HC08AZ0 runs them too. The console is the MC6850 at $FFE0.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `sci`, `sciir`, `sciitr` | `echo`, `echoir` and `echoitr` on the on-chip SCI |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |

## Running

Type `L mc68hc05/mandelbrot.s19` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on the MC6805's [`ffp.inc`](../mc6805/ffp.inc), our
[fast floating point](../../docs/samples.md#fast-floating-point), at $0400. After the
program, load `mc68hc05/ffp.s19`.

## On-chip serial port

These programs need a firmware built for
[on-chip serial ports](../../docs/debugger.md#on-chip-serial-ports), and `I SCI` to switch
the console to that port.
