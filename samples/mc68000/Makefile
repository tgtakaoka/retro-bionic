ASM=asm

.PHONY: clean distclean fmandel_mc68343 cpm68k cpm68k-dsk minix15 minix15-dsk

# The samples, CP/M-68K's BIOS and cold boot, and Minix's bootstrap; the
# systems and their disks are `make cpm68k` and `make minix15`.
all: echo.s19 echoir.s19 echoitr.s19 tick.s19 arith.s19 tas.s19 mandelbrot.s19 \
	cpm68kbios.s19 cpm68k.s19 minix15.s19

%.s19:	%.asm
	$(ASM) -l $*.lst -o $@ $<

# CP/M-68K for cpm68k.s19, the cold boot, which loads CPM.SYS off A:,
# one of two 8 MB hd8 disks: CCP and BDOS as DRI linked them at 15000H,
# with cpm68kbios.s19. cpm68k-fetch.py downloads
# DRI's files into $(CPM68K)/, once, from http://www.cpm.z80.de/.
# `make cpm68k` makes the system and its disks.
CPM68K ?= cpm68k.fetch

cpm68k: cpm68k.s19 cpm68ka.dsk cpm68kb.dsk

# `make cpm68k-dsk` makes them, and `make -C .. sync-sd
# CARD=<card> DISKS=1` puts them in mc68000/ on an SD card.
cpm68k-dsk: cpm68k

FETCH = ../../debugger/mc68000/tools/cpm68k-fetch.py

$(CPM68K)/.fetched: $(FETCH)
	$(FETCH) $(CPM68K)

$(CPM68K)/cpm15000.s19: $(CPM68K)/.fetched
	../../scripts/cpm-disk.py cpm68k $(CPM68K)/CPM15000.SR $@

# A: holds the files in $(CPM68K)/a/: the CP/M tools, CBASIC's CB68.68K,
# CB68.L68 and LINK68.68K and the Alcyon C of CP/M-68K 1.2; and CPM.SYS,
# CCP, BDOS and BIOS. The BIOS runs DRI's 68000 system on the MC68010.
$(CPM68K)/cpm.sys: cpm68kbios.s19 $(CPM68K)/cpm15000.s19
	../../scripts/cpm-disk.py sys68k $@ $(CPM68K)/cpm15000.s19 cpm68kbios.s19

cpm68ka.dsk: $(CPM68K)/cpm.sys $(CPM68K)/.fetched
	../../scripts/cpm-disk.py make $@ --format hd8 $(CPM68K)/cpm.sys \
	    $(CPM68K)/a/*

# B:, the user disk: fmandel in CBASIC and C, and imandel.c, which
# includes ../arith/imandel.c as imandel.inc, adding the stdio.h DRI's
# putchar needs; their batch files.
CPM68KB = fmandel.bas cbasic.sub fmandel.c ccffp.sub ccieee.sub imandel.c \
	imandel.inc cc.sub
cpm68kb.dsk: $(CPM68KB)
	../../scripts/cpm-disk.py make $@ --format hd8 $(CPM68KB)

imandel.inc: ../arith/imandel.c
	cp $< $@

# fmandel calls the MC68343 Fast Floating-Point Firmware, Motorola's
# copyright, so neither the firmware nor fmandel's outputs are in the
# repository. mc68343-fetch.py downloads its release 1.2 sources into
# $(MC68343)/, once, and mc68343-conv.py converts them into mc68343.inc.
# `make fmandel_mc68343` makes mc68343.s19, the firmware at 3000, loaded
# like the ROMs it came in, and fmandel_mc68343.s19, the program calling
# it.
MC68343 ?= mc68343.fetch

fmandel_mc68343: fmandel_mc68343.s19 mc68343.s19

fmandel_mc68343.s19 mc68343.s19 &: fmandel_mc68343.asm mc68343.inc
	$(ASM) -l fmandel_mc68343.lst -o fmandel_mc68343.all fmandel_mc68343.asm
	awk '!/^S1/ || substr($$0, 5, 4) < "3000"' fmandel_mc68343.all \
	    > fmandel_mc68343.s19
	awk '/^S1/ && substr($$0, 5, 4) >= "3000"' fmandel_mc68343.all > mc68343.s19
	rm -f fmandel_mc68343.all

$(MC68343)/.fetched: ../../debugger/mc68000/tools/mc68343-fetch.py
	$< $(MC68343)

mc68343.inc: $(MC68343)/.fetched ../../debugger/mc68000/tools/mc68343-conv.py
	../../debugger/mc68000/tools/mc68343-conv.py $(MC68343) $@

# Minix 1.5 for minix15.s19, the bootstrap, which boots /minix off A:,
# a 32 MB hd32 disk with the root and /usr, sources included; B: is the
# user disk, with samples/arith/imandel.c. minix15-fetch.py downloads
# Minix-ST 1.5's disks into $(MINIX)/ and hatari-fetch.py builds the
# Hatari emulator, with EmuTOS, in $(HATARI)/, once each;
# minix15-install.py builds the board's system and disks under Minix-ST
# there, with the drivers and patches in minix15/. `make minix15-dsk`
# makes the disks, and `make -C .. sync-sd CARD=<card> DISKS=1` puts
# them in mc68000/ on an SD card.
MINIX ?= minix15.fetch
HATARI ?= hatari.fetch
TOOLS = ../../debugger/mc68000/tools

minix15: minix15.s19 minix15a.dsk minix15b.dsk

minix15-dsk: minix15

$(MINIX)/.fetched: $(TOOLS)/minix15-fetch.py
	$< $(MINIX)

$(HATARI)/.fetched: $(TOOLS)/hatari-fetch.py
	$< $(HATARI)

minix15a.dsk minix15b.dsk &: $(MINIX)/.fetched $(HATARI)/.fetched \
		$(TOOLS)/minix15-install.py $(wildcard minix15/*) ../arith/imandel.c
	$(TOOLS)/minix15-install.py $(HATARI) $(MINIX) minix15 $(MINIX)/out ../arith/imandel.c
	cp $(MINIX)/out/minix15a.dsk $(MINIX)/out/minix15b.dsk .

clean:
	-rm -f *.lst *.s19

# What is not in the repository: the disks, and what the fetches
# downloaded and built; the samples' outputs are `make clean`.
distclean:
	-rm -f *.dsk imandel.inc mc68343.inc fmandel_mc68343.all \
	    fmandel_mc68343.lst fmandel_mc68343.s19 mc68343.s19
	-rm -rf $(CPM68K) $(MINIX) $(HATARI) $(MC68343)

include ../deps.mk
