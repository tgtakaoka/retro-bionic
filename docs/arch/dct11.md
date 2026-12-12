# DCT11

Part of [Development style](../development-style.md): read General first.

**Entry.** A HALT instruction and the HALT input (AI7) push the PS and
the PC and fetch the restart address with PS 340; BPT and a T-bit trace
trap push the same frame and read the vector at 14. **[doc]** The
debugger answers that vector with the restart address and 340, so every
entry parks on the fetch of 173004 with the frame below SP. A BPT's PC
is the pushed PC less 2; a step's is the pushed PC. A step sets the T
bit and restores with `RTT`, which defers the trace trap past the next
instruction. A step onto a BPT or HALT is refused: the trace trap would
still be pending after its own trap. **[code]**

**Mode register.** It is read from DAL15-DAL8 and DAL1-DAL0 while #BCLR
is low, at power-up and on every `RESET` instruction, so the board drives
it at both: 153377, start 173000, 16-bit, static memory, normal
read/write so R/#WHB and R/#WLB are valid at the #RAS fall. **[doc]**

**Read before write.** Every write is preceded by a read of the same
address, except the pushes of a trap or interrupt. **[doc]** That read
would take a received character from the DL11's RBUF, so a
device read returns `peek()` and takes effect only if the next
transaction is not a write to the same word. **[code]**

**Console.** The DCT11 and DCJ11 each have a DL11 at 177560, vectors 60 and 64. A
request comes as DONE or READY rises with its interrupt enable set, or
as the enable is set, and the acknowledge that reads its vector drops
it: a level request would interrupt for as long as a program leaves the
transmitter's enable set. Received characters come a 9600 baud character
time apart: all at once, pasted text overruns a program that polls.
**[doc][code][bench]**

**Interrupts.** The DL11 requests level 4 with #VEC, and its vector is
driven on DAL7-DAL0 at the IACK. The AI lines must not change while PI
is high, so a request a device raises inside a transaction is driven
after it. **[doc][code]**

**Clock.** XTL1 is bit-banged: it needs T > 133 ns and each half > 60 ns
at the pin (User's Guide 5.4.2), and the board's 48/48 ns delays give
halves of 64 and 88 ns at least. **[doc]** A high half under about 70 ns
at the connector leaves #RAS asserted through the transactions that
follow an IACK; nothing in the manuals defines such a bus, so it is the
clock to fix, not a transaction to serve. **[bench]** The
clock rests high and the pins are read at the end of a period: #RAS is
seen in the period it falls in with the address still on DAL, and a read's
lookup rides the period that brings #CAS. **[bench]**

- The PS after power-up, as `MFPS` reads it.

## Our own fast floating point **[code]**

`samples/pdp11/ffp.asm` is our own single precision for fmandel, in the
spirit of MC68343 FFP, to the same spec as the 8086's
`samples/i8086/ffp.asm`, in base PDP-11 code:

- Floats keep the IEEE single layout, but mantissas truncate, a biased
  exponent of 0 is zero, a zero result is +0, overflow clamps to
  077577 177777 with the sign and underflow gives +0, so no result has
  exponent 377. There are no NaNs, infinities or flags.
- A float is two words, the high word first, in memory as FP11 keeps
  its F format and in registers as EIS keeps a long: A and the result
  are R0:R1, B is R2:R3, an integer R1 and a long R0:R1. The entries
  may change R2 and R3 (FIXI R0 too) and keep R4 and R5; FCMP keeps
  every register and sets N and Z as `TST` would for the sign of A-B,
  V and C clear, so the signed branches follow.
- The DCT11 has no MUL, DIV or ASH. FMUL takes the top 16 bits of each
  24-bit mantissa and the low 8, and drops the low by low product, by
  shift and add: the multiplier's bits leave its word from the low end
  into C, a set bit adds the multiplicand to the high word, and the
  high word and the multiplier's word rotate right together, so the
  high word ends as the product truncated and the low bits land in the
  multiplier's word. A1*B over B's 24 bits and A0*B1 over A0's 8 are
  32 steps, a square 24. A step is `BCC`, `ADD`, `ROR`, `ROR`, 14
  microcycles on average, unrolled.
- A table of quarter squares would not pay: register operations take 4
  microcycles and an indexed fetch 9, so an 8-by-8 product from the
  table costs about 48, and a 16-by-16 one, four of them and their
  sums, as much as its 16 shift-and-add steps.
- FADD aligns a byte at a time and then a bit, through a jump into an
  unrolled chain of shifts; a difference keeps a guard byte for what B
  loses to its alignment. FSUB flips B's sign. FDIV finds its 24-bit
  quotient one bit a step.
- The jump table at 20000 has 4-byte slots, each a `JMP @#`, in
  `samples/pdp11/ffp_entry.inc`'s order: FADD, FSUB, FMUL, FDIV, FCMP,
  FLTI, FLTL, FIXI and FIXL.
- Checked in a host emulation with the T-11 User's Guide's instruction
  times: every entry agrees bit for bit with the model of the spec on
  random operand pairs and edge cases, and fmandel_ffp's frame is
  golden. fmandel never calls FDIV, FIXI, FIXL or FLTL, so only the
  host checks those.
- The DCT11 draws a frame in 39.8 s. The host emulation, its
  microcycles scaled by the integer mandelbrot's 22.2 s, predicted 40
  to 41 s. **[bench]**
