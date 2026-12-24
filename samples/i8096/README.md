# MCS-96 samples

For the P8095BH, N8097BH, S80C196KB and S80C196KC; the S80296SA has [its own](../i80296).
The console is the i8251 at 0400H.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `cycles` | Runs every instruction form once to check the debugger's bus-cycle matcher, and halts without printing |
| `fmandel_fpal96` | `fmandel` on Intel's FPAL96; not in the repository |

## Running

Type `L i8096/mandelbrot.hex` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See [Running
one](../../docs/samples.md#running-one).

## Floating point

`fmandel_fpal96` runs on Intel's [8096 Floating-Point Arithmetic
Library](https://mark-ogden.uk/files/intel/msdos/asm96/1.4/), at 4000H. `make
fmandel_fpal96` downloads and links it; then load `i8096/fpal96.hex` after the program.
