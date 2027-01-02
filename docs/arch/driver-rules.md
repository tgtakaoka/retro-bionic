# Driver rules

Internal notes: the rules learned while writing the drivers, samples and boards, each with its
reason. New to the project? Start with the [development guide](../development-style.md).

Some words used below:

- A **target** is a CPU the firmware supports.
- The **debugger** is the firmware in [`debugger/`](../../debugger), and the **console** is its
  command prompt ([commands](../debugger.md)).
- To **inject** is to answer the CPU's read with a byte the debugger chose. To **capture**
  is to take the CPU's write without storing it. This is how registers are read and set.
- To **park** a CPU is to hold it still between bus cycles.
- `P10`-`P57` are pins of the connector to the CPU board, and a leading `#` marks an
  active-low signal ([signal names](#signal-names)).

## The code

### Where a target lives

Each CPU family has a directory and a namespace under `debugger/`. Its classes derive from
the shared ones in `debugger/` itself. `debugger/z80/` is a good first example.

| File | Holds |
|---|---|
| `id_<chip>.cpp` | the board name in the identity EEPROM |
| `pins_<chip>.*` | pin map, timing, bus cycles, reset, step and run |
| `signals_<chip>.*` | one recorded bus cycle |
| `regs_<chip>.*` | saving, restoring and printing registers |
| `mems_<chip>.*` | the memory space |
| `devs_<chip>.*` | the emulated devices |
| `seq_<arch>.h` | the instructions it injects |
| `inst_<chip>.*` | instruction tables, if it needs them |

`pins_<chip>.cpp` opens with an ASCII waveform of the bus cycles, then the data sheet's
timing and the delays chosen from it. Keep them current when you change the timing.

### Adding a CPU

1. Check that [libasm](https://github.com/tgtakaoka/libasm) can assemble and disassemble it.
2. Design a [board](#boards), or wire the CPU up on the mezzanine board.
3. Write the target's files, starting from a similar CPU's.
4. Write its [samples](#samples) and `regress.toml`, and [test
   them](#run-the-regression-suite) on the real chip.
5. Write its notes in `docs/arch/`, and add it to the [README](../../README.md) and [supported
   CPUs](../supported-cpus.md).

### C++

- Format with `.clang-format`; turn it off around waveforms.
- Compare a pin read with `LOW`, never `HIGH`: `digitalReadFast()` may return a true value
  that is not equal to `HIGH`.
- When you touch a target's devices, compile with and without `-D ENABLE_SERIAL_HANDLER`. It
  is off by default and hides missing includes.

### Build injected sequences with `Seq`

Write instructions to inject as a `Seq` (`debugger/seq.h`), not as a byte array. It has a
function per instruction, named after the mnemonic, so it reads like a listing
(`debugger/z80/seq_z80.h`):

```cpp
static constexpr auto SAVE_OTHERS = SeqZ80().pushIx().pushIy();
const auto LD_OTHERS = SeqZ80().ldA(_i).ldIA().popIy(_iy).popIx(_ix);
```

- Without variables, make it `static constexpr`: the compiler then checks its length.
- With variables, nothing checks it: make the target's `MAX` big enough for the longest.
- Vectors, stack frames and opcode tables stay arrays.
- Take opcodes from libasm's `asm` command or its tables, not by hand.

### One ITCM overlay per target directory

The Teensy's fast code memory (ITCM) can't hold every target, so at power-up it gets only
the directory the board needs.

- Code that another directory calls goes in the shared `debugger` namespace, as `DevsZ80`
  does.
- A target namespace has no global objects with constructors; create objects from
  `instance()`.
- Each `id_*.cpp` passes `TARGET_OVERLAY(<dir>)` to its `Identity`.
- `teensy_size` counts only shared code. Add the largest `.ovl_*` section from
  `arm-none-eabi-size -A`.
- libasm and the SD card libraries stay in flash (`scripts/teensy41_layout.py`).

## Injecting instructions

### Injection models: sequential cursor vs address-keyed

- **Sequential cursor**: each read takes the next byte of the sequence. A `POP` can then be
  followed by its data, as on the Z80.
- **Address-keyed**: each read gets the byte for its address, as from memory. Use this for a
  CPU that reads an address twice or fetches ahead by words. A `POP` here reads real memory,
  so use load instructions; for a register without one, put the value in memory and point SP
  at it.

### Ending and resuming

- End a sequence when the CPU has read past it, not after a count of bytes: one word can
  hold two instructions.
- A prefetching CPU reads past the end before it takes a final jump. If the sequence must
  end with a jump, the caller has to say so.
- The last instruction may still be waiting to run at that point. Wait for it if anything
  depends on it.
- Keep answering a sequence or an injected vector as long as the CPU asks: a queue flush,
  interrupt or trap makes it fetch again.
- Remember the address where a CPU is parked and resume with `resumeCycle(addr)`, as
  `debugger/i8080/pins_i8085.cpp` does. The pins or the ring may no longer hold it.

## The cycle ring

The latest bus cycles are kept in a ring (`debugger/cycles.h`), from which steps and
backtraces are printed. One of its 128 slots is the cycle in progress.

- **A dump shows the program, not the debugger.** Discard the cycles of breaks, halts and
  register saves, or keep them out with `Cycles::Hold`.
- **Leave refresh cycles out**, even where refresh could be turned off. They would fill the
  ring, and `prev()` must mean the program's previous cycle.

### Cycle tables

If no signal marks where an instruction starts, the debugger matches the cycles against
tables ([notation](../../debugger/match_legend.md)).

- Edit a table's `.txt`, never the `.cpp`. Regenerate it with the command on the `.cpp`'s
  `// Generated by:` line, and replace what follows that line.
- Check tables on the real chip with `scripts/record-cycles.py`; manuals can be wrong. Its
  docstring explains how. Fill memory again after flashing, which clears it.
- For a dummy cycle compare only its kind, not its data: nothing drives the bus then.

## Stopping a running CPU

### The halt port

Any byte sent to the second USB serial port, the **halt port**, stops a running program,
like the HALT switch.

- The run loop must call `haltSwitch()`, or the halt port is never read. Call it only when
  `_devs->loop()` returns true, once in 10 µs, because it stretches the bus cycle. Pad the
  clock phase where the skipped call used to fill it.
- Devices look for input with `peek()`; `available()` can stretch the cycle too.
- The port's handler must read the byte, or it stops every later run as well.
- After a halt, a script must discard leftover console output. Better, end an interactive
  sample the way it expects: a NUL for the echo samples.

If a board doesn't answer, try Ctrl-C, Ctrl-Space, then the halt port. Try a program that
uses the console before you suspect the board.

### Bound every wait loop

Give every loop that waits for the CPU a limit and a way to fail: the halt port can't stop
it. A watchdog reboots the Teensy after 4 seconds without progress, but that loses the
target's state.

### Halt through an entry the CPU takes itself

**Prefer an NMI, TRAP or LOAD input, or an injected trap that masks interrupts.** The CPU
then finishes its instruction and saves its PC and interrupt mask itself. If you just inject
the register save, a waiting interrupt can swallow it. Resume with the instruction that
restores mask and PC together, or with `EI` right before the jump.

Where a CPU has no such entry (the 8051 or CDP1802, for example), read the interrupt mask
before setting it, and enable interrupts in the same instruction as the jump back.

Watch for these:

- After an injected `SWI`, check which vector the CPU read: an interrupt can still win.
- A trap that acts like a call, such as the 8080's `RST`, saves no status and masks nothing.
  It is no better than an injected save.
- An NMI that acts like a call, as on the 8096, can be followed by another interrupt. Serve
  that from memory and save when its handler returns.
- The 8086 fetches from the handler before it has pushed everything. Answer with NOPs until
  it has.
- End the backtrace before the halt's own pushes.
- Devices change interrupt inputs only in `devs->loop()`, which doesn't run during a save or
  restore. If they are the only source of interrupts, holding requests off until the
  program's first fetch is enough. This can't hold off peripherals inside the CPU.

Test halts with the `teensy41-stress` build, whose `y 1024` command makes a halt meet a
waiting interrupt often. Run the regression suite, and `haltgo=30` five times.

### Some CPUs report the PC one byte early

The INS8060 (SC/MP) and INS8070 increment the PC before each fetch, so a stop at `A` prints
`PC=A-1`. To start at `A`, set the PC to `A-1`; breakpoints still take `A`. Set `pc_offset =
-1` in `regress.toml`.

## Driving the bus

### Bus level holders make the data bus turnaround uncritical

The base board holds the last level on the data bus (P6.16-P6.31) until the CPU drives it.
So you can release the bus without exact timing, but a level there never proves that the CPU
is driving it.

### Open-drain reset lines are driven low or released, never high

Some CPUs pull their own reset line low, such as the MC68000's `#RESET` and `#HALT`. Drive
such a line low or release it to `INPUT_PULLUP`; driving it high fights the chip. The boards
carry no pull-up for it.

### Walk the address mux selects in Gray order

Where 74HCS153 multiplexers carry the address, change one select line per step, so they
settle once per step. Hold the CPU meanwhile, and still allow the settling time.

### Change a coded input through a neutral code

`busWrite()` clears bits before it sets them, so the CPU briefly sees a mix of both codes.
For an input it samples every clock, such as the TMS9980's interrupt code, go through the
code for "none", or negate its strobe meanwhile.

### Measure delays, do not calculate them

`delayNanoseconds(n)` makes a phase 10-25 ns longer than `n`, and values below about 20
hardly shorten it.

- Choose `n` from a capture, and write the measured phase beside it: `xtal1_lo_ns = 20;  //
  40 ns`.
- Measure again when the code around it changes, or when delays move between a run-time
  table and constants. Measure on the bus itself; a test loop times differently.
- Look for the shortest phase in the whole capture. It may be on a rare path.
- Work done in a phase counts toward it. So do `assert_debug()` and `negate_debug()`, about
  10 ns each: if the bus fails once they are commented out, add that delay after a bus drive
  or before a sample.

### Making a bus cycle faster

Measure first, in a capture or with the cycle counter `ARM_DWT_CYCCNT`, and remove those
stamps afterwards. Then:

- Access memory without virtual calls and by the word on a 16-bit bus, and look up devices
  once per word.
- Do work as soon as its input is valid. Read data can wait in the port until it's time to
  drive it.
- Handle a special address where it is read, such as in the reset, not in every read.
- Shorten a phase only after measuring how late the CPU's outputs follow the clock.
- Give each branch of a phase its own delay: an injected read skips the memory lookup and is
  quicker.

## Clocks

The Teensy either **bit-bangs** the CPU's clock, one edge at a time, or lets a timer run it.
A bit-banged CPU moves only when the Teensy is ready, so timing is easy, but the clock is
uneven. On a timer the firmware holds each bus cycle with the CPU's wait input until it has
served it.

These boards run from a timer:

| CPU | Clock input | Cycle held by | Default rate |
|---|---|---|---|
| TMS9980, TMS9981 | `P46`, CKIN | `P54`, READY | 10 MHz |
| MC68HC16Z1 | `P47`, EXTAL | `P45`, `#DSACK1` | 10 MHz |
| TMS370Cx5x | `P46`, CLKIN | `P54`, `#WAIT` | 18.75 MHz |
| SCN2650 | `P46`, CLOCK | `P55`, `#OPACK` | 1.25 MHz |
| CP1610 | `P46`, PHI1; `P47`, PHI2 | `P54`, BDRDY | 2 MHz |
| INS8060, INS8070 | `P46`, XIN | `P52`, `#HOLD` | 4.05 MHz |
| P8085 | `P50`, X1 | `P52`, READY | 10 MHz |
| P8080 | `P53`, PHI1; `P47`, PHI2 | `P54`, READY | 2.59 MHz |
| Z8018008, Z8018010 | `P47`, EXTAL | `P52`, `#WAIT` | 16.67 MHz |
| HD64180S | `P47`, EXTAL | `P52`, `#WAIT` | 18.75 MHz |
| Z80 | `P47`, CLK | `P52`, `#WAIT` | 4.05 MHz |
| NSC800 | `P50`, XIN | `P52`, `#WAIT` | 8.11 MHz |
| KL5C80A12 | `P47`, XIN | `P52`, ERDY | 18.75 MHz |
| KL5C8400 | `P47`, CLK | `P52`, `#WAIT` | 25 MHz |
| P8086, D8087 | `P47`, CLK | `P52`, READY | 6 MHz |
| S80C186XL20 | `P47`, X1 | `P52`, ARDY | 12.5 MHz |
| HD641016 | `P47`, EXTAL | `P54`, `#WAIT` | 10 MHz |
| H8/323 | `P47`, EXTAL | `P52`, `#WAIT` | 18.75 MHz |
| H8/510, H8/536 | `P47`, EXTAL | `P52`, `#WAIT` | 18.75 MHz |
| MC68008 | `P47`, CLK | `P44`, `#DTACK` | 10 MHz |
| MC68000, MC68010 | `P47`, CLK | `P44`, `#DTACK` | 10 MHz |
| NS32016 | `P46`, CLK | `P52`, RDY | 10 MHz |

### Clocking a run from a timer

Use a timer for a CPU whose clock must not stop. Otherwise compare the bit-banged machine
cycle with the CPU's rated clock first: the timer's wait states can cost more than it gains.
`debugger/i8080/pins_i8085.cpp` is a good example.

**Setup**

- Use `PwmClock<PIN>` (`debugger/pwm_clock.h`). It masks the output before the pin changes
  hands, so no pulse is cut short. A new pin needs a row in `PwmPin`.
- Reset at a slow, safe rate, identify the part, then switch to its own rate.
- Support the `K` command, which sets the rate for tests, under `#ifdef TUNE_CLOCK`. It may
  go past the rated clock. Size timeouts for the slowest rate.

**Holding a cycle**

- Hold each cycle with the CPU's wait input until it is served, and hold again before the
  next one is sampled. Change that input only outside the CPU's setup and hold window.
- Mask interrupts from the release until the next cycle is held. If the address shares pins
  with write data, mask them until the next address is read.
- Do slow work while a cycle is held, never between the release and the next hold.
- Allow a multiplexed address its settling time even in a held cycle.

**Following the bus**

- Sample a signal only after the edge that makes it valid.
- Don't poll the timer's counter, which is slow to read. Loop the clock back to an input, or
  use the cycle counter.
- A strobe can come late: wait about a clock before deciding a cycle has none.
- Catch a cycle that can't be held in one stretch, with interrupts masked and a time limit.
- After releasing the wait input, wait for the CPU's own sign that it has gone on before
  counting edges.
- When resuming, read from the bus which cycle the CPU waits in, not from the ring.

**Speed**

- Just missing the CPU's sampling edge costs a whole wait state, so a faster clock can run
  slower. Compare captures at two rates.
- Let plain memory reads go without a wait only if the Teensy keeps up. Still hold a fetch
  every 10 µs for the devices and the halt switch, and change interrupt inputs only then.
- If the CPU synchronizes its bus grant, as the INS8060 does, grant ahead of the request for
  a limited time, then wait for the request.
- Pace a bit-banged serial handler by time, with `SerialHandler::setClock()` and `pace()`.

In the commit that moves a target to a timer, update the table [above](#clocks), and mark its
new casts as timer-clocked in [mandelbrot.md](../mandelbrot.md).

### Sampling a CPU output every clock by DMA

The 8086's queue status changes every clock, too fast for the bus loop, so
`debugger/i8086/qs_i8086.cpp` samples it by DMA and `qs_decode_i8086.h` decodes it. To do
the same elsewhere:

- Move the pin to its slow GPIO port; DMA can't read the fast one, and nothing else can read
  the pin there.
- Keep a sample shorter than a clock, or some are lost: read two ports in one request, into
  DTCM.
- Trigger from the clock, delayed to where the signal is stable, and stop at a known clock
  phase.
- Test the decoder on the PC with recorded samples first (`test/i8086/test_qs_decode`).

### Driving a high-voltage clock

The TMS9900, P8080 and CP1610 need 11-12 V clock phases that never overlap. Use a dual
low-side gate driver powered from the CPU's VDD, with 33 Ω in series with each output.

- Prefer the UCC27624, which delays both edges alike. The UCC27324 and UCC27444 narrow the
  gaps between phases by about 10 ns.
- Leave pins 1 and 8 open or tie them to VDD, so that any of the three fits.
- For four phases use two, with the tightest gap inside one chip.

## Emulated devices

- **Print with `consoleWrite()`**, never `Console.write()`, so a prompt's last character is
  sent at once.
- **Reset keeps the wiring.** `reset()` clears a device's registers and pending interrupts,
  not its address or vectors. Only the `I` command, or a program writing the vector
  registers, changes those.
- **A pending request follows a changed vector**, or it might never be negated.
- **What a command lists, it must accept back**, since scripts save and restore listings.
- **Open disk images only through `DiskUnit`** (`debugger/disk_image.h`), and flush once per
  transfer.
- **End a block copy into target memory with `dsb`**, as `SectorDisk::transfer()` does, or
  the next pin reads come late.
- **Reject a damaged HEX or S-record**; never load it. A script must also check the byte
  count, since a lost record shows only there.
- **Keep the pauses in `debugger/ymodem.h`**, which the lrzsz tools need, and run
  `test/test_ymodem` after a change.

## Samples

[Samples](../samples.md) describes the programs.

- Every CPU gets `mandelbrot`, `arith`, `echo`, `echoir` and `echoitr`.
- Where a family runs the same code, a CPU's `.asm` holds only the `cpu` directive, vectors
  and setup. The program is an `.inc` in the family's base directory, which names no CPU and
  uses only instructions they all have.
- Name a variant `<sample>_<variant>`. Plain `fmandel` uses the chip's own floating point,
  `fmandel_<library>` a library.
- Commit the source, the listing and the image, so nobody has to build to try one.
- Give each directory a `README.md`, linked from [samples.md](../samples.md).
- To run another CPU's image unchanged, as the V20 and V30 do with 8080 code, wrap it in a
  small native program (`samples/v30/mandelbrot_8080emu.asm`).

### Word-align a sample's variables on a 16-bit bus

A word at an odd address takes two bus cycles. Put `align 2` before word variables,
interrupt handlers and routines called for every character. Never let code run through the
gap `align` leaves.

### Describe how to test it

`samples/<dir>/bench/regress.toml` says how to run each sample; `drive_table()` in
`scripts/bionic-regress.py` lists the keys.

- Compare `mandelbrot` with `samples/arith/mandelbrot.golden`: a finished picture can still
  be wrong. Use `lines = 6`, which stops at the first whole picture, or after 6 rows and 20
  seconds, as a picture can take minutes.
- `[arith]` expects every line the sample prints, in order. Take them from its own source,
  not from another target.
- `[gountil]` uses `loop_y` instead of `loop_x` on a CPU that draws 6 rows in 20 seconds.
- `[reset]` names a reset vector's bytes, most significant first: `PC = "[FFFE FFFF]"`.
- `io = "SCI"` runs one sample on another console device.

## Casts

A demo, or **cast**, is recorded from a `.scenario` file by `scripts/record-scenario.py`,
whose docstring lists the directives.

- **Start a scenario with `key ?`**, so the cast opens with the board's name. On a freshly
  powered board, load the sample once before recording.
- **A build cast runs from the host shell.** It shows the whole flow from `samples/<arch>`:
  `make`, the build on the board, copying the images, and booting the result. Use
  `scripts/record-build-cast.py`, show no absolute paths of your PC, and give the command
  line beside the link in the docs.
- **For an old operating system**, type no faster than it reads (`typing`) and mask its
  parity bit (`setup I DL11 177`). Unix V6 loses keys less than 50 ms apart.

## Testing on a board

`make test` runs the tests that need no board; run it first.

### Lock a bench before using it

A **bench** is a Teensy on its base board. If people or scripts share a PC, take one with
`scripts/bionic-bench.py lock NAME`; the other tools then refuse it to everyone else. Lock a
logic analyzer the same way. See [scripts/README.md](../../scripts/README.md).

### Run the regression suite

`scripts/bionic-bench.py regress NAME` runs every test for the chip on the board.

- Reset after an upload, not only before: until then the PC comes from the previous
  program's vector.
- Apply `[devices]` before each program, since a reset keeps the wiring.
- `bionic-control.py run <seconds> <n>` times *n* pictures. A run that ends by itself has
  failed.

### Loading a small test by hand

- `M` and `m` take at most 16 values a line. Dump a longer program to check it before you
  blame the CPU.
- `M` and `m` always write, even on an empty line. Look with `p` and `d`.
- `b` asks `clear?` and takes your next input as the answer.

### Plan around flashing

Flashing takes minutes and clears the target's memory; changing a chip is quick. Test all
you can with one image before flashing the next. Name an image after its branch or feature
(`BIONIC_FIRMWARE`), never a commit hash.

### Read the manual before blaming the code

Surprising behavior is usually explained in the chip's manual. `pdftotext -layout` makes a
PDF searchable.

## Using a logic analyzer

- Leads load the bus and change its timing. If a version known to be good fails, remove them
  before you suspect the code, and bisect from that version before you believe a theory.
- Check the leads with a reset capture first; the register save shows swapped lines.
  Conclude nothing from a capture that lacks the signal in question.
- Keep captures triggered and at most 10 ms long (40 ms with `long = true`). Never export
  one that didn't trigger: it can fill the disk.
- An undriven line keeps its last level. An address bit that never changes may be a broken
  connection.

### Capturing reset, step and echoitr waves

Each chip has three reference captures, `<chip>-reset.sal`, `<chip>-step.sal` and
`<chip>-echoitr.sal`, with `_<coprocessor>` after the chip if there is one. They are kept in
`BusCycles/<debugger directory>/`, outside this repository.

A table per board, chip and kind in `samples/<dir>/bench/channels.toml` gives the leads,
trigger, window, decoders and `display` order: clocks, bus status, firmware signals such as
the debug pin, wait and ready, interrupts and resets, then address and data.
`samples/i8086/bench/channels.toml` is a good example. `scripts/capture-waves.py` takes the
capture.

1. Plan all captures so the leads move little. Work from a full map of channels 0-15 in pin
   order (`scripts/channels-map.py`).
2. Power off to move a lead or change the chip. Afterwards check the banner, send one `R` to
   throw away, and load the sample and breakpoints again.
3. Check every channel against its label before saving. Give a lead that never changes to a
   signal that does.
4. Open the console before arming and keep it open; opening it can cause bus cycles.
5. Trigger on the end of reset, on the edge that releases the parked CPU for a step, and on
   the interrupt request for `echoitr`. Don't trigger on a reset's pulse width, which
   varies.
6. Keep 50 µs before the trigger and 50 µs after the sequence; `--probe` finds its end. After
   a reset's register save, keep only about 6 µs, enough to see the CPU parked. Each chip
   needs its own window.
7. For steps, halt `mandelbrot` and send `SSSSSS` in one write; with a coprocessor, step
   some of its instructions too. For `echoitr`, send one character.
8. Save with channel names, decoders and rows 48 high. Have a board's first reset capture
   reviewed before you take the rest.

For the reset at power-up itself, hold the bench's `board-NAME.lock` through the power
cycle, arm once the board is back on USB, then open the console, which the firmware waits
for.

Decode each signal on an edge where it is stable. Without address or write strobes, as on an
8086 in maximum mode, decode the bus three times: the address at the end of T1, read data at
the read strobe's rising edge, and write data at READY's.

## Boards

See [Hardware](../hardware.md) for the board stack, and
[`scripts/kicad/README.md`](../../scripts/kicad/README.md) for drawing and routing a new board.

- Show every supply pin of a CPU symbol with its number; stacked pins hide what is
  connected.
- Size a QFP's pads from the vendor's drawing, from behind the shortest lead's heel to past
  the longest lead's toe. KiCad's own footprint may be too short.
- Generate `<chip>_bionic.toml`, the pin map, with `scripts/kicad/bionic_toml.py`. If an
  older, hand-written one disagrees with the netlist and PCB, the file is wrong.

### Signal names

The 48 lines crossing the connector are named `P10`–`P17`, `P20`–`P27`, `P30`–`P37`,
`P40`–`P47`, `P50`–`P57`. What each carries depends on the CPU's bus style, which is why
[`pinout/bionic_connector.toml`](../../pinout/bionic_connector.toml) has one column per style —
8-bit multiplexed, 8-bit with 16-bit address, 16-bit multiplexed, 16-bit data:

```toml
name = "Bionic Connector"
dip = 48
#          AD8,  D8, AD16, D16
#          A16, A16,  A20, A12
 2 = "P10, AD0,  D0, AD00, D00"
23 = "P53, #RESET"
26 = "P57, #USR_LED"
27 = "P56, #USR_SW"
32 = "P46, CLOCK"
```

Each CPU board then maps its own pinout onto those names in a `*_bionic.toml` file:

```toml
name = "MC6809"
title = "MC6809/HD6309"
dip = 40
 2 = "P51, #NMI"
 8 = "P20, A0"
16 = "P30, A8"
24 = "P17, D7"
32 = "P41, R/#W"
34 = "P47, E"
37 = "P53, #RESET"
```

### Wiring for FlexIO

On a timer clock the firmware must catch every strobe by polling,
and an address that shares its pins with data goes by quickly: on the P8085 at a 10 MHz X1,
ALE lasts 110 ns. The Teensy's FlexIO3 could latch addresses and move data in hardware,
leaving the firmware to read and write buffers. New boards with such a bus are laid out for
it:

- Address and data are on `P10`–`P27`, which are FlexIO3 pins D0–D15 in bus order.
- The address strobe and the read and write strobes are also wired to spare FlexIO3 pins,
  among `P34`–`P37`, `P56` and `P57`, because a pin serves either FlexIO or polling, not
  both.

## Commits and documentation

- Start the subject with the area in lower case: `[z80] ...`, `[scripts] ...`.
- Keep the message short. If the reason isn't plain from the subject, add one or two
  sentences on what changed and why, not how you got there. Wrap at 72 columns.
- Write down what a change taught you, such as a bus timing or a pitfall, in the same
  commit: here, or in the chip's own notes.
