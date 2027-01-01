# MC68HC11 samples

For the MC68HC11A and MC68HC11D. The console is the MC6850 at $DF00.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `mc68xx` | Tells the family's chips apart, and halts without printing |
| `sci`, `sciir`, `sciitr` | `echo`, `echoir` and `echoitr` on the on-chip SCI |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |
| `fmandel_hc11fp` | `fmandel` on HC11FP |

## Running

Type `L mc68hc11/mandelbrot.s19` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See [Running
one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.inc`](ffp.inc), at $4000. After the program, load `mc68hc11/ffp.s19`.

`fmandel_hc11fp` runs on [`hc11fp.inc`](hc11fp.inc), HC11FP, the floating-point package of
Motorola's [application note
AN974](https://www.bitsavers.org/components/motorola/_appNotes/AN-0974_MC68HC11_Floating-Point_Package.pdf),
at $C000. After the program, load `mc68hc11/hc11fp.s19`.

## On-chip serial port

These programs need a firmware built for [on-chip serial
ports](../../docs/debugger.md#on-chip-serial-ports), and `I SCI` to switch the console to
that port.

## Vintage software

`BUFFALO.S19` is Motorola's BUFFALO monitor, at $E000, on the MC6850.
