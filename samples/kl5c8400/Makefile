ASM=asm

.PHONY: clean

all: mandelbrot.hex mandelbrot_i8080.hex fmandel_ffp.hex

%.hex:	%.asm
	$(ASM) -l $*.lst -o $@ $<

clean:
	-rm -f *.lst *.hex

include ../deps.mk
