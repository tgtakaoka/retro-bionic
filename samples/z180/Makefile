ASM=asm

.PHONY: clean distclean fmandel_fpal cpm80 cpm80-dsk

# The samples and the CP/M 2.2 cold boot and BIOS; the system's disks
# are `make cpm80`.
all: echo.hex echoir.hex echoitr.hex arith.hex mandelbrot.hex \
     cpm80.hex cpm80bios.hex

%.hex:	%.asm
	$(ASM) -l $*.lst -o $@ $<

# fmandel runs samples/i8080's fmandel.inc, which calls Intel's FPAL at
# 4000H, from the card's i8080/fpal.hex; `make fmandel_fpal` makes
# fmandel_fpal.hex, the program below it. Like FPAL, which samples/i8080
# converts from the fetched FPAL.LIB, neither it nor its listing is in
# the repository.
fmandel_fpal: fmandel_fpal.hex

fmandel_fpal.hex: fmandel_fpal.asm ../i8080/fmandel.inc ../i8080/fpal.inc
	$(ASM) -l fmandel_fpal.lst -o fmandel_fpal.all fmandel_fpal.asm
	awk 'substr($$0, 8, 2) != "00" || substr($$0, 4, 4) < "4000"' \
	    fmandel_fpal.all > fmandel_fpal.hex
	rm -f fmandel_fpal.all

../i8080/fpal.inc:
	$(MAKE) -C ../i8080 fpal.inc

# CP/M 2.2 for z180/cpm80.hex: samples/z80's A: with this BIOS, on
# 16-bit ports, on its system tracks; B: is samples/z80's. `make cpm80`
# makes A:, fetching there.
cpm80: cpm80.hex cpm80a.dsk

# `make cpm80-dsk` makes them with z80's B:, and `make -C ..
# sync-sd CARD=<card> DISKS=1` puts them in z180/ on an SD card, for
# L to mount beside the cold boot.
cpm80-dsk: cpm80 ../z80/cpm80b.dsk

cpm80a.dsk: ../z80/cpm80a.dsk cpm80bios.hex
	cp $< $@
	../../scripts/cpm-disk.py sys $@ cpm80bios.hex

../z80/cpm80a.dsk ../z80/cpm80b.dsk:
	$(MAKE) -C ../z80 $(notdir $@)

clean:
	-rm -f *.lst *.hex

# What is not in the repository: the disks.
distclean:
	-rm -f *.dsk fmandel_fpal.all fmandel_fpal.lst fmandel_fpal.hex

include ../deps.mk
