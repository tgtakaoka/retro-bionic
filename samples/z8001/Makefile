ASM=asm

.PHONY: clean distclean cpm8000 pcpm8000 cpm8000-dsk pcpm8000-dsk \
	pcpm8000-build fmandel_z8070

# The samples, and CP/M-8000's BIOSes and cold boots; the systems and
# their disks are `make cpm8000` and `make pcpm8000`.
all: echo.hex echoir.hex echoitr.hex arith.hex mandelbrot.hex \
	echo_nonseg.hex echoir_nonseg.hex echoitr_nonseg.hex arith_nonseg.hex \
	mandelbrot_nonseg.hex cpm8000.lst cpm8000bios.hex pcpm8000bios.hex \
	fmandel_z8070.hex z8070_fpe.ihx cpm8001.hex pcpm8001.hex fmandel_ffp.hex \
	ffp.hex arith_ffp.hex

%.hex:	%.asm
	$(ASM) -l $*.lst -o $@ $<

# CP/M-8000 1.1 for cpm8001.hex, the cold boot, which loads CPM.SYS off
# A:: DRI's CCP and BDOS, CPMSYS.REL with what it needs from LIBCPM.A,
# linked at SYSTEM of cpm8000.inc by xout-link.py as DRI shipped it for
# the Olivetti M20, a Z8001, and cpm8000bios.hex, as an x.out from the
# PSA. cpm8000-fetch.py downloads DRI's files into $(CPM8000)/, once,
# from http://www.cpm.z80.de/. `make cpm8000` makes the system and its
# disks.
CPM8000 ?= cpm8000.fetch

cpm8000: cpm8001.hex cpm8001a.dsk cpm8001b.dsk

# `make cpm8000-dsk` makes them, and `make -C .. sync-sd
# CARD=<card> DISKS=1` puts them in z8001/ on an SD card.
cpm8000-dsk: cpm8000

FETCH = ../../debugger/z8000/tools/cpm8000-fetch.py
LINK = ../../debugger/z8000/tools/xout-link.py
# The kernel and Zilog's Z8070 emulator, which takes the extended
# instruction trap.
KERNEL = $(CPM8000)/CPMSYS.REL $(CPM8000)/FPE.O $(CPM8000)/LIBCPM.A
# What the BIOS defines for the kernel and the emulator.
PROVIDES = $(addprefix --provide ,_bios _bdos _map_adr _mem_cpy _xfer _sysseg \
	gettext getmem putmem stareg staevnt stafcw stapcsg)

$(CPM8000)/.fetched: $(FETCH)
	$(FETCH) $(CPM8000)

# The layout's constants as a listing, for the link to read SYSTEM.
cpm8000.lst: cpm8000.inc z8001.inc
	$(ASM) -l $@ -o /dev/null cpm8000.inc

# The kernel's symbols, which the BIOS includes, remade only once DRI's
# files are fetched, so `make all` downloads nothing.
cpm8000sys.inc: $(if $(wildcard $(CPM8000)/.fetched),cpm8000.lst $(CPM8000)/.fetched $(LINK))
	$(LINK) --symbols cpm8000.lst --org SYSTEM $(PROVIDES) --export fp_epu \
	    --map $@ $(KERNEL)
cpm8000bios.hex: cpm8000sys.inc

# The link checks the BIOS listing's copy of every kernel symbol against
# the layout.
SYS11 = $(CPM8000)/sys/cpm.sys
$(SYS11): cpm8000bios.hex cpm8000.lst $(CPM8000)/.fetched $(LINK)
	mkdir -p $(@D)
	$(LINK) --symbols cpm8000.lst --symbols cpm8000bios.lst --org SYSTEM \
	    --overlay cpm8000bios.hex --xout PSA -o $@ $(KERNEL)

# A: holds CPM.SYS and DRI's tools, the files in $(CPM8000)/a/; B: is
# the user disk, with samples/z8002/cpm8000's imandel.c and fmandel.c,
# which include ../arith/imandel.c and fmandel.c as imandel.inc and
# fmandel.inc. Both are 8 MB hd8 disks.
cpm8001a.dsk: $(CPM8000)/.fetched $(SYS11)
	../../scripts/cpm-disk.py make $@ --format hd8 $(SYS11) $(CPM8000)/a/*

CPM8000B = ../z8002/cpm8000/imandel.c imandel.inc ../z8002/cpm8000/fmandel.c \
	fmandel.inc
cpm8001b.dsk: $(CPM8000B)
	../../scripts/cpm-disk.py make $@ --format hd8 $(CPM8000B)

imandel.inc fmandel.inc: %.inc: ../arith/%.c
	cp $< $@

# CP/M-8000 1.2 for pcpm8001.hex, the same cold boot: the CCP and BDOS
# of P-CP/M-Z8K's sources with the M20's Z8001 glue, compiled on the
# board by DRI's compiler, linked at SYSTEM with the same BIOS as 1.1's,
# as A:'s CPM.SYS. bld8001a.dsk is the disk the board builds on, with
# 1.1's CPM.SYS, which bld8001.hex, the cold boot again, loads. With the
# Z8001's bench locked, or the only one on USB, `make pcpm8000`, when
# $(CPM8012)/ has no build yet, runs pcpm8000-build.py's bench, which
# compiles there, in a few minutes, and puts the objects in $(CPM8012)/,
# then links the kernel; `make pcpm8000-build` does only the board's
# part. pcpm8001a.dsk and pcpm8001b.dsk are 1.1's A:, with 1.2's
# CPM.SYS, and B:.
CPM8012 ?= pcpm8000.built

pcpm8000: pcpm8001.hex pcpm8001a.dsk pcpm8001b.dsk

pcpm8000-dsk: pcpm8000

BUILD8000 = ../../debugger/z8000/tools/pcpm8000-build.py
KERNEL12 = $(addprefix $(CPM8012)/,$(addsuffix .o,ccpif ccp go bdosif \
	exceptn bdosmain bdosmisc bdosrw conbdos dskutil fileio iosys pgmld)) \
	$(CPM8000)/FPE.O $(CPM8000)/LIBCPM.A

$(CPM8000)/.fetched-source: $(FETCH)
	$(FETCH) --source $(CPM8000)

bld8001/.tree: $(CPM8000)/.fetched-source $(CPM8000)/.fetched $(BUILD8000)
	$(BUILD8000) tree Z8001 $(CPM8000) $(@D)

bld8001.hex: cpm8001.hex
	cp $< $@

bld8001a.dsk: bld8001/.tree | $(SYS11)
	../../scripts/cpm-disk.py make $@ --format hd8 $(SYS11) bld8001/*

# The board's build, marked done once its objects are the known build;
# the 1.1 system only hosts it, and a removed build disk is not remade
# just for it, nor remade for a new 1.1 CPM.SYS.
.SECONDARY: bld8001/.tree bld8001a.dsk bld8001.hex
$(CPM8012)/.built: bld8001a.dsk | bld8001.hex
	$(BUILD8000) bench Z8001 $(CPM8012)

pcpm8000-build: $(CPM8012)/.built

# The 1.2 kernel's symbols, which its BIOS includes, remade once the
# board has built the kernel.
pcpm8000sys.inc: $(if $(wildcard $(CPM8012)/.built),cpm8000.lst $(KERNEL12) $(LINK))
	$(LINK) --symbols cpm8000.lst --org SYSTEM $(PROVIDES) --export fp_epu \
	    --map $@ $(KERNEL12)
pcpm8000bios.hex: pcpm8000sys.inc

SYS12 = $(CPM8012)/sys/cpm.sys
$(SYS12): pcpm8000bios.hex cpm8000.lst $(CPM8012)/.built $(CPM8000)/.fetched \
	    $(LINK)
	mkdir -p $(@D)
	$(LINK) --symbols cpm8000.lst --symbols pcpm8000bios.lst --org SYSTEM \
	    --overlay pcpm8000bios.hex --xout PSA -o $@ $(KERNEL12)

pcpm8001a.dsk: $(CPM8000)/.fetched $(SYS12)
	../../scripts/cpm-disk.py make $@ --format hd8 $(SYS12) $(CPM8000)/a/*

pcpm8001b.dsk: $(CPM8000B)
	../../scripts/cpm-disk.py make $@ --format hd8 $(CPM8000B)

# samples/arith/fmandel.c in Z8070 instructions, fmandel_z8070.hex, segmented,
# runs on Zilog's emulator as for the Z8002: z8070_fpe.hex, which L
# loads off the SD card, is z8070_fpe.asm, the trap shim, assembled to
# z8070_fpe.ihx and linked with FPE.O at <<0>>5000H, fixed by
# ../z8002/fpefix.hex. `make fmandel_z8070` makes both, fetching DRI's
# files once.
fmandel_z8070: fmandel_z8070.hex z8070_fpe.hex

z8070_fpe.ihx: z8070_fpe.asm fpe.inc z8001.inc ../z8002/fpesys.inc
	$(ASM) -l z8070_fpe.lst -o $@ $<

z8070_fpe.hex: z8070_fpe.ihx ../z8002/fpefix.hex \
	$(CPM8000)/.fetched $(LINK)
	$(LINK) --symbols z8070_fpe.lst --org 0x5000 \
	    --patch ../z8002/fpefix.hex \
	    --overlay z8070_fpe.ihx -o $@ $(CPM8000)/FPE.O

clean:
	-rm -f *.lst *.hex *.ihx

# Everything not in the repository, and nothing that is: the systems, the
# disks, the build tree, DRI's files the fetch downloaded and the
# objects the board built.
distclean:
	-rm -f bld8001.hex z8070_fpe.hex z8070_fpe.ihx \
	    *.dsk imandel.inc fmandel.inc
	-rm -rf bld8001 $(CPM8000) $(CPM8012)

include ../deps.mk
