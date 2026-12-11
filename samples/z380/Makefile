ASM=asm

.PHONY: clean distclean fmandel_fpal cpm80 cpm80-dsk

# The samples and the CP/M 2.2 cold boot.
all: echo.hex echoir.hex echoitr.hex arith.hex mandelbrot.hex cpm80.hex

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

# CP/M 2.2 for z380/cpm80.hex: samples/z180's A:, whose BIOS runs on the
# Z380 once this cold boot has set its address mask, and samples/z80's
# B:. `make cpm80` makes the cold boot.
cpm80: cpm80.hex

# `make cpm80-dsk` makes them with z180's A: and z80's B:, and
# `make -C .. sync-sd CARD=<card> DISKS=1` puts them in z380/ on an SD
# card, for L to mount beside the cold boot.
cpm80-dsk: cpm80 ../z180/cpm80a.dsk ../z80/cpm80b.dsk

../z180/cpm80a.dsk:
	$(MAKE) -C ../z180 $(notdir $@)

../z80/cpm80b.dsk:
	$(MAKE) -C ../z80 $(notdir $@)

clean:
	-rm -f *.lst *.hex

# What is not in the repository: fmandel's outputs.
distclean:
	-rm -f fmandel_fpal.all fmandel_fpal.lst fmandel_fpal.hex

include ../deps.mk
