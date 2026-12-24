# scripts

Host tools for the Bionic boards. Each script's docstring is its full
usage.

## Bench

| Script | What it does |
|---|---|
| `bionic-bench.py` | Names each bench (`bench1`, `bench2`, ... by Teensy serial), watches power, flashes and the target seated, and locks a bench or a logic analyzer for one session, with a queue (`lock`, `reserve`, `unlock`, `status`, `env`, `wait`, `watch`, `peek`, `regress`, `rename`, `add`, `set`, `daemon`). |
| `bionic_benches.py` | The library every bench tool imports: finds each Teensy's serial ports (`/dev/serial/by-id` on Linux, `ioreg` on macOS), picks the bench a tool drives (`BIONIC_BENCH`, the one the session holds, or the only one on USB), and keeps the names, locks and firmware records. |
| `bionic-control.py` | Drives one bench: `flash`, `reset`, `send`, `upload`, `run`, `abort`, `probe`, `recover`, and `sd put|sync|get|rm` for files on the SD card (YMODEM through lrzsz). Talks to the bench the session holds; the other bench tools build on it. |
| `sample-sd.py` | Puts a sample directory's OS files (`make <os>-dsk` in `samples/<dir>`) on the card of the bench the session holds, over USB, as the board-build tools do (a card mounted on the host takes them by `make -C samples sync-sd`), after `probe` finds one of the CPUs named at its prompt: unmounts every disk, then `sd sync` per file into `<dir>/`; a `--keep` file, a user disk, only onto a card without one. |
| `bionic-regress.py` | Runs a target's regression suite from `samples/<dir>/bench/regress.toml`: reset, step, samples, haltgo, breakpoint, gountil, disasm, backtrace. |
| `bionic-net.py` | Joins the boards' network lines, the Teensy's third USB serial, to the network and to each other through libslirp: SLIP, the guest's own IP, or with `--drivewire` DriveWire to NitrOS-9; `--ping` and `--traceroute` probe a guest. |
| `bionic_ip.py` | An IP host in Python for a board with no IP of its own: ICMP echo, UDP, TCP and a DNS client. |
| `bionic_drivewire.py` | A DriveWire server for NitrOS-9's virtual channels, `/N1` and on, over `bionic_ip.py`'s host. |
| `record-scenario.py` | Plays a `.scenario` console demo live, or records it as an asciinema cast with `--save`. |
| `telnet-chat.py` | Logs a scenario's host telnet into a board's guest, sending each line only after its prompt (`login:`, `# `). |
| `record-build-cast.py` | Records a build run from the host shell as an asciinema cast, retimed, and reports any absolute host path it shows. |
| `mandelbrot-timing.py` | Times the mandelbrot frames in recorded casts, as `docs/mandelbrot.md` rows. |
| `retime-cast.py` | Moves a cast's first output to 0.5 s and holds its last screen 3 s, in place; `record-scenario.py --save` runs it on each recording. |
| `cut-cast.py` | Writes a copy of a cast with each long silence (a boot, a compile) cut to 1.5 s and a `# [38 s cut: ...]` comment line where it was; `--list` shows the silences to write notes for. |
| `record-cycles.py` | Records bus cycles per instruction pattern on the profile image and checks them against the debugger's cycle tables. |
| `record-rings.py` | Records the bus cycles leading to breakpoints, as fixtures for the matcher's host tests. |
| `script_loader.py` | Loads a script whose file name is no module name, such as `bionic-control.py`, for the tools built on it. |

A session working on a bench:

```sh
scripts/bionic-bench.py reserve bench2   # or lock; returns once it is yours
scripts/bionic-control.py flash          # programs bench2's Teensy only
scripts/bionic-bench.py regress bench2   # every test for the chip seated
scripts/bionic-regress.py samples/mc68hc12/bench/regress.toml reset samples
scripts/bionic-bench.py unlock bench2
```

`scripts/bionic-bench.py peek bench2` follows what bench2 prints while
another session drives it. The daemon logs every power change, flash,
target, CrashReport, lock and command in
`/tmp/bionic-bench/bench-events.log`, and its own start and stop.
`scripts/bionic-bench.py watch --mine` prints each state change of the
benches the session holds, one line per event, for a Claude session's
Monitor; `watch` alone covers every bench, and `--deadline SECONDS` ends
it so a re-arm is explicit.

A cast for a sample, then a shorter copy to share:

```sh
scripts/record-scenario.py samples/dcj11/bsd211.scenario --save samples/dcj11/bsd211.cast
scripts/mandelbrot-timing.py samples/dcj11/bsd211.cast    # docs/mandelbrot.md rows
scripts/cut-cast.py samples/dcj11/bsd211.cast --list
scripts/cut-cast.py samples/dcj11/bsd211.cast bsd211_cut.cast \
    --note "20.3=the bootstrap loads /unix from the disk"
```

A cast may be committed cut, as `samples/dcj11/bsd211.cast` is: the cuts
shorten only silences, never a frame's drawing, so `mandelbrot-timing.py`
reads the same rows from it.

## Logic analyzer

| Script | What it does |
|---|---|
| `logic-analyzer.py` | The analyzer interface; exports the newest capture as a CSV labeled from `samples/<target>/bench/channels.toml`. Captures on the analyzer the session holds, at the fastest sample rates Logic 2 allows for the channels: analog first when some are analog. A channel whose entry has `analog = [high, low]` is sampled analog, its row spanning those volts, and digital as well with `digital = true`. |
| `saleae-logic-pro.py` | Dumps a Logic 2 preset's channel names, or a saved capture's names, trigger and Simple Parallel decoders, as a `channels.toml` table; names a saved capture from one; arms a table's capture and saves it named and decoded. |
| `capture-waves.py` | Captures one wave of a `channels.toml` table while driving the board (reset, steps, a fed echo sample or a run), saves it named and decoded, and prints where the bus activity runs against the window; `--probe` widens the window to size it. |
| `channels-map.py` | Prints a `channels.toml` table's leads and trigger as a Markdown table, or with a second table, only the leads to move from it. |

## Build and boards

| Script | What it does |
|---|---|
| `asm-includes.py` | Lists the files an assembler source includes, for `samples/deps.mk`. |
| `msdos-disk.py` | Builds the FAT12 floppy and 32 MB hard disk images MS-DOS boots from on the sector disk, and lists, extracts and adds their files. |
| `e8087-fixup.py` | Makes an assembled 8087 program call Intel's 8087 emulator E8087, as LINK86 does with E8087.LIB. |
| `omf-link.py` | Links Microsoft's SYSINIT.OBJ and SYSIMES.OBJ after the flat IO.SYS BIOS, and prints their symbols as EQUs. |
| `cpm-disk.py` | Builds the 8" CP/M 2.2 disk images the debugger's sector disk mounts from the SD card, lists, extracts, adds and erases their files, and turns CP/M-86's CPM.SYS into HEX. |
| `route-length.py` | Compares routed track lengths in a KiCad board with straight-line pad distances. |
| `kicad/` | Draws a new board's first schematic, PCB, `<chip>_bionic.toml` and a QFP CPU's STEP model, square or rectangular, marked as in a photo of the chip; see [kicad/README.md](kicad/README.md). |
| `setup_compiledb.py` | PlatformIO extra script that refreshes `compile_commands.json` for clangd. |
| `teensy41.ld`, `teensy41_layout.py` | The linker script and its PlatformIO extra script: libasm and the SD card's libraries in flash, and with `ITCM_OVERLAY` each target directory's code in an ITCM overlay. |
