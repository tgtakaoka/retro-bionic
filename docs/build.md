# Build & run

## Requirements

- [PlatformIO](https://platformio.org/) — the Teensy platform and toolchain are fetched
  automatically
- A Teensy 4.1 on a Bionic base board
- `teensy-cli` for flashing (installed by the PlatformIO Teensy platform)

Dependencies are declared in `platformio.ini` and resolved by PlatformIO:

| Library | Version | Role |
|---|---|---|
| [`tgtakaoka/libasm`](https://github.com/tgtakaoka/libasm) | 2.1.1 | Assembler and disassembler for every target |
| [`tgtakaoka/libcli`](https://github.com/tgtakaoka/libcli) | 1.5.1 | Serial command-line interface |

## Build and flash

```sh
pio run                 # build the teensy41 environment
pio run -t upload       # build and flash
```

The default environment is `teensy41`; `native` runs the tests on the host
(`pio test -e native`). `teensy41-profile` and `teensy41-stress` are for work on the
debugger itself.

`src_dir` and `include_dir` both point at [`debugger/`](../debugger).

## Serial ports

The board appears on your PC as three serial ports, each with a job of its own:

| Port | What it is for | Linux | macOS |
|---|---|---|---|
| First | The debugger's console, where you type commands | `/dev/ttyACM0` | `/dev/cu.usbmodem*1` |
| Second | Halts a running program when you send any character, and shows the firmware's log | `/dev/ttyACM1` | `/dev/cu.usbmodem*3` |
| Third | The [network](networking.md) line of an operating system | `/dev/ttyACM2` | `/dev/cu.usbmodem*5` |

All run at 115200 8N1. Any terminal program will do; the demos use `minicom`.

### Linux

The numbers are those of a single board with no other such device on the PC. To see which port
is which, list them by name; the endings `if00`, `if02` and `if04` are the first, second and
third:

```sh
ls -l /dev/serial/by-id/
minicom -D /dev/ttyACM0 -b 115200
```

If opening a port gives "Permission denied", add yourself to the group that owns it, `dialout`
on Ubuntu, and log in again. Flashing also needs PJRC's
[udev rules](https://www.pjrc.com/teensy/00-teensy.rules) for the Teensy.

### macOS

The `*` is the Teensy's serial number, so the names stay the same for a board. For the
Teensy 7663820, the ports are `/dev/cu.usbmodem76638201`, `/dev/cu.usbmodem76638203` and
`/dev/cu.usbmodem76638205`:

```sh
ls /dev/cu.usbmodem*
screen /dev/cu.usbmodem76638201 115200
```

`screen` comes with macOS; type `Ctrl-A` and then `K` to leave it. For `minicom`, use
`brew install minicom`. Each port also has a `/dev/tty.*` name, which can wait forever when a
program opens it, so use the `/dev/cu.*` one.

## First contact

Plug a target board into the ZIF socket before powering up: the firmware reads the board's
[identity EEPROM](hardware.md#identity-eeprom) at boot and configures itself for
that processor. Press `?` for the banner, the registers and the list of commands:

```
* BionicMC6809 * 1.0
```

If the identity cannot be read, or you hold the user switch low during reset, the firmware
starts with a null target. `W` writes a new identity string to the board's EEPROM — the
input must be prefixed with `+`.

Then load a program with `U` and paste in one of the `.hex` or `.s19` files from
[`samples/`](../samples). See [samples.md](samples.md).

## Editor setup

`clangd` needs a compilation database:

```sh
make compiledb           # runs: pio run -e teensy41 -t compiledb
```

This regenerates `compile_commands.json`. Re-run it after switching branches or changing
dependencies. `.clangd` in the repository root forces `-xc++` on `.h` files so headers are
parsed as C++.

The database is also generated automatically before each build by
[`scripts/setup_compiledb.py`](../scripts/setup_compiledb.py), except in CI.

## Continuous integration

[`.github/workflows/platformio-ci.yml`](../.github/workflows/platformio-ci.yml) installs both
libraries, runs the host tests (`pio test -e native`) and `pio run -e teensy41` on every
pull request, and on pushes to `main` and `devel` that change more than docs and sample
sources.
