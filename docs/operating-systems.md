# Operating systems

The boards below boot an operating system from disk images on the SD card. `L` of the
system's `.hex` loads it and mounts the `.dsk` images beside it on the debugger's disk
controller; `O` mounts or unmounts a single drive and lists them, and `U`, an upload,
mounts nothing, so the demos mount their disks with `O`. Images go through the
[disk cache](debugger.md#disk-cache) on a target that lends it memory.

<table>
<thead>
<tr><th>System</th><th>Boards</th><th><code>L</code></th><th>Disks</th><th>Demo</th></tr>
</thead>
<tbody>
<tr><td rowspan="5"><a href="#cpm-22-on-the-8080">CP/M 2.2</a></td><td>P8080, P8085</td><td><code>i8080/cpm80.hex</code></td><td>A: and B:, sector disk at 50H</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8080/cpm80.cast">P8080</a>, <a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8080/cpm80_p8085.cast">P8085</a></td></tr>
<tr><td>Z80, NSC800, KL5C80A12</td><td><code>z80/cpm80.hex</code></td><td>A: and B:, sector disk at 50H</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z80/cpm80.cast">Z80</a>, <a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z80/cpm80_kl5c80.cast">KL5C80</a></td></tr>
<tr><td>Z180, HD64180S, Z280</td><td><code>z180/cpm80.hex</code></td><td>A: and B:, sector disk at 0150H</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z180/cpm80.cast">Z180</a>, <a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z280/cpm80.cast">Z280</a></td></tr>
<tr><td>Z380</td><td><code>z380/cpm80.hex</code></td><td>A: and B:, sector disk at 0150H</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z380/cpm80.cast">Z380</a></td></tr>
<tr><td>P8086 with a V20 or V30, in 8080 emulation</td><td><code>v30/cpm80.hex</code></td><td>A: and B:, sector disk at 50H</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/v30/cpm80.cast">V30</a></td></tr>
<tr><td><a href="#cpm-86-on-the-8086">CP/M-86 1.1</a></td><td>P8086, D8087</td><td><code>i8086/cpm86.hex</code></td><td>A: and B:, sector disk at 50H</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/cpm86_80c86_8087.cast">80C86 and 8087</a>, <a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/cpm86_80c88.cast">80C88</a></td></tr>
<tr><td><a href="#ms-dos-20-on-the-8086">MS-DOS 2.0</a></td><td>P8086, D8087</td><td><code>i8086/msdos200.hex</code></td><td>A: and B: floppies, C: hard disk, sector disk at 50H</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/msdos200_80c86.cast">80C86</a>, <a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/msdos200_80c88.cast">80C88</a></td></tr>
<tr><td><a href="#ms-dos-211-assembled-on-the-board">MS-DOS 2.11</a>, built on the board</td><td>P8086, D8087</td><td><code>i8086/msdos211.hex</code></td><td>A: and B: floppies, C: hard disk, sector disk at 50H</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/msdos211_80c86_8087.cast">80C86 and 8087</a>, <a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/msdos211_80c88.cast">80C88</a></td></tr>
<tr><td><a href="#minix-204-on-the-8086">Minix 2.0.4</a></td><td>P8086, D8087</td><td><code>i8086/minix2.hex</code></td><td>C: and D: hard disks, sector disk at 50H</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/minix2_80c86.cast">80C86</a></td></tr>
<tr><td><a href="#minix-on-the-network">Minix 2.0.4 on the network</a></td><td>P8086, D8087</td><td><code>i8086/minix2.hex</code></td><td>C: hard disk, sector disk at 50H; tty00 on USART2</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/minix2_net_80c86.cast">SLIP</a></td></tr>
<tr><td><a href="#cpm-68k-on-the-68000">CP/M-68K 1.3</a></td><td>MC68000P, MC68000FN, MC68008P, MC68008FN, MC68010P, MC68010FN</td><td><code>mc68000/cpm68k.s19</code></td><td>A: and B:, sector disk at FFFFE0H</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc68000/cpm68k_mc68000p.cast">MC68000P</a>, <a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc68000/cpm68k_mc68010p.cast">MC68010P</a></td></tr>
<tr><td><a href="#minix-15-on-the-68000">Minix 1.5</a>, built for the board</td><td>MC68000P, MC68000FN, MC68010P, MC68010FN</td><td><code>mc68000/minix15.s19</code></td><td>A: and B:, 32 MB each, sector disk at FFFFE0H; tick at FFFFE8H</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc68000/minix15_mc68000p.cast">MC68000P</a>, <a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc68000/minix15_mc68010p.cast">MC68010P</a>, <a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc68000/minix15_build_mc68000p.cast">build</a></td></tr>
<tr><td rowspan="2"><a href="#cpm-8000-on-the-z8002">CP/M-8000 1.1</a></td><td>Z8002</td><td><code>z8002/cpm8002.hex</code></td><td>A: and B:, sector disk at 0150H</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z8002/cpm8000.cast">Z8002</a></td></tr>
<tr><td>Z8001</td><td><code>z8001/cpm8001.hex</code></td><td>A: and B:, sector disk at 0150H</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z8001/cpm8000.cast">Z8001</a></td></tr>
<tr><td rowspan="2"><a href="#cpm-8000-12-from-source">CP/M-8000 1.2</a>, built on the board</td><td>Z8002</td><td><code>z8002/pcpm8002.hex</code></td><td>A: and B:, sector disk at 0150H</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z8002/pcpm8000.cast">Z8002</a></td></tr>
<tr><td>Z8001</td><td><code>z8001/pcpm8001.hex</code></td><td>A: and B:, sector disk at 0150H</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z8001/pcpm8000.cast">Z8001</a></td></tr>
<tr><td rowspan="2"><a href="#nitros-9-on-the-6809">NitrOS-9 Level 1</a></td><td>MC6809, MC6809E, HD6309, HD6309E</td><td><code>mc6809/nitros9.s19</code></td><td>/DD and /D1, RAM disk at DF10</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc6809/nitros9_mc6809.cast">MC6809</a></td></tr>
<tr><td>HD6309, HD6309E, in native mode</td><td><code>hd6309/nitros9.s19</code></td><td>/DD and /D1, RAM disk at DF10</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/hd6309/nitros9_hd6309.cast">HD6309</a></td></tr>
<tr><td rowspan="2"><a href="#nitros-9-on-the-network">NitrOS-9 Level 1 on the network</a></td><td>MC6809, MC6809E, HD6309, HD6309E</td><td><code>mc6809/nitros9.s19</code></td><td>/DD of <code>nitros9netd0.dsk</code>; /N on ACIA2 at DF04</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc6809/nitros9_net_mc6809.cast">MC6809</a></td></tr>
<tr><td>HD6309, HD6309E, in native mode</td><td><code>hd6309/nitros9.s19</code></td><td>/DD of <code>nitros9netd0.dsk</code>; /N on ACIA2 at DF04</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/hd6309/nitros9_net_hd6309.cast">HD6309</a></td></tr>
<tr><td rowspan="2"><a href="#nitros-9-level-2-on-the-mc6829">NitrOS-9 Level 2</a>, on the MC6829 MMUs</td><td>MC6809, MC6809E, HD6309, HD6309E</td><td><code>mc6809/nitros9l2.s19</code></td><td>/DD and /D1, RAM disk at FF10 of the kernel block; <code>I MMU</code></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc6809/nitros9l2_mc6809.cast">MC6809</a></td></tr>
<tr><td>HD6309, HD6309E, in native mode</td><td><code>hd6309/nitros9l2.s19</code></td><td>/DD and /D1, RAM disk at FF10 of the kernel block; <code>I MMU</code></td><td></td></tr>
<tr><td><a href="#unix-v6-on-the-dcj11">Unix V6</a></td><td>DCJ11</td><td><code>dcj11/unix_v6.hex</code></td><td>hp0, RH70</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/dcj11/unix_v6.cast">V6</a></td></tr>
<tr><td><a href="#unix-v7-on-the-dcj11">Unix V7</a></td><td>DCJ11</td><td><code>dcj11/unix_v7.hex</code></td><td>hp0, RH70</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/dcj11/unix_v7.cast">V7</a></td></tr>
<tr><td><a href="#211bsd-on-the-dcj11">2.11BSD</a></td><td>DCJ11</td><td><code>dcj11/bsd211.hex</code></td><td>hp0, RH70</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/dcj11/bsd211.cast">2.11BSD</a>, <a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/dcj11/bsd211_build.cast">build</a></td></tr>
<tr><td><a href="#networking-over-slip">2.11BSD on the network</a></td><td>DCJ11</td><td><code>dcj11/bsd211.hex</code></td><td>hp0, RH70; sl0 on the second DL11</td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/dcj11/bsd211_net.cast">SLIP</a></td></tr>
<tr><td><a href="#netbsd-20-on-the-ns32016">NetBSD 2.0</a>, ported to the board</td><td>NS32016, NS32081</td><td><code>ns32016/netbsd20.hex</code></td><td>bd0, the 64 MB root, and bd1, 32 MB for paging, block disk at FFFC20; tick at FFFC10; sl0 on ACIA2 at FFFC04; <code>I MMU</code></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/ns32016/netbsd20_ns32016.cast">NS32016</a>, <a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/ns32016/netbsd20_ns32081.cast">NS32081</a></td></tr>
</tbody>
</table>

## Building and booting

The systems are not in the repository. `make <os>-dsk` in the sample directory downloads
what it needs once, pinned and checked by sha256, into a `*.fetch/` folder there,
builds the boot image and the disks, and works offline afterwards; plain `make` builds
only the samples, and `make distclean` removes the downloads and the disks. Then
[`sync-sd`](samples.md#putting-them-on-an-sd-card) puts them on the SD card mounted on
the host:

```sh
cd samples/i8080
make cpm80-dsk
make -C .. sync-sd CARD=/run/media/$USER/<label> DISKS=1
```

A user disk goes only onto a card without one, so files saved there stay; `DISKS=new`
replaces it. On the board, `L` of the image in the table, `R`, then `G` boots the system.

The build demos run everything from the host shell, recorded with
`scripts/record-build-cast.py`: `make <os>-dsk`, then `scripts/sample-sd.py` puts the
system on the bench's card over USB, and the scenario uploads its boot image, mounts its
disks and boots it.

## CP/M 2.2 on the 8080

[`samples/i8080/cpm80bios.inc`](../samples/i8080/cpm80bios.inc) is a CP/M 2.2 BIOS in
8080 instructions: the console on the i8251 and four drives on the sector disk.
[`cpm80.asm`](../samples/i8080/cpm80.asm) is the cold boot that `L` loads; it reads the
system from A:'s system tracks. [`scripts/cpm-disk.py`](../scripts/cpm-disk.py) builds
and reads the disks. CP/M 2.2 comes from [cpm.z80.de](http://www.cpm.z80.de/download/)
([license](http://www.cpm.z80.de/license.html)).

`make cpm80-dsk` in `samples/i8080` makes `cpm80.hex`, `cpm80a.dsk` and `cpm80b.dsk`.
A: is an 8 MB `hd8` disk with the CP/M tools, BDS C, MBASIC and, in user 1, Aztec C80.
B: is the user disk with `fmandel.bas`, `imandel.c` and `mandel.asm`; each compiler's
sources sit in its own user. C: and D: take disks mounted with `O`.

- MBASIC: `B>A:MBASIC FMANDEL`.
- BDS C: `A>SUBMIT BDSC IMANDEL`, then `A>B:IMANDEL`.
- DRI's ASM: `A>ASM B:MANDEL`, `A>LOAD B:MANDEL`, then `A>B:MANDEL`.
- Aztec C80: `A>USER 1`, `A>CC B:FMANDEL.C`, `A>AS B:FMANDEL.ASM`,
  `A>LN B:FMANDEL.O M.LIB C.LIB`, then `A>B:FMANDEL`.

On a V20 or V30, `v30/cpm80.hex` enters 8080 emulation with the 8080's cold boot and
disks; `make cpm80-dsk` in `samples/v30` puts them beside it.

### On the Z80

The Z80, NSC800 and KL5C80 boot the same cold boot and BIOS from `z80/`, whose
`make cpm80-dsk` adds HI-TECH C 3.09
([agn453/HI-TECH-Z80-C](https://github.com/agn453/HI-TECH-Z80-C)) in user 2 of A:,
Aztec's Z80 compiler `CZ.COM` in user 1, and the Z80 sources in user 2 of B:. In user 2:

- `A>C309-21 -LF -EB:FMANDEL.COM B:FMANDEL.C` and
  `A>C309-21 -EB:IMANDEL.COM B:IMANDEL.C` build the mandelbrots onto B:.
- `A>ZAS -OB:MANDEL.OBJ B:MANDEL.ASM`, `A>LINQ -C100H -OB:MANDEL.COM B:MANDEL.OBJ`, then
  `A>B:MANDEL`.

### On the Z180, Z280 and Z380

The Z180, HD64180S, Z280 and Z380 decode 16-bit ports, so `samples/z180` has a BIOS
with their port routines on a copy of the Z80's A:. The Z380 boots the same disks from
`samples/z380`, with a cold boot that makes its memory wrap at 64K as CP/M's programs
expect.

## CP/M-86 on the 8086

[`samples/i8086/cpm86bios.asm`](../samples/i8086/cpm86bios.asm) is a CP/M-86 1.1 BIOS on
the same console and sector disk. `L` loads the cold boot,
[`cpm86.asm`](../samples/i8086/cpm86.asm), which, as DRI's loader does, finds `CPM.SYS` in
A:'s user 0, loads it in segment F000H and enters the BIOS; a reset boots it again.
`CPM.SYS` holds DRI's CCP and BDOS with the BIOS. `make cpm86-dsk` in `samples/i8086`
makes `cpm86a.dsk`, with `CPM.SYS`, and `cpm86b.dsk`, from DRI's
[CPM-86.zip](http://www.cpm.z80.de/download/CPM-86.zip) and its languages.
DDT86's breakpoints and trace stop in the debugger, which owns INT 1-3.

A:'s user 0 holds the system, CBASIC and Personal BASIC, user 1 DRI's C 1.11 and user 2
Aztec C86 3.2d; each program on B: sits in the user of what builds it.

- Personal BASIC, on B:: `A:BASIC`, `OLD FMANDEL.PB`, `RUN`.
- CBASIC: `A>CB86 B:FMANDEL`, `A>LINK86 B:FMANDEL=B:FMANDEL,CB86.L86[S]`, then
  `A>B:FMANDEL`.
- DRI C: `A>USER 1`, `A>DRC B:IMANDEL`, `A>LINK86 B:IMANDEL=IMANDEL`, then `A>B:IMANDEL`.
- Aztec C on the 8087: `A>USER 2`, `A>CC -I2/A: B:FMANDEL.C`,
  `A>LN -O B:FMANDEL.CMD B:FMANDEL.O M87.LIB C.LIB`, then `A>B:FMANDEL`. `M87S.LIB`
  falls back to software floating point without an 8087.
- ASM86: `A>ASM86 B:FMANDEL`, `A>GENCMD B:FMANDEL`, then `A>B:FMANDEL`.

## MS-DOS 2.0 on the 8086

[`samples/i8086/rombios.asm`](../samples/i8086/rombios.asm) is a PC-style ROM BIOS: INT
10H and 16H on the USART, INT 13H on the sector disk, INT 1AH from the debugger's timer,
and INT 19H, which boots A: when it is mounted and the hard disk otherwise. MS-DOS 2.0
runs on it from [microsoft/MS-DOS](https://github.com/microsoft/MS-DOS) (MIT), with
[`msdosbio.asm`](../samples/i8086/msdosbio.asm) as the OEM's IO.SYS.
`scripts/msdos-disk.py` writes, lists, reads and adds to the FAT12 images.

`make msdos200-dsk` in `samples/i8086` makes `msdos200.hex`, `msdos200a.dsk`, a 360K boot
floppy, as A:, `msdos200b.dsk`, a blank floppy, as B:, and `msdos200c.dsk`, a 32 MB hard
disk with every utility, as C:. The boot asks the date and time and prompts `A>`; with A:
unmounted (`O A`) it boots the hard disk to `C>`.

### MS-DOS 2.11, assembled on the board

Microsoft's repository has no 2.11 binaries, so the board assembles them under MS-DOS
2.0, with MASM 5.10 and LINK 3.65 from the same repository. The kernel is
[John Elliott's tree](https://www.seasip.info/DOS/) (MIT), which completes Microsoft's
sources; `debugger/i8086/tools/msdos-build.py` sets them up as the generic OEM MS-DOS.
With 2.0's disks on the card and the bench locked:

```sh
cd samples/i8086
make msdos200-dsk
../../scripts/bionic-bench.py lock bench1
make msdos211-dsk
```

boots a build disk on the board, runs `BUILD`, checks the objects against the known
build, and makes `msdos211.hex` and its disks. C: also has MASM, LINK and Microsoft C
5.10; B: has `fmandel.c` and `imandel.c`. `MSC` sets the compiler's paths, then
`CL FMANDEL.C` on B: builds `FMANDEL.EXE`, which uses an 8087 when the board has one.
`COUNTRY=081` in CONFIG.SYS gives Japan's date format, `044` the UK's.

## Minix 2.0.4 on the 8086

Minix 2.0.4's 16-bit kernel, under Prentice Hall's BSD licence, runs in real mode on the
PC BIOS as on a PC/XT, and the hard disk boots the PC's way: the BIOS reads Minix's
masterboot, which reads the root partition's boot block, which loads the boot monitor
`/boot`, which loads the kernel image `/minix`. The board's drivers are in
[`samples/i8086/minix2`](../samples/i8086/minix2): a console on the USART in place of the
PC's screen and keyboard, and the clock on the debugger's timer at 60 Hz; the boot monitor
polls for keys instead of waiting with HLT, at which the debugger ends a run. The disks go
through the BIOS's INT 13H (`c0=bios`); the kernel has no other driver. The patch and the
console driver carry Minix's licence, [`LICENSE`](../samples/i8086/minix2/LICENSE).

`make minix2-dsk` in `samples/i8086` downloads the distribution
(`debugger/i8086/tools/minix2-fetch.py`) and builds it on the host with Minix's own
compiler: `debugger/i8086/tools/minix2-run.py` runs Minix's 8086 programs (`sh`, `make`,
ACK's `cc`, `installboot`) on unicorn, with their system calls served by the host. It makes
`minix2.hex`, the BIOS; `minix2c.dsk`, a 32 MB hard disk, as C:, with root on partition 0
and `/usr` on 1, the system's sources included; and `minix2d.dsk`, a user disk with
`imandel.c`, as D:. The boot asks the date as MMDDYYhhmmss, the board having no clock chip,
and comes up multi-user; root has no password, and `mount /dev/c0d1p0 /mnt` mounts D:. Real
mode cannot return to the boot monitor, so `shutdown -h now` halts the CPU. The board's
RAM goes on past the PC's 640K, so the monitor's `memory` gives Minix A0000H-EFFFFH too.

### Minix on the network

The boot monitor's `n` starts Minix with `servers=inet`, its TCP/IP server, on a pseudo IP
network (`/etc/inet.conf`). `/etc/rc.net` runs `slip` on `/dev/tty00`, the second USART on
the Teensy's third USB serial, as Minix 10.211.0.4, sets the clock with `rdate` and starts
`in.telnetd` and `in.ftpd`. On the host,

```sh
scripts/bionic-net.py --name linux-is-obsolete.by.minix,minix --address 10.211.0.4 -f 2324:minix:23
```

joins the line to the network through libslirp, as for 2.11BSD: the bridge is the gateway
10.211.0.1 and the name server 10.211.0.3, and the host's port 2324 is Minix's telnet.
`login` takes root's empty password on the console only; over telnet, Tanenbaum's account
`ast` logs in with the password `amsterdam`. Minix's `nonamed` serves names from
`/etc/hosts` and asks 10.211.0.3 for the rest. `host` wants a fully qualified name with a
trailing dot, as in `host freechess.org.`: it tries the board's domain `by.minix` first,
and gives up on that name server's answer, which is not authoritative.

### Boards on one network

One bridge serves every bench's line: SLIP, or DriveWire for NitrOS-9 (see [NitrOS-9 on
the network](#nitros-9-on-the-network)). `scripts/bionic-net.py` attaches the line of the
bench the caller holds, or of a bench or port it names, and starts the bridge when none is
running; `--detach` takes the line away, `--status` lists the lines, and `--stop` ends the
bridge, which logs to `/tmp/bionic-net/bridge.log`. A line that goes away, as on a reflash
or a power-off, comes back by itself, and the other lines carry on. Each guest keeps the
address its disk gives it, 2.11BSD 10.211.0.2 and Minix 10.211.0.4, which `--address`
tells the bridge before the guest first speaks; `--name` gives its full name and aliases,
`live-free-or-die.unix,pdp11` and `linux-is-obsolete.by.minix,minix`, and `-f` forwards a
host port to it. The bridge passes packets between guests itself and answers their names,
so with both benches attached Minix runs `ping pdp11` and `telnet pdp11`, and 2.11BSD runs
`ftp minix`. A scenario attaches its line in `setup` and detaches it in `teardown`.
[`samples/networking`](../samples/networking) has a demo of both boards at once,
`telnet_bsd211.scenario` and `telnet_minix2.scenario`, run together: each board waits in a
shell loop until the other's telnetd answers, looks it up, pings it, telnets to it, prints
its name, `who` and a banner from itself, then `imandel.c`, which it compiles and runs
there, and lists every process there before it leaves. The visitor keeps `/tmp/visitor` on
the board it visits, `ongoing` and then `finished`; each board waits for its visitor's
`finished`, deletes the file and only then goes down, so that neither halts while the
other is logged in to it.

## CP/M-68K on the 68000

[`samples/mc68000/cpm68kbios.asm`](../samples/mc68000/cpm68kbios.asm) is a CP/M-68K 1.3
BIOS on the ACIA and the sector disk. `cpm68k.s19`, from
[`samples/mc68000/cpm68k.asm`](../samples/mc68000/cpm68k.asm), is the cold boot: as DRI's
CPMLDR does, it finds `CPM.SYS` in A:'s directory, an absolute command file holding DRI's
CCP and BDOS and the BIOS, and loads it at 15000H. `make cpm68k-dsk` in `samples/mc68000`
makes `cpm68ka.dsk`, `CPM.SYS` on it, and `cpm68kb.dsk`, with the tools of
[68kv1_3.zip](http://www.cpm.z80.de/download/68kv1_3.zip), the Alcyon C of 1.2 and
CBASIC. It boots on the MC68000, the MC68HC001 on either bus width, the MC68008 and the
MC68010.

On the first boot, `AS68 -I AS68INIT` at `A>` initialises the assembler. Then at `B>`:

- `CBASIC FMANDEL` compiles and runs `fmandel.bas`.
- `CCFFP FMANDEL` and `CCIEEE FMANDEL` build `fmandel.c` in Motorola's fast floating
  point and in IEEE single precision.
- `CC IMANDEL` builds the integer `imandel.c`, `samples/arith/imandel.c`.

On the MC68010, where `MOVE from SR` is privileged, DRI's 68000 system and its programs
take a privilege violation; the BIOS turns the instruction into `MOVE from CCR`, which
reads the same flags, and runs it again, so one system serves both.

## Minix 1.5 on the 68000

Minix 1.5 for the Atari ST, rebuilt for the board. `make minix15-dsk` in `samples/mc68000`
downloads the ten Minix-ST 1.5 disks from [minix3.org](https://www.minix3.org/), builds
the Hatari emulator, with SDL2 and EmuTOS, from pinned sources, and boots Minix-ST in it.
There the system is built from its sources with the board's drivers in
[`samples/mc68000/minix15/`](../samples/mc68000/minix15/): the console on the ACIA, the four
drives of the sector disk as `/dev/hd0`-`/dev/hd3`, and the tick timer as the clock. That
takes about ten minutes the first time and five after. `minix15a.dsk` is the root, with
`/usr`, its sources included, and `/minix`, the system; `minix15b.dsk` is the user disk,
with `imandel.c`. Both are hd32, 32 MB images of 512-byte sectors.

`minix15.s19`, from [`samples/mc68000/minix15.asm`](../samples/mc68000/minix15.asm), is the
bootstrap: it finds `/minix` in A:'s file system and loads its programs, kernel, mm, fs
and init, from 0. One kernel runs on the MC68000 and the MC68010: at start it tells them
apart by a trap's exception frame, and on the MC68010 it takes the format word that ends
each frame into account. `root` has no password. `/etc/mount /dev/hd1 /user`, then in `/user`
`cc -o imandel imandel.c; ./imandel` draws the set; Minix 1.5's ACK C has 16-bit int and no
floating point. Run `sync` before halting the board.

## NetBSD 2.0 on the NS32016

NetBSD 2.0 with demand paging, a port of its pc532 kernel, whose NS32532 is an NS32016
with an FPU and an MMU of its own. The boards have no MMU: the debugger translates
addresses itself, with the NS32532's page tables, and has the CPU abort and later repeat
an instruction whose page is missing. `I MMU`, then `R`, turns that MMU on, as #AT is read
when reset ends; `I -MMU` and `R` turn it off.

`make netbsd20-dsk` in `samples/ns32016` downloads the four source sets of
[NetBSD 2.0](https://archive.netbsd.org/pub/NetBSD-archive/NetBSD-2.0/), 150 MB, applies
[`samples/ns32016/netbsd20/`](../samples/ns32016/netbsd20/), and builds the cross compiler,
NetBSD's GCC 3.3.3, with it the kernel and the programs, and the disks. It takes a C
compiler, `patch`, `bash` and Python, 2 GB of disk, no emulator and no root, and some five
minutes; the compiler stays in `netbsd20.fetch/` for the next time.
`netbsd20d0.dsk` is the root, with `/netbsd`, and `netbsd20d1.dsk` is empty, for paging.
The programs' floating point is NetBSD's software one, which runs on both boards; `FPU=1`
builds them for an NS32081 only, into disks of the same names. The kernel is the same: at
start it tries an FPU instruction, which traps on the BionicNS32016, and prints what it found.
On the soft-float disks `cc -m32081` compiles for the FPU, but not with library functions
that return a float or a double: they return it in another register.

`netbsd20.hex`, from [`samples/ns32016/netbsd20.asm`](../samples/ns32016/netbsd20.asm), is
the bootstrap: it loads `/netbsd` off bd0 with its symbols. `root` has no password and logs
in on the console. The console is the ACIA at FFFC00, and a second one, at FFFC04 on the
Teensy's third USB serial, is the network's SLIP line: at boot `/etc/rc.net` brings `sl0`
up as 10.211.0.8 and sets the clock from `pool.ntp.org`. On the host,

```sh
scripts/bionic-net.py --name of-course-it-runs.netbsd,ns32016 --address 10.211.0.8 -f 2326:ns32016:23
```

joins it to the network as [2.11BSD's](#networking-over-slip), and `telnet 127.0.0.1 2326`
logs in as `guest`, password `netbsd`. The disk has NetBSD's C compiler, its
defaults set for the board: in guest's home, `cc -o imandel imandel.c` and then
`./imandel` draws the set, and `fmandel.c` does it in floating point. `/root` has
`imandel` and `dmandel` built already, and `pt`, which tests the port's paging and traps.
Run `halt` before halting the board.

## CP/M-8000 on the Z8002

[`samples/z8002/cpm8000bios.inc`](../samples/z8002/cpm8000bios.inc) is a CP/M-8000 BIOS
for the Z8002: the console on the i8251 and four drives on the sector disk. For 1.1 it is
linked with DRI's kernel from
[cpm8k11.zip](http://www.cpm.z80.de/download/cpm8k11.zip) and the Z8002 form of its trap
glue (see [docs/arch/z8000.md](arch/z8000.md)). Kernel and BIOS go on A: as `CPM.SYS`, an
x.out file, which `cpm8002.hex`, a cold boot of 300-odd bytes, finds in A:'s directory and
loads, as DRI's CPMLDR would. `make cpm8000-dsk` in `samples/z8002` makes `cpm8002a.dsk`
with `CPM.SYS` and DRI's tools, and `cpm8002b.dsk` with `imandel.c` and `fmandel.c`.

A program is linked at 0, where the reset vector is: after a program has run, load the
cold boot again before `R`. The compiler, assembler and linker run in a split code and data
space through the debugger's split I/D device, so C programs build on the board:

```
A>ZCC -C -M1 B:IMANDEL.C
A>LD8K -W -I -O B:IMANDEL.Z8K STARTUP.O B:IMANDEL.O -LCPM
A>B:IMANDEL
```

`float` compiles to Z8070 instructions, which the BIOS hands to Zilog's floating-point
emulator, so `fmandel.c` builds the same way. DDT does not fit in the TPA.

### CP/M-8000 1.2 from source

`z8002/pcpm8002.hex`, the same cold boot, loads CP/M-8000 1.2: DRI's 1983 P-CP/M-Z8K
sources, [8k0583.zip](http://www.cpm.z80.de/download/8k0583.zip), with the Z8002 glue of
Kontron's port, compiled on the board with the same BIOS. With the Z8002's bench locked,
or the only one on USB, `make pcpm8000-dsk` boots 1.1 on a build disk, compiles there,
checks the objects against the known build, and links the kernel as A:'s `CPM.SYS`. Its
A: and B: are otherwise 1.1's.

## CP/M-8000 on the Z8001

[`samples/z8001/cpm8000bios.asm`](../samples/z8001/cpm8000bios.asm) is the BIOS for DRI's
1.1 kernel on the Z8001, as DRI shipped it for the Olivetti M20: the system runs
nonsegmented in segment 0, and each program gets a 64K segment of its own. `cpm8001.hex`,
the cold boot, loads A:'s `CPM.SYS` into segment 0 and enters it by its reset entry. `make
cpm8000-dsk` in `samples/z8001` makes its disks, the same as the Z8002's, and the C
compiler and floating-point emulator work as there. DDT loads but stops while it lists a
program.

### CP/M-8000 1.2 on the Z8001

`z8001/pcpm8001.hex` loads the 1.2 kernel built as on the Z8002, with the M20's Z8001 glue:
`make pcpm8000-dsk` in `samples/z8001`, with the Z8001's bench locked.

## NitrOS-9 on the 6809

[`samples/mc6809/nitros9/`](../samples/mc6809/nitros9/) is a NitrOS-9 Level 1 port for
the MC6809, MC6809E and HD6309 boards: the console on the ACIA at DF00, the clock on the
tick timer at DF08 and the disks on the RAM disk at DF10. The 6809 cannot wait for the SD
card, so the images live whole in the debugger's memory; written blocks reach the card
when the CPU stops, on `O sync` or at an unmount. NitrOS-9 is the NitrOS-9 Project's,
under the GNU GPL version 2, and so are the port's files; the rest of this repository
stays under its own license.

[`samples/mc6809/nitros9.asm`](../samples/mc6809/nitros9.asm) is the bootstrap, the part a
CoCo's `DOS` command plays: it reads the kernel track off D0 and runs it. The kernel track
is track 34, as NitrOS-9's `os9gen` places it, at the LSN that LSN0's sectors per track and
sides give; its 18 sectors are Krn, KrnP2, Init and Boot for E000 and REL with the
vectors for FF00. Boot then loads `OS9Boot`, the file LSN0 points at.

`make nitros9-dsk` in `samples/mc6809` fetches
[nitros9project/nitros9](https://github.com/nitros9project/nitros9), LWTOOLS and
ToolShed, and makes `nitros9d0.dsk` (/DD, with the kernel track, `OS9Boot`, `CMDS`,
BASIC09 and RunB) and `nitros9d1.dsk` (/D1, empty), single-sided disks of 128 sectors a
track. The boot runs the `startup` script, which asks for the date and time, and gives
the shell prompt; `basic09 fmandel.b09` draws the set. `halt`, the port's command, stops
the CPU at the debugger's prompt through `F$Debug`, the written blocks on the card by
then; `F$Debug` with A=255 resets the board. Both are the super user's.

`samples/hd6309` builds the same port for the HD6309 in native mode, with
`make nitros9-dsk` there. Its kernel carries `nitros9/modules/fnproc.patch`: the frame
the kernel builds to enter a signal intercept, as on Ctrl-C at the shell, takes E and F
too, as native mode's RTI pulls them.

### NitrOS-9 on the network

NitrOS-9 has no IP of its own: its network is DriveWire's virtual channels, `/N` and
`/N1`-`/N4`, on ACIA2, the second MC6850, at DF04 on the Teensy's third USB serial.
`make nitros9net-dsk` in `samples/mc6809` builds the port with them, `NET=1`, into
`nitros9netd0.dsk`, a /DD that `nitros9.s19` boots as it does `nitros9d0.dsk`, and in
`samples/hd6309` the HD6309 build in native mode; Level 2 has them in its own build, ACIA2
at FF04 of the kernel block. On the host,

```sh
scripts/bionic-net.py --name nitros9.home.arpa,nitros9 --address 10.211.0.6 --drivewire -f 2325:nitros9:23
```

joins the line to the network, as for 2.11BSD and Minix, but here the bridge is the IP
host too: `scripts/bionic_ip.py` at 10.211.0.6 answers ping and traceroute, and
`scripts/bionic_drivewire.py` makes NitrOS-9's channels its TCP connections, listeners and
UDP sockets. It serves the commands of NitrOS-9's network library, `tcp connect`, `tcp
listen`, `tcp join` and `tcp kill`, and two of its own for UDP, `udp bind` and `udp
connect`. It answers only from the board's DriveWire start, so it is attached before the
boot, and the clock takes the time from it.

The startup runs `inetd`, whose `SYS/inetd.conf` hands telnet on port 23 to `login`, where
`user1` logs in with no password; the host's port 2325 reaches it. `telnet HOST [PORT]`
reaches out, `nslookup NAME` asks the name server over UDP, and `sntp [SERVER [HOURS]]`
prints a time server's time in UTC and sets the clock to it plus HOURS, as
`sntp pool.ntp.org +9` does to JST. `telnet` and `inetd` carry patches of ours in
`nitros9/cmds`: telnet ends a line with CR LF, as RFC 854 asks and freechess.org needs,
and inetd keeps its debugging prints off the console. In `nitros9/modules`, DWInit drops
what ACIA2 held from before a reset, and `clock2_dw`'s SetTime returns no stray error, so
that `sntp` can set the clock.

## NitrOS-9 Level 2 on the MC6829

[`samples/mc6809/nitros9l2/`](../samples/mc6809/nitros9l2/) is a NitrOS-9 Level 2 port
for the 6809 boards with the debugger's eight MC6829 MMUs (`I MMU`, see
[I/O devices](debugger.md#io-devices)): 2 MB of RAM, 32 tasks, each process in its own
map. The kernel is NitrOS-9's Level 2 kernel as the Pico-Thing port builds it, 8 KB
blocks of four MC6829 pages and the kernel block in every task's top slot, with
[`kernel.patch`](../samples/mc6809/nitros9l2/kernel.patch) putting the MC6829's own code
where it touches the hardware: the access key and its window to write a task's map, the
operate key and the fuse to enter a task, and the switch to task 0 that every vector fetch
makes to enter the kernel. The console, the tick and the disks are Level 1's devices,
moved with the MMUs to FF00-FF1F of the kernel block; the RAM disk's DMA takes physical
addresses. The clock reads the time from the host over DriveWire (see
[NitrOS-9 on the network](#nitros-9-on-the-network)).

[`samples/mc6809/nitros9l2.asm`](../samples/mc6809/nitros9l2.asm) is the bootstrap. Out of
reset the MC6829s map every address to the top 2 KB of the kernel block, where it waits at
FC00: it gives the MMUs their key values, maps task 0, loads `OS9Boot`, the file LSN0
points at, so that it ends at FC00 with Krn at E800, sets the vectors to Krn's, and enters
Krn. SysGo runs the `startup` script and chains to the shell.

`make nitros9l2-dsk` in `samples/mc6809` makes `nitros9l2d0.dsk` (/DD, with `OS9Boot`,
`CMDS`, BASIC09 and RunB) and `nitros9l2d1.dsk` (/D1, empty) from the same fetch as
Level 1; `samples/hd6309` builds it for the HD6309 in native mode. `I MMU`, `R`,
`L mc6809/nitros9l2.s19`, `R` and `G` boot it; `mdir -e` lists the modules in memory,
`mmap` shows the 2 MB, `pmap` each process's map, and `basic09 fmandel.b09` draws the set.
`halt` stops at the debugger's prompt as on Level 1, its `F$Debug` installed by KrnP4.

## Unix V6 on the DCJ11

[`samples/dcj11/unix_v6.asm`](../samples/dcj11/unix_v6.asm) is the RP06 bootstrap, which
runs drive 0's first block; the disk is hp0 on the debugger's RH70 (see
[I/O devices](debugger.md#io-devices)). `make unix_v6-dsk` in `samples/dcj11` downloads
Ken Wellsch's V6 tape from
[TUHS](https://www.tuhs.org/Archive/Distributions/Research/Ken_Wellsch_v6/)
([Caldera's license](https://www.tuhs.org/Archive/Caldera-license.pdf)), builds open-simh's
PDP-11 simulator, and installs the system with the `hp` driver onto an RP06 pack under it.

`L dcj11/unix_v6.hex`, `R`, `G`, Enter, then `unix` at `@` boots single-user to `#`;
`stty -lcase` makes the console lower-case, and `I DL11 177` drops the parity bit the
console sends. In `/usr/mandel`, `as fmandel.s` and `cc -f dmandel.c` each build an
`a.out` that draws the set.

## Unix V7 on the DCJ11

[`samples/dcj11/unix_v7.asm`](../samples/dcj11/unix_v7.asm) is the same bootstrap for V7,
which takes the DCJ11 for an 11/70 with a separate I/D kernel. `make unix_v7-dsk`
downloads Keith Bostic's V7 tape from
[TUHS](https://www.tuhs.org/Archive/Distributions/Research/Keith_Bostic_v7/) and installs
it under the simulator, with the `hp` driver, a kernel that uses all of the board's
4 MB, and an empty root password.

`L dcj11/unix_v7.hex`, `R`, `G`, then `boot` and `hp(0,0)unix` at `: ` boots single-user
to `#`; `^D` goes to `login:`, where `root` has no password. In `/usr/mandel`,
`f77 dmandel.f` builds an `a.out` that draws the set.

## 2.11BSD on the DCJ11

[`samples/dcj11/bsd211.asm`](../samples/dcj11/bsd211.asm) is the bootstrap for 2.11BSD,
whose `xp` driver takes the RH70 for 22-bit addressing. `make bsd211-dsk` downloads the
2.11BSD PL500 tape from
[TUHS](https://www.tuhs.org/Archive/Distributions/UCB/2BSD/2.11BSD/Patches/) and installs
it under the simulator, with the BIONIC kernel: GENERIC without the drivers the board has
no device for, with TCP/IP on the network below.

`L dcj11/bsd211.hex`, `R`, `I DL11 177`, `G`, then Enter at `: ` boots single-user to `#`;
`^D` goes to `login:`, where `root` has no password and `wnj`, Bill Joy's login at
Berkeley, whose shell is his csh, has the password `berkeley`. `halt` syncs the disks and
stops at the debugger's prompt. In `/usr/root`, `cc -O -o dmandel dmandel.c; time
./dmandel` draws the set; 2.11BSD's `cc` computes floating point in double precision.
`imandel.c` draws it in 16-bit integers, as on the other systems.

### Networking over SLIP

The board's second DL11, at 176500 with vectors 300 and 304, is carried on the Teensy's
third USB serial, and 2.11BSD is on the network over it: BIONIC has TCP/IP, a SLIP line
and ptys, and `/etc/dtab` lists the line as `/dev/ttyl1`. In multi-user `/etc/netstart`
brings `sl0` up as 10.211.0.2 (`live-free-or-die.unix`, `pdp11`), with 10.211.0.1 as its
default route and the bridge, 10.211.0.3, as its name server, and `/etc/rc` sets the
clock, which the board lacks, from `pool.ntp.org`, in JST. On the host, Linux or macOS,

```sh
scripts/bionic-net.py --name live-free-or-die.unix,pdp11 --address 10.211.0.2 -f 2323:pdp11:23
```

joins the line to the network through [libslirp](https://gitlab.freedesktop.org/slirp/libslirp)
(`apt install libslirp0`, `brew install libslirp`), QEMU's user-mode NAT: no root, no
interface on the host, no firewall rules; started before `^D`, it lets the boot set the
clock, where without it the boot waits some four minutes for ntp and sendmail before
`login:`. 2.11BSD then pings, looks up names and telnets out, and `telnet 127.0.0.1 2323`
on the host reaches its telnetd (other `-f HOSTPORT:GUEST:GUESTPORT` forward other ports;
`/etc/hosts.allow` lets in the bridge's network alone). Behind the NAT the PDP-11 has
no route from the host, so the host's own `ping` and `traceroute` cannot reach it;
`scripts/bionic-net.py --ping pdp11` and `--traceroute pdp11` have the running bridge
send the probes on the line and print what 2.11BSD answers. The DL11 takes a character from the
USB only once 2.11BSD has read the last, so the link loses nothing however fast the host
sends.
