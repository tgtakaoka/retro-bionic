# Z280 samples

For the Z280; it also boots [`samples/z180`](../z180)'s CP/M. The console is the i8251 at
0140H.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `cmandel` | `mandelbrot` with the on-chip cache on |
| `mmu_echoir` | `echoir` through the MMU, its loop in user mode and its I/O behind system calls |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |

## Running

Type `L z280/mandelbrot.hex` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on the [Z80's](../z80)
[fast floating point](../../docs/samples.md#fast-floating-point), at 4000H. After the
program, load `z280/ffp.hex`.
