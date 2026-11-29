ASM=asm

.PHONY: clean distclean cpm80 cpm80-sd

# The samples and the CP/M 2.2 cold boot and BIOS; the system's disks
# are `make cpm80`.
all: echo.hex echoir.hex echoitr.hex arith.hex mandelbrot.hex \
     cpm80.hex cpm80bios.hex

%.hex:	%.asm
	$(ASM) -l $*.lst -o $@ $<

# CP/M 2.2 for z180/cpm80.hex: samples/z80's A: with this BIOS, on
# 16-bit ports, on its system tracks; B: is samples/z80's. `make cpm80`
# makes A:, fetching there.
cpm80: cpm80.hex cpm80a.dsk

# `make cpm80-sd`, with a bench locked or the only one on USB and a
# board that boots these files at its prompt, puts them in z180/ on
# its SD card with samples/z80's B:, for L to mount beside the cold
# boot; B: only onto a card without one, so files saved there stay,
# unless NEWB=1.
SD = ../../scripts/sample-sd.py
CPUS = Z180,HD64180S,Z280
cpm80-sd: cpm80 ../z80/cpm80b.dsk
	$(SD) --cpu $(CPUS) cpm80.hex cpm80a.dsk $(if $(NEWB),,--keep) \
	    ../z80/cpm80b.dsk

cpm80a.dsk: ../z80/cpm80a.dsk cpm80bios.hex
	cp $< $@
	../../scripts/cpm-disk.py sys $@ cpm80bios.hex

../z80/cpm80a.dsk ../z80/cpm80b.dsk:
	$(MAKE) -C ../z80 $(notdir $@)

clean:
	-rm -f *.lst *.hex

# What is not in the repository: the disks.
distclean:
	-rm -f *.dsk

include ../deps.mk
