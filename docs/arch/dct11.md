# DCT11

The DCT11 (T-11) is a small PDP-11 in 40 pins, with no memory management. It shares samples
and console with the larger [DCJ11](dcj11.md). Addresses here are octal.

## Bus and clock

The chip is static, so the Teensy makes every clock edge in software and parks the CPU by
stopping the clock. The bus cycle is drawn at the top of
[`pins_dct11.cpp`](../../debugger/pdp11/pins_dct11.cpp).

- **Configuration.** The CPU reads its bus width, memory type and start address from the data
  pins at power-up and on every `RESET` instruction. The board drives them each time: a 16-bit
  bus, static memory, start at 173000.
- **A read before each write.** Except for the pushes of a trap or interrupt, the CPU reads an
  address before it writes to it. On a serial port that read would swallow a received
  character, so a device read counts only if no write to the same word follows.

## Console

The console is an emulated DL11 at 177560. Received characters come no faster than on a
9600-baud line, or pasted text would overrun a program that polls.

## Entering the debugger

`HALT` and the HALT input restart the CPU at 173004. For `BPT` and the trace trap of a
single step, the debugger answers the vector with the same address. Every way in thus ends
on one fetch, with the program's PC and status on the stack, and the CPU is parked there. A
step onto a `BPT` or `HALT` is refused, because the trace trap would still be pending after
it.

## Floating point without a multiply

`fmandel_ffp`, the floating-point Mandelbrot, runs on our own
[fast floating point](../samples.md#fast-floating-point) in
[`ffp.asm`](../../samples/pdp11/ffp.asm). The DCT11 has no multiply instruction, so a
product is made by shifting and adding, one bit at a time. Some other chips here look
products up in a table of squares instead. On the DCT11 fetching from a table is too slow
for that to pay.
