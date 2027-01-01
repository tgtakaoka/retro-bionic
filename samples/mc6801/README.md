# MC6801 samples

For the MC6801 and HD6301; the MC68HC11 runs them too. The console is the MC6850 at $DF00.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `mc68xx` | Tells the family's chips apart, and halts without printing |
| `sci`, `sciir`, `sciitr` | `echo`, `echoir` and `echoitr` on the on-chip SCI |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |

## Running

Type `L mc6801/mandelbrot.s19` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.inc`](ffp.inc), at $4000. After the program, load `mc6801/ffp.s19`.

## On-chip serial port

These programs need a firmware built for
[on-chip serial ports](../../docs/debugger.md#on-chip-serial-ports), and `I SCI` to switch
the console to that port.

## Vintage software

`LILBUG.S19` is Motorola's LILBUG 1.0 monitor, at $F800. Its console is the SCI, and its
trace needs the board's LILBUG jumper closed.
