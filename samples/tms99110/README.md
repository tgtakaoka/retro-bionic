# TMS99110 samples

Floating point on the TMS99110's Macrostore ROM; it also runs
[`samples/tms99105`](../tms99105). The console is the MC6850 at >0080.

| Program | What it is |
|---|---|
| `farith` | Tests the floating-point instructions |
| `fmandel` | Single precision on the floating-point instructions |
| `tms99110-macro` | The [disassembled](https://forums.atariage.com/topic/274613-99110-rom-disassembly/) Macrostore ROM, to read rather than run |

## Running

Type `L tms99110/fmandel.hex` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).
