ASM=asm

.PHONY: clean cpm80 cpm80-dsk

# The samples and the CP/M 2.2 cold boot.
all: echo.hex echoir.hex echoitr.hex arith.hex mandelbrot.hex cpm80.hex \
     fmandel_ffp.hex ffp.hex arith_ffp.hex

%.hex:	%.asm
	$(ASM) -l $*.lst -o $@ $<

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

include ../deps.mk
