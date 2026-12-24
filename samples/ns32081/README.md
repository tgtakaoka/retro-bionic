# NS32081 samples

Floating point on the NS32016 with an NS32081, which also runs
[`samples/ns32016`](../ns32016). Without the FPU it waits forever. The console is the MC6850
at 0xFFFC00.

| Program | What it is |
|---|---|
| `fmandel` | Single precision on the NS32081 |

## Running

Type `L ns32081/fmandel.hex` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See
[Running one](../../docs/samples.md#running-one).
