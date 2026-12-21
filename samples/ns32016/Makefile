ASM=asm

.PHONY: clean

all: echo.hex echoir.hex echoitr.hex arith.hex mandelbrot.hex fmandel.hex \
     fmandel_ffp.hex ffp.hex chase.hex svcint.hex restart.hex \
     blkdisk.hex

%.hex:	%.asm
	$(ASM) -l $*.lst -o $@ $<

clean:
	-rm -f *.lst *.hex

include ../deps.mk
