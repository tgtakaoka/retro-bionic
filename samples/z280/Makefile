ASM=asm

.PHONY: clean distclean fmandel

all: echo.hex echoir.hex echoitr.hex arith.hex mandelbrot.hex mmu_echoir.hex cmandel.hex

%.hex:	%.asm
	$(ASM) -l $*.lst -o $@ $<

# fmandel runs samples/i8080's fmandel.inc, which calls Intel's FPAL at
# 4000H, from the card's i8080/fpal.hex; `make fmandel` makes
# fmandel.hex, the program below it. Like FPAL, which samples/i8080
# converts from the fetched FPAL.LIB, neither it nor its listing is in
# the repository.
fmandel: fmandel.hex

fmandel.hex: fmandel.asm ../i8080/fmandel.inc ../i8080/fpal.inc
	$(ASM) -l fmandel.lst -o fmandel.all fmandel.asm
	awk 'substr($$0, 8, 2) != "00" || substr($$0, 4, 4) < "4000"' \
	    fmandel.all > fmandel.hex
	rm -f fmandel.all

../i8080/fpal.inc:
	$(MAKE) -C ../i8080 fpal.inc

clean:
	-rm -f *.lst *.hex

# What is not in the repository: fmandel's outputs.
distclean:
	-rm -f fmandel.all fmandel.lst fmandel.hex

include ../deps.mk
