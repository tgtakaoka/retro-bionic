ASM=asm

.PHONY: clean

all: arith.hex mandelbrot.hex fmandel_ffp.hex ffp.hex arith_ffp.hex

%.hex:	%.asm
	$(ASM) -l $*.lst -o $@ $<

clean:
	-rm -f *.lst *.hex

include ../deps.mk
