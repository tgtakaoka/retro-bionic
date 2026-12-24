# Hardware

Two boards make a working system: a **base board** with the controller, and a **target
board** with the CPU. The base is always the same. To change the CPU, change the target
board.

<div align="center">
<img src="images/architecture.svg" alt="Bionic hardware architecture" width="900">
</div>

> **Each board has a power LED. While it is lit, don't move the socket's lever, and don't
> insert or remove a board or a CPU.** Turn the power off and wait until it goes out.

## Base board

![Bionic base board](images/bionic-base.jpg)

### Teensy 4.1

The [Teensy](https://www.pjrc.com/store/teensy41.html) is a small controller board with a
600 MHz Cortex-M7, far faster than the CPUs it serves. Its firmware is everything around the
CPU:

- **Debugger.** Takes your commands, and starts and stops the CPU. It
  [talks to your PC](build.md#serial-ports) over three USB serial lines: the console, a line
  that halts the CPU and shows the log, and one for the [network](networking.md).
- **Assembler and disassembler.** Shows the CPU's code as assembly language, for every
  supported CPU. They come from [libasm](https://github.com/tgtakaoka/libasm).
- **RAM and ROM.** The CPU's memory is the Teensy's own, and up to 16 MB of added PSRAM. The
  CPU puts out an address, and the Teensy answers with the byte.
- **Peripherals.** At some addresses there is a device instead of memory: a serial port, a
  timer, or a disk whose contents are a file on the Teensy's SD card.
- **Clock and bus cycles.** The CPU's clock comes from the Teensy, which follows each cycle
  of the bus and does the CPU's reads and writes. For some CPUs a timer makes a steady clock;
  for the others the firmware makes each tick itself.
- **Board identification.** Reads the target board's name at power-up and picks the driver
  for its CPU, so one firmware serves them all.

### Level shifters

The Teensy's signals are 3.3 V and the CPU's 5 V. Five
[TXS0108E](https://www.ti.com/product/TXS0108E) chips translate between them, eight lines
each. They find the direction by themselves, so a line can carry data both ways.

### Data bus holders

Two [SN74ACT1071](https://www.ti.com/product/SN74ACT1071) chips keep the last value on the
data bus after its driver lets go. The Teensy can so put a byte there and step back at once,
and the CPU still finds it when it looks, with no two chips driving the same line.

### 48-pin ZIF socket

The target board plugs in here. ZIF is zero insertion force: with the lever up the pins slide
in freely, and with it down they are held. The lines are named `P10` to `P57`, and pin
headers beside the socket bring them out for a logic analyzer.

### HALT/RUN switch

Stops a running program and brings back the debugger's prompt. Held down at power-up, it
skips the board identification, to recover a board whose name is wrong.

### USB socket

Brings the power for both boards, and the three serial lines to your PC.

## Target board

![BionicTMS9900 target board and the TMS9900NL it carries](images/bionic-tms9900.jpg)

There are 84 target boards, in [`schematics/`](../schematics), one for each CPU and package.
Most hold little more than the CPU and its identity EEPROM. Others need some of the parts
below; the TMS9900's, in the photo, has them all.

### CPU

The real chip, in a socket, or soldered on if it is a QFP. Related chips can share a
board. The firmware then tells them apart by running instructions that behave differently on
each.

### Identity EEPROM

A tiny memory, the Microchip `11AA010`, that holds the board's name, such as `MC6809`. The
Teensy reads it over a single wire at power-up. A newly built board gets its name once, by
the debugger's [`W` command](debugger.md#board).

### Address multiplexers

The socket has 48 pins, too few for a CPU with many address lines. Multiplexers, `74AHCT157`
and `74HCS153`, pass the address on in two or four parts over the same lines, and the Teensy
chooses which part it sees.

### Addressable latch

The same shortage the other way: a `74HCT259` turns a few of the Teensy's lines into eight
outputs. The Teensy sets one at a time, and the latch holds them all. It drives inputs that
change seldom, such as the interrupts of the TMS9900 and DCJ11.

### DC power

The base supplies 5 V, and some CPUs need other voltages. The target board makes them from the
5 V:

| CPU | Needs besides 5 V |
|---|---|
| TMS9900, TMS9980, P8080 | +12 V and −5 V |
| TMS9981, F3850 | +12 V |
| CP1610 | +11 V and −2.2 V |
| Later chips, such as the H8S/2633 (planned) | 3.3 V |

### Clock driver

Most CPUs take a 5 V clock straight from the Teensy. Some want another voltage, so their target
board has a driver that changes it:

| CPU | Clock voltage | Driver |
|---|---|---|
| TMS9900, P8080 | 12 V | `UCC27324` |
| CP1610 | 11 V | `UCC27324` |
| Later chips, such as the H8S/2633 (planned) | 3.3 V | `74LVC1G17` |
| MC9S12D, MC9S12X | 2.5 V | `74LVC1G17` |

### Boards for experiments

Two more boards help to try a CPU that has no target board yet, with its wiring made by hand:

- The [**mezzanine**](../schematics/mezzanine) has a socket for the CPU, two multiplexers and
  an identity EEPROM, with every line on a labelled header.
- The [**PLCC adapter**](../schematics/mezzanine/bionic-plcc-adapter.pdf) has a socket for a
  68-pin PLCC chip, with every pin on a header.

<div align="center">
<img src="images/bionic-experiment-boards.jpg" alt="Bionic mezzanine board with a Zilog Z8002 in its socket, and the PLCC adapter board" width="720">
</div>

## Making a board

Every board is a KiCad project with a PDF of its schematic and the gerber files, so you can
order one from a PCB maker as it is. CPUs that take only 3.3 V would need
[another base board](3v3-base.md), which is planned.
