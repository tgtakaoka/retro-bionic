# 8087 samples

Floating point on the D8087 board, with an 80C86 or 80C88; it also runs
[`samples/i8086`](../i8086). The console is the i8251 at 40H.

| Program | What it is |
|---|---|
| `fmandel` | Single precision on the 8087 |
| `dmandel` | Double precision on the 8087 |

## Devices

| Device | Address | What it is |
|---|---|---|
| `NPX` |  | The 8087's interrupt. After `I NPX`, a floating-point exception stops the program; `I NPX 0 type` interrupts it instead |

The others are the [8086's](../i8086/README.md#devices).

## Running

Type `L i8087/fmandel.hex` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See [Running
one](../../docs/samples.md#running-one).
