# INS8060 samples

For the SC/MP II. The console is the MC6850 at X'DF00.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `sio` | `echo`, bit-banged on SENSE B and FLAG 0 at 1200 bps |
| `NIBLPATCH`, `NIBL1200BPS`, `FBASPATCH` | Console patches for the BASICs below |

## Running

Type `L ins8060/mandelbrot.hex` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).

## Bit-banged console

`sio` and the BASICs need a firmware built for
[on-chip serial ports](../../docs/debugger.md#on-chip-serial-ports), and `I BitBang` to
switch the console to SENSE B and FLAG 0.

## Vintage software

- `NIBL.HEX` is National's NIBL Tiny BASIC at 0. Load `NIBL1200BPS.hex` over it for the 1200
  bps the firmware expects; `NIBLPATCH.hex` is the same for 110 bps.
- `FBASL.HEX` and `FBASH.HEX` are a
  [floating-point BASIC](https://github.com/ekuester/SCMP-INS8060-NIBL-FloatingPoint-TinyBASIC-Interpreter)
  at X'C000 and X'E000. Load `FBASPATCH.hex` over them; it starts at X'DFC0.

[`mandelbrot.bas`](mandelbrot.bas) and [`calendar.bas`](calendar.bas) are programs for a
BASIC.
