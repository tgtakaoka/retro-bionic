# Operating systems

With disk images on the Teensy's SD card, a board boots a real operating system that its CPU
ran in its day. You can use its commands, write a program, compile it there and run it.

The systems aren't in this repository. `make` downloads each one from an archive, and adds
what our boards need, mostly drivers for the console and the disk. The links under
**How to run it** go to the samples directory for the CPU, which has the steps and what to do
once the system is up.

<table>
<thead>
<tr><th>System</th><th>What it is</th><th>How to run it</th><th>Demo</th></tr>
</thead>
<tbody>
<tr><td rowspan="8"><a href="https://en.wikipedia.org/wiki/CP/M">CP/M 2.2</a></td><td rowspan="8">The standard system of 8-bit computers around 1980</td><td rowspan="2"><a href="../samples/i8080/README.md#cpm-22"><code>i8080</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8080/cpm80.cast">8080</a></td></tr>
<tr><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8080/cpm80_p8085.cast">8085</a></td></tr>
<tr><td rowspan="2"><a href="../samples/z80/README.md#cpm-22"><code>z80</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z80/cpm80.cast">Z80</a></td></tr>
<tr><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z80/cpm80_kl5c80.cast">KL5C80A12</a></td></tr>
<tr><td rowspan="2"><a href="../samples/z180/README.md#cpm-22"><code>z180</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z180/cpm80.cast">Z180</a></td></tr>
<tr><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z280/cpm80.cast">Z280</a></td></tr>
<tr><td><a href="../samples/z380/README.md#cpm-22"><code>z380</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z380/cpm80.cast">Z380</a></td></tr>
<tr><td><a href="../samples/v30/README.md#cpm-22"><code>v30</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/v30/cpm80.cast">V30</a></td></tr>
<tr><td rowspan="2"><a href="https://en.wikipedia.org/wiki/CP/M-86">CP/M-86 1.1</a></td><td rowspan="2">CP/M for the 8086</td><td rowspan="2"><a href="../samples/i8086/README.md#cpm-86-11"><code>i8086</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/cpm86_80c86_8087.cast">80C86 and 8087</a></td></tr>
<tr><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/cpm86_80c88.cast">80C88</a></td></tr>
<tr><td rowspan="2"><a href="https://en.wikipedia.org/wiki/CP/M-68K">CP/M-68K 1.3</a></td><td rowspan="2">CP/M for the 68000</td><td rowspan="2"><a href="../samples/mc68000/README.md#cpm-68k-13"><code>mc68000</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc68000/cpm68k_mc68000p.cast">MC68000</a></td></tr>
<tr><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc68000/cpm68k_mc68010p.cast">MC68010</a></td></tr>
<tr><td rowspan="2"><a href="https://en.wikipedia.org/wiki/CP/M-8000">CP/M-8000 1.1</a></td><td rowspan="2">CP/M for the Z8000</td><td><a href="../samples/z8002/README.md#cpm-8000-11"><code>z8002</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z8002/cpm8000.cast">Z8002</a></td></tr>
<tr><td><a href="../samples/z8001/README.md#cpm-8000"><code>z8001</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z8001/cpm8000.cast">Z8001</a></td></tr>
<tr><td rowspan="2"><a href="http://www.cpm.z80.de/source.html">CP/M-8000 1.2</a></td><td rowspan="2">The next version, compiled from its sources on the board</td><td><a href="../samples/z8002/README.md#cpm-8000-12"><code>z8002</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z8002/pcpm8000.cast">Z8002</a></td></tr>
<tr><td><a href="../samples/z8001/README.md#cpm-8000"><code>z8001</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z8001/pcpm8000.cast">Z8001</a></td></tr>
<tr><td rowspan="2"><a href="https://github.com/microsoft/MS-DOS">MS-DOS 2.0</a></td><td rowspan="2">Microsoft's system for the IBM PC</td><td rowspan="2"><a href="../samples/i8086/README.md#ms-dos-20"><code>i8086</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/msdos200_80c86.cast">80C86</a></td></tr>
<tr><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/msdos200_80c88.cast">80C88</a></td></tr>
<tr><td rowspan="2"><a href="https://www.seasip.info/DOS/">MS-DOS 2.11</a></td><td rowspan="2">The next version, assembled from its sources on the board</td><td rowspan="2"><a href="../samples/i8086/README.md#ms-dos-211"><code>i8086</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/msdos211_80c86_8087.cast">80C86 and 8087</a></td></tr>
<tr><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/msdos211_80c88.cast">80C88</a></td></tr>
<tr><td><a href="https://en.wikipedia.org/wiki/Minix">Minix 2.0.4</a></td><td>Andrew Tanenbaum's small Unix, written to teach operating systems</td><td><a href="../samples/i8086/README.md#minix-204"><code>i8086</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/minix2_80c86.cast">80C86</a></td></tr>
<tr><td rowspan="3"><a href="https://en.wikipedia.org/wiki/Minix">Minix 1.5</a></td><td rowspan="3">An earlier Minix, from the Atari ST</td><td rowspan="3"><a href="../samples/mc68000/README.md#minix-15"><code>mc68000</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc68000/minix15_mc68000p.cast">MC68000</a></td></tr>
<tr><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc68000/minix15_mc68010p.cast">MC68010</a></td></tr>
<tr><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc68000/minix15_build_mc68000p.cast">Building it</a></td></tr>
<tr><td rowspan="2"><a href="https://github.com/nitros9project/nitros9">NitrOS-9 Level 1</a></td><td rowspan="2">A multitasking system, descended from Microware's OS-9</td><td><a href="../samples/mc6809/README.md#nitros-9-level-1"><code>mc6809</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc6809/nitros9_mc6809.cast">MC6809</a></td></tr>
<tr><td><a href="../samples/hd6309/README.md#nitros-9"><code>hd6309</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/hd6309/nitros9_hd6309.cast">HD6309</a></td></tr>
<tr><td><a href="https://github.com/nitros9project/nitros9">NitrOS-9 Level 2</a></td><td>The same with 2 MB of memory</td><td><a href="../samples/mc6809/README.md#nitros-9-level-2"><code>mc6809</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc6809/nitros9l2_mc6809.cast">MC6809</a></td></tr>
<tr><td><a href="https://en.wikipedia.org/wiki/Version_6_Unix">Unix V6</a></td><td>Bell Labs' sixth edition, of 1975</td><td><a href="../samples/dcj11/README.md#unix-v6"><code>dcj11</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/dcj11/unix_v6.cast">DCJ11</a></td></tr>
<tr><td><a href="https://en.wikipedia.org/wiki/Version_7_Unix">Unix V7</a></td><td>The seventh edition of 1979, the ancestor of most later ones</td><td><a href="../samples/dcj11/README.md#unix-v7"><code>dcj11</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/dcj11/unix_v7.cast">DCJ11</a></td></tr>
<tr><td rowspan="2"><a href="https://www.tuhs.org/Archive/Distributions/UCB/2BSD/2.11BSD/">2.11BSD</a></td><td rowspan="2">Berkeley's Unix for the PDP-11, with TCP/IP</td><td rowspan="2"><a href="../samples/dcj11/README.md#211bsd"><code>dcj11</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/dcj11/bsd211.cast">DCJ11</a></td></tr>
<tr><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/dcj11/bsd211_build.cast">Building it</a></td></tr>
<tr><td rowspan="2"><a href="https://www.netbsd.org/">NetBSD 2.0</a></td><td rowspan="2">A modern Unix of 2004, ported here to the NS32016</td><td rowspan="2"><a href="../samples/ns32016/README.md#netbsd-20"><code>ns32016</code></a></td><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/ns32016/netbsd20_ns32016.cast">NS32016</a></td></tr>
<tr><td><a href="https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/ns32016/netbsd20_ns32081.cast">NS32016 and NS32081</a></td></tr>
</tbody>
</table>

2.11BSD, Minix 2.0.4, NitrOS-9 and NetBSD can also use the [network](networking.md).

The CP/M family comes from [The Unofficial CP/M Web Site](http://www.cpm.z80.de/)
([license](http://www.cpm.z80.de/license.html)), and the Bell Labs and Berkeley systems from
[The Unix Heritage Society](https://www.tuhs.org/)
([license](https://www.tuhs.org/Archive/Caldera-license.pdf)).
