# PDP-8 (IM6100 / HD6120)

The IM6100 and HD6120 are DEC's 12-bit PDP-8 minicomputer on a chip. Their clock may stop at
any time, so the Teensy holds them simply by not clocking them. The HD6120 board needs a
driver of its own for three I/O lines; see [Hardware](../hardware.md#target-board).

## Resuming with interrupts off

Interrupts are the awkward part. The debugger resumes a program by feeding the CPU
instructions that reload its registers. The one that reloads the flags, `RTF`, also turns
interrupts on. An IM6100 stopped inside an interrupt handler would then take the same
interrupt again and overwrite the handler's return address, which the PDP-8 keeps in
location 0000.

So when the program had interrupts off, the debugger follows `RTF` with `IOF`, which turns
them off again. On the IM6100 it also holds back the interrupt request until the program
itself turns interrupts on. The code is in
[`regs_im6100.cpp`](../../debugger/pdp8/regs_im6100.cpp).
