# KL5C80A12 samples

What the KL5C80A12 needs of its own, having no interrupt mode 0. It runs
[`samples/z80`](../z80)'s `mandelbrot`, `fmandel_ffp` and CP/M, and
[`samples/i8080`](../i8080)'s `mandelbrot_mode2`. The console is the i8251 at 40H.

| Program | What it is |
|---|---|
| `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |

## Running

Type `L kl5c80/echoir.hex` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).
