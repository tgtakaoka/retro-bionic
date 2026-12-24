# DCJ11

The DCJ11 is a PDP-11 with memory management and floating point in one 60-pin package. The
debugger gives it 4 MB of memory and enough PDP-11 peripherals to boot
[Unix V6, V7 and 2.11BSD](../../samples/dcj11/README.md#operating-systems). Its smaller
relative, the [DCT11](dct11.md), has its own page. Addresses here are octal.

## Bus and clock

The chip is static: it waits at any clock edge. So the Teensy makes every edge of the clock
in software, and stops there whenever it needs time. The bus cycle is drawn at the top of
[`pins_dcj11.cpp`](../../debugger/pdp11/pins_dcj11.cpp).

- A memory read takes four clock periods. Other transfers are stretched to at least eight,
  until the board answers with `#CONT`.
- Address and data share the same pins. Read data must not be driven while the CPU's address
  is still on them; if the two collide, the CPU can abort the cycle.
- The upper address bits and the cycle type come through two multiplexers on `P30`-`P33`.

## Memory and devices

The last 8 KB of the 22-bit address space is the I/O page. It holds these emulated devices:

| Device | Address | Interrupt |
|---|---|---|
| DL11, console | 177560 | level 4, vectors 60 and 64 |
| DL11, second serial line | 176500 | level 4, vectors 300 and 304 |
| RH70 disk controller, two RP06 drives | 176700 | level 5, vector 254 |
| KW11-L line clock, 60 Hz | 177546 | level 6, vector 100 |
| Switch register | 177570 | |
| Maintenance register | 177750 | |

- **The second line** is on the Teensy's third USB serial port and carries 2.11BSD's network.
- **A disk transfer** is done whole while the CPU waits in the write that starts it. The line
  clock stands still meanwhile, so the operating system sees no time pass.
- **The switch register** reads 173030 at power-up, which starts Unix single-user. `I SWR
  value` changes it.
- **The maintenance register** says which PDP-11 the board is: 2.11BSD reports an 11/73.
- **Bus timeouts.** On a real machine an address with no device times out and traps. Unix uses
  that to find the size of memory, so the debugger aborts reads of a few such addresses. The
  rest of the I/O page reads 0.

## Entering the debugger

The debugger takes over through the CPU's own traps: `#PWRF` for a halt, `BPT` for a
breakpoint, the trace bit for a single step, and the trap of a `HALT` instruction. It
answers the trap's vector with an address of its own, 017000, and parks the CPU on the fetch
from there. A program may use the same traps itself, so the debugger checks what caused one
before it answers.

017000 is in the kernel's first page, which operating systems keep mapped. The last page
would not do: 2.11BSD maps its overlays there.

After a power-up the stack pointer may lie below 400, where the CPU traps on every push. `R`
moves it to 1000, and a step is refused while it is still below 400.
