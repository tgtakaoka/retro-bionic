ASM=asm

.PHONY: clean

all: echo.s19 echoir.s19 echoitr.s19 sci.s19 sciir.s19 sciitr.s19 \
     arith.s19 mandelbrot.s19 fmandel_ffp.s19 ffp.s19 mc68xx.s19 arith_ffp.s19

%.s19:	%.asm
	$(ASM) -l $*.lst -o $@ $<

clean:
	-rm -f *.lst *.s19

include ../deps.mk
