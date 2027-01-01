# MC6805 samples

For the MC146805E2; the MC68HC05C0 and MC68HC08AZ0 run them too, with the console moved. The
console is the MC6850 at $17F8.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |

## Running

Type `L mc6805/mandelbrot.s19` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.inc`](ffp.inc), at $0400. After the program, load `mc6805/ffp.s19`.

## Vintage software

`ASSIST05.S19` is Motorola's ASSIST05 1.1 monitor, on the MC6850.
