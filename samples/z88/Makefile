ASM=asm

.PHONY: clean

all: echo.hex echoir.hex echoitr.hex arith.hex mandelbrot.hex \
     fmandel_z8fp.hex z8fp.hex uart.hex uartir.hex uartitr.hex

%.hex:	%.asm
	$(ASM) -l $*.lst -o $@ $<
%.hex:  %.bin
	objcopy -I binary -O ihex $^ $@

clean:
	-rm -f *.lst *.hex

include ../deps.mk
