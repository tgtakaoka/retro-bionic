ASM=asm

.PHONY: clean distclean cpm80 cpm80-sd

# The samples and the CP/M 2.2 cold boot and BIOS; the system's disks
# are `make cpm80`.
all: echo.hex echoir.hex echoitr.hex \
     arith.hex mandelbrot.hex mandelbrot_mode2.hex cpm80.hex cpm80bios.hex

%.hex:	%.asm
	$(ASM) -l $*.lst -o $@ $<

# CP/M 2.2 for L cpm80.hex: A:, the system disk, and B:, the user disk,
# with what runs on an 8080. What they hold is downloaded once into
# $(CPM80)/ by cpm80-fetch.py; `make cpm80` fetches it and makes the
# disks. Files that go on CP/M 2.2's disks are in cpm80/; samples/z80
# makes the Z80's disks from the same.
CPM80 ?= cpm80.fetch
FORMAT ?= hd8
FETCH = ../../debugger/i8080/tools/cpm80-fetch.py

cpm80: cpm80.hex cpm80a.dsk cpm80b.dsk

# `make cpm80-sd`, with a bench locked or the only one on USB and a
# board that boots these files at its prompt, puts them in i8080/ on
# its SD card; B: only onto a card without one, so files saved there
# stay, unless NEWB=1.
SD = ../../scripts/sample-sd.py
CPUS = P8080,P8085
cpm80-sd: cpm80
	$(SD) --cpu $(CPUS) cpm80.hex cpm80a.dsk $(if $(NEWB),,--keep) cpm80b.dsk

$(CPM80)/.fetched: $(FETCH)
	$(FETCH) $(CPM80)

# CPM22.ASM, the reconstructed CCP and BDOS from
# http://www.cpm.z80.de/download/cpm2-asm.zip, set for 64K with the
# upper case prompt of DRI's, for the system tracks.
$(CPM80)/cpm80sys.hex: $(CPM80)/.fetched
	tr -d '\r' < $(CPM80)/CPM22.ASM | \
	    sed -e 's/^MEM\tEQU\t62/MEM\tEQU\t64/' \
	        -e "s/^\tADI\t'a'/\tADI\t'A'/" > $(CPM80)/cpm80sys.inc
	printf '\tcpu\t8080\n\tinclude\t"cpm80sys.inc"\n' > $(CPM80)/cpm80sys.asm
	cd $(CPM80) && $(ASM) -o cpm80sys.hex cpm80sys.asm

# A:: the system tracks with cpm80bios.hex, and the files in $(CPM80)/a/:
# the CP/M tools, BDS C and MBASIC; and in user 1 Aztec C, whose CC.COM
# shares BDS C's name. It is an 8 MB hd8 disk unless FORMAT says
# otherwise.
cpm80a.dsk: $(CPM80)/cpm80sys.hex cpm80bios.hex cpm80/bdsc.sub \
	    $(wildcard $(CPM80)/a/* $(CPM80)/a1/*)
	../../scripts/cpm-disk.py make $@ --format $(FORMAT) \
	    --system $(CPM80)/cpm80sys.hex cpm80bios.hex cpm80/bdsc.sub \
	    $(CPM80)/a/*
	../../scripts/cpm-disk.py put $@ --user 1 $(CPM80)/a1/*

# B:, the user disk: an 8 MB hd8 with fmandel.bas, imandel.c and
# mandel.asm, and the files in $(CPM80)/b/; in user 1, imandel.c and
# fmandel.c for Aztec C.
CPM80B = cpm80/fmandel.bas ../arith/imandel.c cpm80/mandel.asm
cpm80b.dsk: $(CPM80B) ../arith/fmandel.c $(wildcard $(CPM80)/b/*)
	../../scripts/cpm-disk.py make $@ --format hd8 $(CPM80B) \
	    $(wildcard $(CPM80)/b/*)
	../../scripts/cpm-disk.py put $@ --user 1 ../arith/imandel.c \
	    ../arith/fmandel.c

clean:
	-rm -f *.lst *.hex

# What is not in the repository: the disks and what the fetch downloaded.
distclean:
	-rm -f *.dsk
	-rm -rf $(CPM80)

include ../deps.mk
