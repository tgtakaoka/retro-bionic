# Development guide

How the project is put together, and how to change it: fix the firmware, support another CPU,
write a sample, or design a board.

- [What is where](#what-is-where)
- [How the debugger is built](#how-the-debugger-is-built)
- [Ideas used in the debugger](#ideas-used-in-the-debugger)
- [Changing the firmware](#changing-the-firmware)
- [Adding a CPU](#adding-a-cpu)
- [Writing a sample](#writing-a-sample)
- [Testing on a board](#testing-on-a-board)
- [Designing a board](#designing-a-board)
- [Recording a demo](#recording-a-demo)
- [Sending a change](#sending-a-change)

## What is where

| Directory | What it holds |
|---|---|
| [`debugger/`](#debugger) | The firmware, in C++ |
| [`samples/`](#samples) | The programs for each CPU |
| [`schematics/`](#schematics) | The boards, as KiCad projects |
| [`pinout/`](../pinout) | The pins of each CPU |
| [`scripts/`](../scripts/README.md) | Tools for your PC |
| [`test/`](../test) | Tests that run on your PC, without a board |

### debugger

The files at the top are shared by all CPUs. Each CPU family has a directory with its driver.

```
debugger/
  main.cpp                 starts everything
  debugger.cpp             the commands
  target.h                 the CPU on the board, as the commands see it
  pins.h regs.h            what every driver must provide
  mems.h devs.h
  cycles.h signals.h       the record of bus cycles
  identity.cpp             reads the board's name, picks the driver
  mc6850.cpp i8251.cpp     emulated serial chips
  sector_disk.cpp ...      emulated disks, timer
  config_debugger.h        what to include in the build
  scn2650/                 a driver
    id_scn2650.cpp           the board's name
    pins_scn2650.cpp         clock, reset, bus cycles, step and run
    signals_scn2650.cpp      one bus cycle, and how to print it
    regs_scn2650.cpp         the registers
    seq_scn2650.h            the instructions it can inject
    mems_scn2650.cpp         the memory
    devs_scn2650.cpp         the devices
    inst_scn2650.cpp         how long each instruction is
    tools/                   scripts that check it against the real chip
  z80/                     another, for the Z80, Z180 and NSC800
  ...
```

[`scn2650/`](../debugger/scn2650) is a small driver and a good one to read first. Begin with
`pins_scn2650.cpp`. Like every `pins_*.cpp` it opens with a drawing of the CPU's bus cycles,
and the times from the data sheet that the code has to keep.

### samples

One directory for each CPU, or for a few that run the same code.

```
samples/
  arith/                   the same programs for a PC
  mc6809/
    README.md                what is here, and how to run it
    Makefile                 builds everything with `make`
    mandelbrot.asm           a program: addresses, vectors, setup
    mandelbrot.inc           its main part, which related CPUs share
    mandelbrot.lst           the listing
    mandelbrot.s19           the image that you load
    mandelbrot.scenario      what to type in the demo
    mandelbrot.cast          the demo
    bench/regress.toml       how to test each program
    nitros9/                 files for an operating system
```

### schematics

One directory for each CPU or package, with everything KiCad needs, so it opens on any PC.

```
schematics/
  base/                    the base board
  mezzanine/               the boards for experiments
  mc6809/
    bionic-mc6809.kicad_pro  the KiCad project
    bionic-mc6809.kicad_sch  its schematic
    bionic-mc6809.kicad_pcb  its board
    bionic-mc6809.pdf        the schematic, to read without KiCad
    mc6809_bionic.toml       which CPU pin goes to which line of the socket
    gerber/                  the files for a PCB maker
    *.kicad_sym *.pretty/    the symbols and footprints it uses
```

## How the debugger is built

<div align="center">
<img src="images/debugger-architecture.svg" alt="Structure of the debugger" width="850">
</div>

The upper part is the same for every CPU. [`Debugger`](../debugger/debugger.h) reads your
commands and passes them to [`Target`](../debugger/target.h), which stands for the CPU on the
board. The lower part is the driver. It has four pieces, and the shared code knows only their
common interface:

| Piece | What it does | Commands that use it |
|---|---|---|
| [`Pins`](../debugger/pins.h) | Drives the CPU: the clock, reset, every bus cycle | `R`, `S`, `G`, `K` |
| [`Regs`](../debugger/regs.h) | Holds the registers while the CPU is stopped | `r`, `=` |
| [`Mems`](../debugger/mems.h) | The memory the CPU sees; assembles and disassembles it | `d`, `m`, `D`, `A` |
| [`Devs`](../debugger/devs.h) | The devices the CPU sees | `I`, `O` |

### At power-up

1. `Identity` reads the name from the target board's EEPROM.
2. Every driver has put its own name on a list. `Identity` looks the name up there.
3. The driver's code is [copied to fast memory](#overlays), and its `Pins` is created, which
   creates the other three.
4. The CPU is reset, and the prompt appears.

### A bus cycle

A CPU does everything in **bus cycles**: it puts out an address, and then reads or writes the
data there. `Pins` answers each one:

1. Wait until the CPU has put out the address, and read it from the pins.
2. For a read, ask `Devs` if the address belongs to a device, or else `Mems`, and put the
   data on the bus. For a write, take the data from the bus and pass it on.
3. Tell the CPU that the data is there, and finish the clock.
4. Record the cycle, for printing later.

In `pins_scn2650.cpp`, `prepareCycle()` does the first step and `completeCycle()` the rest.

### A step

`S` puts these together:

1. `Regs::restore()` loads the registers into the CPU.
2. `Pins` serves the bus cycles of one instruction.
3. `Regs::save()` gets the registers back.
4. The recorded cycles and the registers are printed.

### A run

`G` restores the registers in the same way, and then serves bus cycle after bus cycle, as fast
as it can. Every 10 µs it also looks after the devices, and checks whether you want to stop.

A **breakpoint** is a special instruction, such as HALT or a trap, that the debugger writes
into the CPU's memory just before the run. When the CPU reaches it, the debugger notices,
puts the original instruction back, and saves the registers.

## Ideas used in the debugger

The code below is shortened; the files it comes from have the whole of it.

### Injecting instructions

Few old CPUs can show their registers, so the debugger uses a trick. When the CPU reads its
next instruction, the debugger answers with one of its own, such as "store A". The CPU obeys,
and the debugger takes the value off the bus and keeps it, instead of writing it to memory.
This is called **injecting** and **capturing**. Loading the registers works the same way, with
instructions such as "load A".

You can [watch it happen](debugger.md#execution) with the `V` command.

### Sequences that read like a listing

The instructions to inject are written with functions named after them, from
[`seq.h`](../debugger/seq.h):

```cpp
static constexpr auto SAVE = SeqScn2650().strr(1).strr(2).strr(3);
```

This is "store R1, store R2, store R3" for the SCN2650. Each function adds its bytes and
returns the sequence, so that the next can follow. `constexpr` makes the compiler work out the
bytes, so nothing is left to do while the CPU waits.

### The record of bus cycles

[`Cycles`](../debugger/cycles.h) keeps the last 128 bus cycles in a **ring**: when it is full,
the newest replaces the oldest. That is why the debugger can tell, after a stop, how the
program got there, without slowing it down to print.

Each entry is a `Signals`, with the address, the data and the state of the control pins. To
print a backtrace, the debugger has to know which reads were the start of an instruction. On
some CPUs a pin tells, such as M1 on the Z80. On the others the driver works it out from
tables of what each instruction does on the bus;
[`match_legend.md`](../debugger/match_legend.md) explains them.

### Overlays

The Teensy has a small memory, called ITCM, that runs code at full speed. A bus cycle leaves no
time for anything slower. But all the drivers together are too large for it, and only one is
ever used at a time.

So the drivers stay in flash, each prepared to run at the *same* address in ITCM, and at
power-up the one that is needed is copied there. This is an **overlay**. A driver joins in with
one line in its `id_*.cpp`:

```cpp
TARGET_OVERLAY(scn2650);
```

The build finds the code of each driver by its C++ namespace, so a driver must keep to its own,
and must not call another driver's code.
[`teensy41_layout.py`](../scripts/teensy41_layout.py) sets this up.

### CRTP, or calls without a detour

A few related CPUs often share most of a driver. The MC6809 and MC6809E run and step alike, and
differ only in how a single bus cycle is clocked. The usual C++ way is a base class that calls
a *virtual* function. But a virtual call looks up its destination while the program runs, on
every bus cycle, and the compiler can't build the function into the loop.

The **curiously recurring template pattern**, CRTP, avoids that. The base class is a template, and the
derived class gives *itself* as the argument, as in
[`pins_mc6809_base.h`](../debugger/mc6809/pins_mc6809_base.h):

```cpp
template <typename IMPL>
struct PinsMc6809Engine : PinsMc6809Base {
    const IMPL *impl() const { return static_cast<const IMPL *>(this); }
    void loop() { ... impl()->cycle(); ... }
};

struct PinsMc6809 final : PinsMc6809Engine<PinsMc6809> {
    Signals *cycle() const;    // the MC6809's own bus cycle
};
```

Now the compiler knows exactly which `cycle()` the loop calls, and makes a loop for each CPU.
The code is written once, and runs as if written by hand for each. `Signals` and `Seq` use the
same pattern.

Virtual functions are still the right choice where time doesn't matter, such as printing the
registers.

### Variants chosen by the compiler

Chips that share a board can also differ in small ways: the TMS7000's CMOS versions take the
opposite clock level from the others. The driver finds out which chip it has once, before a
run. The loop is then a template with the variant as its argument, and `if constexpr` leaves
out what that variant doesn't need, as in [`pins_tms7000.cpp`](../debugger/tms7000/pins_tms7000.cpp):

```cpp
template <EngineType E>
struct Traits {
    static constexpr bool cmos = E == ENG_CMOS || E == ENG_CMOS_7002;
    static constexpr uint8_t clkinHi = cmos ? LOW : HIGH;
};
```

So nothing has to ask "which chip is this?" during a bus cycle.

### Reading a whole bus at once

The Teensy can read 32 pins in one go, and the socket is wired so that the lines of a bus lie
next to each other. The top of each `pins_*.h` says where they are, and
[`digital_bus.h`](../debugger/digital_bus.h) does the rest: `busRead(D)` reads the data bus,
`busWrite(D, data)` writes it, and `busMode(D, OUTPUT)` turns it around.

### Two kinds of clock

- **Made by the firmware.** The code sets the clock pin high and low itself, with everything
  else in between. The CPU can't go on without it, so nothing is ever missed.
- **Made by a timer.** [`PwmClock`](../debugger/pwm_clock.h) runs the clock at a steady rate.
  The driver then holds the CPU in each cycle with its READY or WAIT input until the data is
  there. Some chips need this, because they don't work with a clock that stops.

## Changing the firmware

1. [Build it](build.md), and check that your board still works before you change anything.
2. Make the change.
3. Run `make test`, which needs no board.
4. Flash it, and [test it on a board](#testing-on-a-board).

Format C++ with the `.clang-format` in the repository. If you change the timing of a driver,
update the drawing and the comments at the top of `pins_*.cpp` too.

## Adding a CPU

1. Check that [libasm](https://github.com/tgtakaoka/libasm) knows the CPU's instructions.
2. Connect the CPU: wire it up on the [mezzanine board](hardware.md#boards-for-experiments), or
   [design a target board](#designing-a-board).
3. Copy the driver of the CPU most like it, and change it step by step. A good order is the
   clock and reset, then reading the registers, then a single step, then running freely.
4. Write the [samples](#writing-a-sample), and test them on the real chip.
5. Add the CPU to the [README](../README.md), the [list of CPUs](supported-cpus.md) and the
   [list of samples](samples.md).

## Writing a sample

1. Go to the CPU's directory in `samples/`, or make a new one.
2. Write the program. For a new CPU start with `echo`, the simplest, and then `mandelbrot`,
   `arith`, `echoir` and `echoitr`. Port them from a similar CPU.
3. Type `make`, which assembles everything in the directory.
4. Commit the source, the listing and the image, so that nobody has to build it to try it.
5. Describe it in the directory's `README.md`.

A variant is named after its original, as `mandelbrot_mode2` is.

## Testing on a board

The file `bench/regress.toml` in each samples directory says how to run each sample, and what
it should print. For example, `echo` is sent a line, and must send it back:

```toml
[echo]
feed = "ok\r"
expect = "ok"
```

With the board connected and its CPU in place, this runs everything for that CPU, and also
tests reset, single steps and breakpoints:

```sh
scripts/bionic-bench.py regress
```

See [`scripts/README.md`](../scripts/README.md) for the other tools, such as flashing, working
with several boards, and using a logic analyzer.

## Designing a board

1. Start from the [target board](../schematics) of a similar CPU. All have the same parts
   around the CPU: the two rows of pins, the identity EEPROM, the power LED and the bypass
   capacitors.
2. Connect the CPU to the lines `P10` to `P57` of the socket, using the same lines for the
   same jobs as the similar board does.
   [`pinout/bionic_connector.toml`](../pinout/bionic_connector.toml) lists what each line is
   for.
3. Add what the CPU needs: a [multiplexer, a latch, another voltage or a clock
   driver](hardware.md#target-board).
4. Commit the KiCad project, a PDF of the schematic and the gerber files.

[`scripts/kicad/`](../scripts/kicad/README.md) has scripts that draw the first version of a
board.

## Recording a demo

A demo is made from a **scenario**, a list of what to type and when, such as
[`mandelbrot.scenario`](../samples/z80/mandelbrot.scenario). The first command plays it on the
board, and the second also records it:

```sh
scripts/record-scenario.py samples/z80/mandelbrot.scenario
scripts/record-scenario.py samples/z80/mandelbrot.scenario --save samples/z80/mandelbrot.cast
```

## Sending a change

- Keep one subject in a commit, and start its message with the part it changes, in brackets:
  `[z80] Fix the HALT cycle`.
- Say what changed and why, in a sentence or two.
- Update the documentation in the same commit.
- Open a pull request. The tests run on it by themselves.

The rules and pitfalls behind the drivers are kept in [`docs/arch/`](arch), as working notes:
[one file for all](arch/driver-rules.md), and one for each CPU family. Look there when a chip
surprises you.
