ASM=asm

.PHONY: clean distclean cpm68k cpm68k-dsk

# The samples, and CP/M-68K's BIOS and cold boot; the system and its
# disks are `make cpm68k`.
all: echo.s19 echoir.s19 echoitr.s19 tick.s19 arith.s19 tas.s19 mandelbrot.s19 \
	cpm68kbios.s19 cpm68k.s19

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

clean:
	-rm -f *.lst *.s19

# What is not in the repository: the disks, the system and DRI's files
# the fetch downloaded; the samples' outputs are `make clean`.
distclean:
	-rm -f *.dsk imandel.inc
	-rm -rf $(CPM68K)

include ../deps.mk
