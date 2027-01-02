# MOS6502 samples

For the MOS6502; the G65SC02, R65C02, W65C02S and W65C816S run them too. The console is the
MC6850 at $DF00.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `detect` | Tells the 6502 variants apart: leaves the answer in A and loops, printing nothing |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |
| `fmandel_wozfp` | `fmandel` on the Rankin/Wozniak routines |

## Running

Type `L mos6502/mandelbrot.s19` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See [Running
one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.inc`](ffp.inc), at $4000. After the program, load `mos6502/ffp.s19`.

`fmandel_wozfp` runs on [`wozfp.inc`](wozfp.inc), Roy Rankin and Steve Wozniak's floating
point [routines](https://6502.org/source/floats/wozfp1.txt) from Dr. Dobb's Journal, August
1976, loaded apart with a jump table at $1C00. After the program, load `mos6502/wozfp.s19`.

## Vintage software

`OSI_BAS.S19` is Ohio Scientific's Microsoft BASIC, at $C000, on the MC6850.
[`mandelbrot.bas`](mandelbrot.bas) is a program for a BASIC.
