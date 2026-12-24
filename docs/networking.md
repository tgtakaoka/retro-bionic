# Networking

The old operating systems that knew TCP/IP can go online again. 2.11BSD on the PDP-11, Minix
on the 8086, NetBSD on the NS32016 and NitrOS-9 on the 6809 reach the internet, and each
other, and you can log in to them with telnet.

<div align="center">
<img src="images/network.svg" alt="Boards on one network through the host PC" width="900">
</div>

## How it works

**On the board.** The CPUs have no Ethernet. They have what computers of the time used to
dial in: a serial port. The debugger emulates a second one beside the console, and connects
it to the Teensy's third USB serial line. The operating system sends its network packets
there, wrapped in [SLIP](https://en.wikipedia.org/wiki/Serial_Line_Internet_Protocol), the
usual way to carry TCP/IP on a serial line.

**On your PC.** [`scripts/bionic-net.py`](../scripts/bionic-net.py) sits at the other end of
all these lines, and plays three parts:

- The **gateway** passes packets from one board to another.
- The **name server** answers when a system looks up a name, of a board or of any host on the
  internet.
- [**libslirp**](https://gitlab.freedesktop.org/slirp/libslirp), the network code of the QEMU
  emulator, joins the boards to your PC's network. It works as an ordinary program, so
  nothing on the PC has to be set up, and root isn't needed. The boards can call out, but
  nothing outside reaches them, except through the ports you forward.

**NitrOS-9** has no TCP/IP. It speaks
[DriveWire](https://github.com/DrPitre/DriveWire/blob/main/DriveWire%20Specification.md),
a protocol by which a Color Computer uses the disks and the network of a PC, and the script
does the TCP/IP for it.

## Using it

You need Linux or macOS, and libslirp: `apt install libslirp0`, or `brew install libslirp`.
Start the script before the system boots, so that the system can set its clock. For 2.11BSD:

```sh
scripts/bionic-net.py --name live-free-or-die.unix,pdp11 --address 10.211.0.2 -f 2323:pdp11:23
```

`--name` and `--address` are the board's names and address, and `-f` forwards a port of your
PC to the board. Then log in from another terminal:

```sh
telnet 127.0.0.1 2323
```

Each system has its address on its disk:

| System | Options | Login |
|---|---|---|
| [2.11BSD](../samples/dcj11/README.md#211bsd) | `--name live-free-or-die.unix,pdp11 --address 10.211.0.2 -f 2323:pdp11:23` | `wnj`, password `berkeley` |
| [Minix 2.0.4](../samples/i8086/README.md#minix-204) | `--name linux-is-obsolete.by.minix,minix --address 10.211.0.4 -f 2324:minix:23` | `ast`, password `amsterdam` |
| [NitrOS-9](../samples/mc6809/README.md#nitros-9-level-1) | `--name nitros9.home.arpa,nitros9 --address 10.211.0.6 --drivewire -f 2325:nitros9:23` | `user1`, no password |
| [NetBSD 2.0](../samples/ns32016/README.md#netbsd-20) | `--name of-course-it-runs.netbsd,ns32016 --address 10.211.0.8 -f 2326:ns32016:23` | `guest`, password `netbsd` |

For several boards, run the script once for each. They then find each other by name, so a
PDP-11 can `ping minix` or `telnet minix`.

| Command | What it does |
|---|---|
| `bionic-net.py --status` | Lists the lines |
| `bionic-net.py --ping minix` | Pings a board from the PC |
| `bionic-net.py --detach` | Takes a board off the network |
| `bionic-net.py --stop` | Ends the network |

## Demos

- [2.11BSD](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/dcj11/bsd211_net.cast)
- [Minix](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/minix2_net_80c86.cast)
- [NitrOS-9 on an MC6809](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc6809/nitros9_net_mc6809.cast)
- [NitrOS-9 on an HD6309](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/hd6309/nitros9_net_hd6309.cast)
- [NetBSD](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/ns32016/netbsd20_ns32016.cast)
- A PDP-11 and an 8086 logging in to each other, seen from [the PDP-11](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/networking/telnet_bsd211.cast)
  and [the 8086](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/networking/telnet_minix2.cast); see
  [`samples/networking`](../samples/networking/README.md)
