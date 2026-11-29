ASM=asm

.PHONY: clean distclean cpm80 cpm80-sd

# The samples and the CP/M 2.2 cold boot.
all: echo.hex echoir.hex echoitr.hex arith.hex mandelbrot.hex cpm80.hex

%.hex:	%.asm
	$(ASM) -l $*.lst -o $@ $<

# CP/M 2.2 for z380/cpm80.hex: samples/z180's A:, whose BIOS runs on the
# Z380 once this cold boot has set its address mask, and samples/z80's
# B:. `make cpm80` makes the cold boot.
cpm80: cpm80.hex

# `make cpm80-sd`, with a bench locked or the only one on USB and a Z380
# at its prompt, puts it in z380/ on its SD card with those disks, for L
# to mount beside it; B: only onto a card without one, so files saved
# there stay, unless NEWB=1.
SD = ../../scripts/sample-sd.py
CPUS = Z380
cpm80-sd: cpm80 ../z180/cpm80a.dsk ../z80/cpm80b.dsk
	$(SD) --cpu $(CPUS) cpm80.hex ../z180/cpm80a.dsk $(if $(NEWB),,--keep) \
	    ../z80/cpm80b.dsk

../z180/cpm80a.dsk:
	$(MAKE) -C ../z180 $(notdir $@)

../z80/cpm80b.dsk:
	$(MAKE) -C ../z80 $(notdir $@)

clean:
	-rm -f *.lst *.hex

distclean:

include ../deps.mk
