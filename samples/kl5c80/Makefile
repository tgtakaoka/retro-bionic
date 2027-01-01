ASM=asm

.PHONY: clean

all: echoir.hex echoitr.hex mandelbrot_i8080.hex

%.hex:	%.asm
	$(ASM) -l $*.lst -o $@ $<

clean:
	-rm -f *.lst *.hex

include ../deps.mk
