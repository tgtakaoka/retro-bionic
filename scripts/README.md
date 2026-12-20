# scripts

Tools that run on your PC to control the boards, test them, record demos and build disks.
The comment at the top of each script gives its full usage.

A **bench** is a base board connected by USB. With several benches, a script works on the one
you locked, so two programs never drive the same board.

## Bench

| Script | What it does |
|---|---|
| `bionic-bench.py` | Names the benches, shows their state and locks a bench or a logic analyzer for one user at a time. |
| `bionic_benches.py` | The library the bench tools share: finds each Teensy's serial ports and picks the bench to drive. |
| `bionic-control.py` | Drives one bench: flash, reset, upload and run a program, and copy files to and from the SD card. |
| `sample-sd.py` | Copies a sample's OS disk files to the SD card of the bench you locked. |
| `bionic-regress.py` | Runs a target's regression tests from `samples/<dir>/bench/regress.toml`. |
| `bionic-net.py` | Connects a board's network line to the PC's network and to the other boards (SLIP, IP or DriveWire). |
| `bionic_ip.py` | An IP host for a board that has no IP stack of its own. |
| `bionic_drivewire.py` | A DriveWire server for NitrOS-9's network channels. |
| `record-scenario.py` | Plays a `.scenario` console demo, or records it as an asciinema cast. |
| `telnet-chat.py` | Logs in to a board's OS over telnet for a scenario. |
| `record-build-cast.py` | Records a build in the host shell as an asciinema cast. |
| `mandelbrot-timing.py` | Times the mandelbrot frames in a cast, as `docs/mandelbrot.md` rows. |
| `retime-cast.py` | Trims the start and end of a cast. |
| `cut-cast.py` | Shortens a cast's long silences, such as a boot, and marks each cut. |
| `record-cycles.py` | Records bus cycles per instruction and checks them against the debugger's cycle tables. |
| `record-rings.py` | Records the bus cycles before breakpoints, as test data for the host tests. |
| `script_loader.py` | Lets one script import another whose name has a hyphen. |

To flash and test a board:

```sh
scripts/bionic-bench.py reserve bench2   # wait until bench2 is yours
scripts/bionic-control.py flash          # program bench2's Teensy
scripts/bionic-bench.py regress bench2   # run every test for the chip seated
scripts/bionic-bench.py unlock bench2
```

`bionic-bench.py peek bench2` shows what a board prints while another program drives it.

To record a demo and make a shorter copy to share:

```sh
scripts/record-scenario.py samples/dcj11/bsd211.scenario --save samples/dcj11/bsd211.cast
scripts/cut-cast.py samples/dcj11/bsd211.cast --list
scripts/cut-cast.py samples/dcj11/bsd211.cast bsd211_cut.cast \
    --note "20.3=the bootstrap loads /unix from the disk"
```

## Logic analyzer

| Script | What it does |
|---|---|
| `logic-analyzer.py` | Captures on the analyzer you locked and exports the capture as a CSV with the signal names from `samples/<target>/bench/channels.toml`. |
| `saleae-logic-pro.py` | Turns a Logic 2 preset or saved capture into a `channels.toml` table, and captures and saves from one. |
| `capture-waves.py` | Captures a wave while driving the board, and saves it named and decoded. |
| `channels-map.py` | Prints a `channels.toml` table's leads as a Markdown table, or the leads to move between two tables. |

## Build and boards

| Script | What it does |
|---|---|
| `asm-includes.py` | Lists the files an assembler source includes, for `samples/deps.mk`. |
| `cpm-disk.py` | Builds CP/M 2.2 disk images for the SD card, and lists, extracts, adds and erases their files. |
| `msdos-disk.py` | Builds MS-DOS floppy and hard disk images, and lists, extracts and adds their files. |
| `e8087-fixup.py` | Makes an 8087 program use Intel's E8087 emulator. |
| `omf-link.py` | Links MS-DOS's SYSINIT after the IO.SYS BIOS. |
| `route-length.py` | Compares a KiCad board's track lengths with the straight-line pad distances. |
| `kicad/` | Tools to draft and finish a new board; see [kicad/README.md](kicad/README.md). |
| `setup_compiledb.py` | Refreshes `compile_commands.json` for clangd. |
| `teensy41.ld`, `teensy41_layout.py` | The Teensy 4.1 linker script and the PlatformIO script that sets its memory layout. |
