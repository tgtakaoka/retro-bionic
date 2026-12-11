ASM=asm

.PHONY: clean distclean fmandel_fpal96

all: echo.hex echoir.hex echoitr.hex arith.hex mandelbrot.hex cycles.hex

%.hex:	%.asm
	$(ASM) -l $*.lst -o $@ $<

# fmandel calls Intel's 8096 Floating-Point Arithmetic Library FPAL96,
# Intel's copyright, so neither it nor what is built from it is in the
# repository. `make fmandel_fpal96` fetches FPAL96.LIB once into
# $(FPAL96)/ and makes fpal96.hex, the library linked at 4000H, which
# the cast loads from the SD card, and fmandel_fpal96.hex, which calls
# it at the addresses fpal96.inc gives.
FPAL96 ?= fpal96.fetch
FPAL96_LINK = ../../debugger/i8096/tools/fpal96-link.py

fmandel_fpal96: fmandel_fpal96.hex fpal96.hex

fmandel_fpal96.hex: fpal96.inc

fpal96.hex fpal96.inc &: $(FPAL96_LINK)
	$(FPAL96_LINK) $(FPAL96) fpal96.hex fpal96.inc

clean:
	-rm -f *.lst *.hex

# What is not in the repository: FPAL96 and what is built from it.
distclean:
	-rm -f fpal96.hex fpal96.inc fmandel_fpal96.hex fmandel_fpal96.lst
	-rm -rf $(FPAL96)

include ../deps.mk
