# INS8070 samples

For the SC/MP III. The console is the MC6850 at X'DF00.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `sio` | `echo`, bit-banged on SA and F1 |
| `INS8073PATCH`, `bb110bps`, `bb4800bps` | Console patches for the BASIC below |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |

## Running

Type `L ins8070/mandelbrot.hex` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.inc`](ffp.inc), at X'4000. After the program, load `ins8070/ffp.hex`.

## Bit-banged console

`sio` and BASIC with a `bb` patch need a firmware built for
[on-chip serial ports](../../docs/debugger.md#on-chip-serial-ports), and `I BitBang` to
switch the console to SA and F1.

## Vintage software

`INS8073ROM.HEX` is the INS8073's BASIC, at 0. Load one patch over it: `INS8073PATCH.hex`
for the MC6850, or `bb4800bps.hex` for its own bit-banged console at the 4800 bps the
firmware expects. `bb110bps.hex` is the same for 110 bps. [`mandelbrot.bas`](mandelbrot.bas)
and [`calendar.bas`](calendar.bas) are programs for it.
