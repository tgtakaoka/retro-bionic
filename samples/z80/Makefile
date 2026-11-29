ASM=asm

.PHONY: clean distclean cpm80 cpm80-sd

# The samples and the CP/M 2.2 cold boot; the system's disks are
# `make cpm80`.
all: echo.hex echoir.hex echoitr.hex arith.hex mandelbrot.hex cpm80.hex

%.hex:	%.asm
	$(ASM) -l $*.lst -o $@ $<

# CP/M 2.2 for L z80/cpm80.hex: samples/i8080's cold boot and BIOS, which
# run on a Z80 unchanged, with disks that add what needs a Z80: HI-TECH
# C in user 2 of A:, with its fmandel.c and mandel.asm, in Z80 assembly,
# in user 2 of B:. Files that go on them are in cpm80/ and
# ../i8080/cpm80/; `make cpm80` fetches into samples/i8080's $(CPM80)/
# and makes them.
CPM80 ?= ../i8080/cpm80.fetch
FORMAT ?= hd8
I8080 = ../i8080

cpm80: cpm80.hex cpm80a.dsk cpm80b.dsk

# `make cpm80-sd`, with a bench locked or the only one on USB and a
# board that boots these files at its prompt, puts them in z80/ on its
# SD card; B: only onto a card without one, so files saved there stay,
# unless NEWB=1.
SD = ../../scripts/sample-sd.py
CPUS = Z80,NSC800,KL5C80A12
cpm80-sd: cpm80
	$(SD) --cpu $(CPUS) cpm80.hex cpm80a.dsk $(if $(NEWB),,--keep) cpm80b.dsk

cpm80.hex: $(I8080)/cpm80.hex
	cp $< $@

$(I8080)/cpm80.hex $(I8080)/cpm80bios.hex:
	$(MAKE) -C $(I8080) $(notdir $@)

$(CPM80)/cpm80sys.hex:
	$(MAKE) -C $(I8080) CPM80=$(abspath $(CPM80)) $(abspath $@)

# A:: samples/i8080's system tracks and the files of its A:; in user 1,
# Aztec C with its Z80 compiler, CZ.COM; in user 2, HI-TECH C, from
# $(CPM80)/z80/.
cpm80a.dsk: $(CPM80)/cpm80sys.hex $(I8080)/cpm80bios.hex \
	    $(I8080)/cpm80/bdsc.sub cpm80/hitechc.sub \
	    $(wildcard $(CPM80)/a/* $(CPM80)/z80/* $(CPM80)/a1/* $(CPM80)/z801/*)
	../../scripts/cpm-disk.py make $@ --format $(FORMAT) \
	    --system $(CPM80)/cpm80sys.hex $(I8080)/cpm80bios.hex \
	    $(I8080)/cpm80/bdsc.sub $(CPM80)/a/*
	../../scripts/cpm-disk.py put $@ --user 1 $(CPM80)/a1/* $(CPM80)/z801/*
	../../scripts/cpm-disk.py put $@ --user 2 cpm80/hitechc.sub $(CPM80)/z80/*

# B:, the user disk: an 8 MB hd8 with fmandel.bas and imandel.c, and the
# files in $(CPM80)/b/; imandel.c and fmandel.c in user 1 for Aztec C,
# and in user 2 for HI-TECH C with mandel.asm.
CPM80B = $(I8080)/cpm80/fmandel.bas ../arith/imandel.c
cpm80b.dsk: $(CPM80B) ../arith/fmandel.c cpm80/fmandel.c cpm80/mandel.asm \
	    $(wildcard $(CPM80)/b/*)
	../../scripts/cpm-disk.py make $@ --format hd8 $(CPM80B) \
	    $(wildcard $(CPM80)/b/*)
	../../scripts/cpm-disk.py put $@ --user 1 ../arith/imandel.c \
	    ../arith/fmandel.c
	../../scripts/cpm-disk.py put $@ --user 2 ../arith/imandel.c \
	    cpm80/fmandel.c cpm80/mandel.asm

clean:
	-rm -f *.lst *.hex

# What is not in the repository: the disks.
distclean:
	-rm -f *.dsk

include ../deps.mk
