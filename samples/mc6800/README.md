# MC6800 samples

For the MC6800, MB8861, MC6802 and MB8870; the MC6801, HD6301 and MC68HC11 run them too. The
console is the MC6850 at $DF00.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `mc68xx` | Tells the family's chips apart, and halts without printing |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |
| `MSPATCH` | Console patch for the BASIC below |

## Running

Type `L mc6800/mandelbrot.s19` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.inc`](ffp.inc), at $4000. After the program, load `mc6800/ffp.s19`.

## Vintage software

- `MIKBUG.S19`: Motorola's monitor, on the MC6850.
- `VTL2.S19`: the VTL-2 language, on the MC6850.
- `MSBASIC.S19`: MITS Altair 680 BASIC 1.1. Load `MSPATCH.s19` over it for the MC6850.
  [`mandelbrot.bas`](mandelbrot.bas) is a program for a BASIC.
