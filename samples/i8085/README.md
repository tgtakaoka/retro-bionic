# 8085 samples

What the P8085 has beyond [`samples/i8080`](../i8080), whose `mandelbrot`, `arith`,
`fmandel_fpal` and CP/M it runs unchanged. The console is the i8251 at 40H.

| Program | What it is |
|---|---|
| `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `sio` | `echo`, bit-banged on SID and SOD |

## Running

Type `L i8085/echo.hex` to load a program from the SD card, or `U` and paste the file. Then
`R` resets the CPU and `G` runs it. See [Running one](../../docs/samples.md#running-one).

## On-chip serial port

`sio` needs a firmware built for
[on-chip serial ports](../../docs/debugger.md#on-chip-serial-ports), and `I SIO` to switch
the console to SID and SOD.

## Vintage software

`NascomBasic.HEX` and `bios.HEX` are [`samples/i8080`](../i8080)'s.
