# KL5C8400 samples

What the KL5C8400 needs of its own: in KC80 mode it takes interrupts in mode 1 only. It also
runs [`samples/z80`](../z80)'s `arith`, `echo` and `echoir`. The console is the i8251 at 40H.

| Program | What it is |
|---|---|
| `mandelbrot` | The [shared sample](../../docs/samples.md#the-programs) |
| `mandelbrot_i8080` | `mandelbrot` in 8080 code |
| `fmandel_ffp` | `fmandel` on `ffp` |

## Running

Type `L kl5c8400/mandelbrot.hex` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
the Z80's [`ffp.inc`](../z80/ffp.inc), at 4000H. After the program, load `z80/ffp.hex`.
