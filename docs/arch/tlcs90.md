# TLCS-90

Toshiba's TLCS-90 is an 8-bit microcontroller family; the board runs the TMP90C802 with its
memory outside. The Teensy toggles the clock itself, and `#WAIT` holds the CPU at the
prompt. The bus cycle is drawn in
[`pins_tlcs90.cpp`](../../debugger/tlcs90/pins_tlcs90.cpp).

- On-chip RAM (FEC0-FFBF) and I/O (FFC0-FFEF) never show on the bus, so the bus trace lacks
  the accesses to them.
- The bus does not mark opcode fetches either. The debugger finds the instructions by
  matching the bus cycles against tables recorded on a real chip.
