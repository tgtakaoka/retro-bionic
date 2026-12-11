ASM=asm

.PHONY: clean distclean fpal cpm86 cpm86-dsk msdos200 msdos200-dsk msdos211 msdos211-dsk \
	minix2 minix2-dsk e8087

# The samples, CP/M-86's cold boot and BIOS and the PC BIOS with
# MS-DOS's boot sector, MBR and IO.SYS half; the systems and their disks
# are `make cpm86`, `make msdos200`, `make msdos211` and `make minix2`;
# the 8087 samples on Intel's emulator are `make e8087`.
all: echo.hex echoir.hex echoitr.hex arith.hex mandelbrot.hex \
	mandelbrot_i80186.hex fmandel_z8fp.hex z8fp.hex fmandel_ffp.hex \
	ffp.hex cpm86.hex \
	cpm86bios.hex rombios.hex msdosboot.hex mbr.hex msdosbio.hex

%.hex:	%.asm
	$(ASM) -l $*.lst -o $@ $<

# `make <system>-dsk` makes a system's files, and `make -C .. sync-sd
# CARD=<card> DISKS=1` puts them in i8086/ on an SD card.

# CP/M-86's cold boot and BIOS are in segment F000H (an extended linear
# address record).
cpm86.hex cpm86bios.hex: %.hex: %.asm
	$(ASM) -l $*.lst -o $@.tmp $<
	(echo ':02000004000FEB'; cat $@.tmp) > $@
	rm -f $@.tmp

# CP/M-86 for L cpm86.hex, the cold boot, which loads CPM.SYS from A:,
# an 8 MB hd8 of the files in $(CPM86)/a/: CCP and BDOS from DRI's
# CP/M-86 1.1 CPM.SYS with cpm86bios.hex. DRI's files are downloaded
# once into $(CPM86)/ by cpm86-fetch.py; `make cpm86` fetches them and
# makes the system and its disks.
CPM86 ?= cpm86.fetch
FETCH = ../../debugger/i8086/tools/cpm86-fetch.py
$(CPM86)/.fetched: $(FETCH)
	$(FETCH) $(CPM86)

cpm86: cpm86.hex cpm86a.dsk cpm86b.dsk

cpm86-dsk: cpm86

$(CPM86)/sys/CPM.SYS: cpm86bios.hex $(CPM86)/.fetched
	mkdir -p $(CPM86)/sys
	../../scripts/cpm-disk.py cpm86 $(CPM86)/CPM.SYS cpm86bios.hex $@

# A:'s user 0 holds Digital Research's system and BASICs; user 1 DRI's C
# and LINK86, which CBASIC shares; user 2 Aztec C86, whose headers share
# names with DRI C's. Files that go on CP/M-86's disks are in cpm86/.
cpm86a.dsk: $(CPM86)/sys/CPM.SYS $(wildcard $(CPM86)/a/*) \
	    $(wildcard $(CPM86)/a1/*) $(wildcard $(CPM86)/a2/*)
	../../scripts/cpm-disk.py make $@ --format hd8 $(CPM86)/sys/CPM.SYS \
	    $(CPM86)/a/*
	../../scripts/cpm-disk.py put $@ --user 1 $(CPM86)/a1/* \
	    $(CPM86)/a/LINK86.CMD
	../../scripts/cpm-disk.py put $@ --user 2 $(CPM86)/a2/*

# B:, an 8 MB hd8, holds each program in the user of what builds it:
# in user 0 fmandel.bas for CBASIC, the 8080's fmandel.bas as fmandel.pb
# for DRI's Personal BASIC, and fmandel.a86 with 8087.LIB for ASM86; in
# user 1 fmandel.c and imandel.c for DRI's C, imandel.c including
# ../arith/imandel.c as imandel.inc, adding the stdio.h DRI's putchar
# needs; in user 2 fmandel.c for Aztec C with its 8087 library.
CPM86B = cpm86/fmandel.bas fmandel.pb cpm86/fmandel.a86
CPM86B1 = cpm86/fmandel.c cpm86/imandel.c imandel.inc
cpm86b.dsk: $(CPM86B) $(CPM86B1) $(CPM86)/.fetched $(wildcard $(CPM86)/b/*)
	../../scripts/cpm-disk.py make $@ --format hd8 $(CPM86B) $(CPM86)/b/*
	../../scripts/cpm-disk.py put $@ --user 1 $(CPM86B1)
	../../scripts/cpm-disk.py put $@ --user 2 cpm86/fmandel.c

fmandel.pb: ../i8080/cpm80/fmandel.bas
	cp $< $@

imandel.inc: ../arith/imandel.c
	cp $< $@

# The PC BIOS's segment is F000H (an extended linear address record).
rombios.hex: rombios.asm
	$(ASM) -l rombios.lst -o $@.tmp $<
	(echo ':02000004000FEB'; cat $@.tmp) > $@
	rm -f $@.tmp

# MS-DOS 2.0 for L msdos200.hex: the PC BIOS, under the name whose disks
# L mounts: msdos200a.dsk, a 360K boot floppy, as A:, msdos200b.dsk as
# B:, and msdos200c.dsk, the 32 MB hard disk, as C:. Microsoft's files
# are downloaded once into $(MSDOS)/ by msdos-fetch.py; `make msdos200`
# fetches them and makes the disks.
MSDOS ?= msdos.fetch
MSDOS_FETCH = ../../debugger/i8086/tools/msdos-fetch.py
LINK = ../../scripts/omf-link.py
DISK = ../../scripts/msdos-disk.py
$(MSDOS)/.fetched: $(MSDOS_FETCH)
	$(MSDOS_FETCH) $(MSDOS)

msdos200: msdos200.hex msdos200a.dsk msdos200b.dsk msdos200c.dsk

msdos200-dsk: msdos200

msdos200.hex: rombios.hex
	cp $< $@

# IO.SYS: msdosbio.asm, with SYSINIT's variables from the objects it is
# linked with, at 0070:0000; RE_INIT is its offset 3. sysinit.inc is
# kept in the repository and remade only once Microsoft's files are
# fetched, so `make all` downloads nothing.
sysinit.inc: $(if $(wildcard $(MSDOS)/.fetched),$(MSDOS)/.fetched $(LINK))
	$(LINK) inc $(MSDOS)/SYSINIT.OBJ > $@.tmp
	mv $@.tmp $@

msdosbio.hex: sysinit.inc

io.sys: msdosbio.hex $(MSDOS)/.fetched $(LINK)
	$(LINK) link -o $@ --base 0x70 --bin msdosbio.hex --define RE_INIT=3 \
	    $(MSDOS)/SYSINIT.OBJ $(MSDOS)/SYSIMES.OBJ

# A:, the boot floppy: the system, COMMAND.COM and the small utilities.
MSDOS_A = CHKDSK.COM DEBUG.COM EDLIN.COM MORE.COM SORT.EXE FIND.EXE
msdos200a.dsk: msdosboot.hex io.sys $(MSDOS)/.fetched $(DISK)
	$(DISK) make $@ --format fd360 --boot msdosboot.hex \
	    --system io.sys $(MSDOS)/MSDOS.SYS $(MSDOS)/COMMAND.COM \
	    $(addprefix $(MSDOS)/bin/,$(MSDOS_A))

# B:, a formatted blank floppy; made only when missing so a disk in use
# is kept.
msdos200b.dsk:
	$(DISK) make $@ --format fd360

# C:, the hard disk: the MBR, the system and every utility; IO.SYS
# boots from it when A: is not mounted.
msdos200c.dsk: msdosboot.hex mbr.hex io.sys $(MSDOS)/.fetched $(DISK)
	$(DISK) make $@ --format hd32 --boot msdosboot.hex --mbr mbr.hex \
	    --system io.sys $(MSDOS)/MSDOS.SYS $(MSDOS)/COMMAND.COM \
	    $(wildcard $(MSDOS)/bin/*)

# MS-DOS 2.11, assembled from source on the board, for L msdos211.hex:
# its disks are msdos211a.dsk, a 360K boot floppy, and msdos211c.dsk,
# the hard disk, with 2.11's IO.SYS, MSDOS.SYS, COMMAND.COM and
# utilities; C: also has MASM 5.10 and LINK 3.65, which BUILD ran, and
# 2.0's CREF. bld211c.dsk is the disk the board builds on, which
# boots MS-DOS 2.0, and the build mounts it alone. With the bench
# locked, or the only one on USB, and the card's msdos200a.dsk and
# msdos200c.dsk in place (`make msdos200-dsk`, `sync-sd`),
#     make msdos211
# runs msdos-build.py's bench when $(MSDOS211)/ lacks the objects: it
# assembles there, half an hour on the P80C86, and puts the results in
# $(MSDOS211)/, then makes the system and its disks. bld200c.dsk and
# `bench 2.00` rebuild the 2.0 kernel and check it is the release's.
MSDOS211 ?= msdos211.built
MSDOS_BUILD = ../../debugger/i8086/tools/msdos-build.py
$(MSDOS)/.fetched-source: $(MSDOS_FETCH)
	$(MSDOS_FETCH) --source $(MSDOS)

msdos211: msdos211.hex msdos211a.dsk msdos211b.dsk msdos211c.dsk

msdos211-dsk: msdos211

bld211/.tree bld200/.tree: $(MSDOS)/.fetched-source $(MSDOS)/.fetched \
	    $(MSDOS_BUILD)
	$(MSDOS_BUILD) tree $(patsubst bld2%,2.%,$(@D)) $(MSDOS) $(@D)

bld211.hex bld200.hex: rombios.hex
	cp $< $@

bld211c.dsk bld200c.dsk: %c.dsk: %/.tree msdosboot.hex mbr.hex io.sys $(DISK)
	$(DISK) make $@ --format hd32 --boot msdosboot.hex --mbr mbr.hex \
	    --system io.sys $(MSDOS)/MSDOS.SYS $(MSDOS)/COMMAND.COM $*/*

msdos211.hex: rombios.hex
	cp $< $@

# The board's build, which marks $(MSDOS211)/ done once its objects
# are the known build.
$(MSDOS211)/.built: bld211c.dsk | bld211.hex
	$(MSDOS_BUILD) bench 2.11 $(MSDOS211)
$(MSDOS211)/SYSINIT.OBJ $(MSDOS211)/SYSIMES.OBJ $(MSDOS211)/MSDOS.SYS \
	$(MSDOS211)/COMMAND.COM: $(MSDOS211)/.built

# The same msdosbio.hex: 2.11's SYSINIT keeps 2.0's variables where
# sysinit.inc has them, which --check makes sure of.
$(MSDOS211)/IO.SYS: msdosbio.hex $(MSDOS211)/SYSINIT.OBJ \
	    $(MSDOS211)/SYSIMES.OBJ $(LINK)
	$(LINK) link -o $@ --base 0x70 --bin msdosbio.hex --define RE_INIT=3 \
	    --check sysinit.inc $(MSDOS211)/SYSINIT.OBJ $(MSDOS211)/SYSIMES.OBJ

MSDOS211_SYSTEM = --system $(MSDOS211)/IO.SYS $(MSDOS211)/MSDOS.SYS \
	$(MSDOS211)/COMMAND.COM
msdos211a.dsk: msdosboot.hex $(MSDOS211)/IO.SYS $(MSDOS211)/MSDOS.SYS \
	    $(MSDOS211)/COMMAND.COM $(DISK)
	$(DISK) make $@ --format fd360 --boot msdosboot.hex \
	    $(MSDOS211_SYSTEM) $(addprefix $(MSDOS211)/bin/,$(MSDOS_A))

# C: also has Microsoft C 5.10 from the 4.0 tree, its small model, as
# its setup lays it out: the compiler in \MSC\BIN, the headers in
# \MSC\INCLUDE and the libraries in \MSC\LIB. After MSC.BAT,
# `CL FMANDEL.C` on B: builds a FMANDEL.EXE whose floating point takes
# an 8087 when there is one. The compiler needs more than the 8 files DOS
# opens without CONFIG.SYS. msc211/ also holds B:'s copies of
# msdos211/'s fmandel.c and imandel.c, which includes ../arith/imandel.c
# as IMANDEL.INC.
MSC = $(MSDOS)/src/msc
msc211/.made: msdos211/fmandel.c msdos211/imandel.c ../arith/imandel.c
	mkdir -p msc211
	sed 's/\r$$//; s/$$/\r/' msdos211/fmandel.c > msc211/FMANDEL.C
	sed 's/\r$$//; s/$$/\r/' msdos211/imandel.c > msc211/IMANDEL.C
	sed 's/\r$$//; s/$$/\r/' ../arith/imandel.c > msc211/IMANDEL.INC
	printf 'SET PATH=C:\\;C:\\MSC\\BIN\r\nSET INCLUDE=C:\\MSC\\INCLUDE\r\n' \
	    > msc211/MSC.BAT
	printf 'SET LIB=C:\\MSC\\LIB\r\nSET TMP=C:\\\r\n' >> msc211/MSC.BAT
	printf 'FILES=20\r\nBUFFERS=20\r\n' > msc211/CONFIG.SYS
	touch $@

msdos211c.dsk: msdosboot.hex mbr.hex $(MSDOS211)/IO.SYS $(MSDOS211)/MSDOS.SYS \
	    $(MSDOS211)/COMMAND.COM $(MSDOS)/.fetched-source msc211/.made $(DISK)
	$(DISK) make $@ --format hd32 --boot msdosboot.hex --mbr mbr.hex \
	    $(MSDOS211_SYSTEM) $(MSDOS211)/bin/* \
	    $(MSDOS)/src/tools/MASM.EXE $(MSDOS)/src/tools/LINK.EXE \
	    $(MSDOS)/bin/CREF.EXE msc211/MSC.BAT msc211/CONFIG.SYS \
	    --into MSC/BIN $(MSC)/*.EXE $(MSC)/*.ERR \
	    --into MSC/INCLUDE $(MSC)/*.H --into MSC/LIB $(MSC)/*.LIB

# B:, a user floppy with fmandel.c and imandel.c; with no A:, DOS boots
# from C:. Made only when missing so a disk in use is kept.
msdos211b.dsk: | msc211/.made
	$(DISK) make $@ --format fd360 msc211/FMANDEL.C msc211/IMANDEL.C \
	    msc211/IMANDEL.INC

# Minix 2.0.4 for U minix2.hex, the PC BIOS, with O C: minix2c.dsk, the
# 32 MB hard disk, and O D: minix2d.dsk. C: boots as a PC's does: the
# BIOS reads Minix's masterboot, which reads the root partition's boot
# block, which loads the boot monitor /boot, which loads /minix; root is
# partition 0, /usr partition 1. D:, a user disk with imandel.c, is made
# only when missing so a disk in use is kept. The distribution and the
# runner's Python are downloaded once into $(MINIX2)/ by minix2-fetch.py;
# minix2-build.py builds the kernel with the board's console and timer
# (minix2/) with Minix's own compiler on the host, under minix2-run.py.
MINIX2 ?= minix2.fetch
MINIX2_FETCH = ../../debugger/i8086/tools/minix2-fetch.py
MINIX2_BUILD = ../../debugger/i8086/tools/minix2-build.py
MINIX2_TOOLS = $(MINIX2_BUILD) ../../debugger/i8086/tools/minix2-run.py \
	../../debugger/i8086/tools/minix2-disk.py
$(MINIX2)/.fetched: $(MINIX2_FETCH)
	$(MINIX2_FETCH) $(MINIX2)

minix2: minix2.hex minix2c.dsk minix2d.dsk

minix2-dsk: minix2

minix2.hex: rombios.hex
	cp $< $@

# imandel.c as Unix text, with the stdio.h ACK's putchar needs, and
# main() returning 0, so that Minix's sh does not prompt * for a failed
# command.
minix2d/imandel.c: ../arith/imandel.c
	mkdir -p minix2d
	(echo '#include <stdio.h>'; \
	    sed -e 's/\r$$//' -e '$$s/^}$$/\treturn 0;\n}/' $<) > $@

minix2c.dsk: $(MINIX2)/.fetched $(wildcard minix2/*) $(MINIX2_TOOLS)
	$(MINIX2_BUILD) system $(MINIX2) minix2 $(MINIX2)/work .

minix2d.dsk: | minix2d/imandel.c
	$(MINIX2_BUILD) user minix2d .

# fmandel_e8087 runs ../i8087's fmandel on an 8086 with no 8087, on
# Intel's 8087 emulator E8087, Intel's copyright, so neither it nor
# what is built from it is in the repository. `make e8087` fetches it
# once into $(E8087)/ and makes e8087.hex, the emulator located at
# 4000H, which the cast loads from the SD card, and fmandel_e8087.hex,
# whose FWAITs and escapes e8087-fixup.py makes INTs to it.
E8087 ?= e8087.fetch
E8087_FETCH = ../../debugger/i8086/tools/e8087-fetch.py
E8087_FIXUP = ../../scripts/e8087-fixup.py

e8087: e8087.hex fmandel_e8087.hex

$(E8087)/.fetched: $(E8087_FETCH)
	$(E8087_FETCH) $(E8087)

e8087.hex e8087.inc &: $(E8087)/.fetched $(LINK)
	$(LINK) locate -o e8087.hex --inc e8087.inc --base 0x400 $(E8087)/e8087

%_e8087.hex: %_e8087.asm e8087.inc $(E8087_FIXUP)
	$(ASM) -l $*_e8087.lst -o $@ $<
	$(E8087_FIXUP) $*_e8087.lst $@

# fmandel_fpal calls Intel's Floating-Point Arithmetic Library, which
# conv86.py translates to the 8086 from the 8080 fpal.inc that
# ../i8080's `make fpal.inc` makes from the FPAL.LIB it downloads. FPAL
# is Intel's copyright, so neither it nor what is built from it is in
# the repository. `make fpal` makes fpal.hex, FPAL at 4000H, which the
# cast loads from the SD card, and fmandel_fpal.hex, the program
# calling it with the reset vector, the part of the image below 4000H.
CONV86 = ../../scripts/conv86.py

fpal: fmandel_fpal.hex fpal.hex

../i8080/fpal.inc:
	$(MAKE) -C ../i8080 fpal.inc

fpal_i8086.inc: ../i8080/fpal.inc $(CONV86)
	$(CONV86) --asm $(ASM) --org 4000H --even $< $@

# The image's records after its extended address, the reset vector,
# stay with the program.
fmandel_fpal.hex fpal.hex &: fmandel_fpal.asm fpal_i8086.inc
	$(ASM) -l fmandel_fpal.lst -o fmandel_fpal.all fmandel_fpal.asm
	awk '{ t = substr($$0, 8, 2) } t == "04" { x = 1 } \
	    t != "00" || x || substr($$0, 4, 4) < "4000"' \
	    fmandel_fpal.all > fmandel_fpal.hex
	awk '{ t = substr($$0, 8, 2) } t == "04" { x = 1 } \
	    t != "00" || (!x && substr($$0, 4, 4) >= "4000")' \
	    fmandel_fpal.all > fpal.hex
	rm -f fmandel_fpal.all

clean:
	-rm -f *.lst *.hex fmandel.pb imandel.inc io.sys

# What is not in the repository: the systems, the disks, the build
# trees, Microsoft's and DRI's files the fetches downloaded and what the
# board built.
distclean:
	-rm -f msdos200.hex msdos211.hex bld211.hex bld200.hex minix2.hex \
	    *.dsk fmandel.pb imandel.inc io.sys e8087.hex e8087.inc \
	    *_e8087.lst *_e8087.hex fpal_i8086.inc fpal.hex \
	    fmandel_fpal.hex fmandel_fpal.lst fmandel_fpal.all
	-rm -rf bld211 bld200 msc211 minix2d $(CPM86) $(MSDOS) $(MSDOS211) \
	    $(MINIX2) $(E8087)

include ../deps.mk
