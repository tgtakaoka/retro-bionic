ASM=asm

.PHONY: clean distclean

# The 80C186XL harnesses of samples/i8086's programs; the mandelbrot is
# mandelbrot.inc, with 80186 instructions.
all: arith.hex echo.hex echoir.hex echoitr.hex mandelbrot.hex \
	fmandel_ffp.hex

%.hex:	%.asm
	$(ASM) -l $*.lst -o $@ $<

clean:
	-rm -f *.lst *.hex

distclean:

include ../deps.mk
