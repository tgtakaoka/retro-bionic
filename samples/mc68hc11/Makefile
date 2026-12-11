ASM=asm

.PHONY: clean

all: echo.s19 echoir.s19 echoitr.s19 sci.s19 sciir.s19 sciitr.s19 \
     arith.s19 mandelbrot.s19 fmandel.s19 hc11fp.s19 mc68xx.s19

%.s19:	%.asm
	$(ASM) -l $*.lst -o $@ $<

# fmandel calls HC11FP at C000, which its casts load from the SD card
# as mc68hc11/hc11fp.s19, apart from the program in fmandel.s19.
fmandel.s19 hc11fp.s19 &: fmandel.asm
	$(ASM) -l fmandel.lst -o fmandel.all fmandel.asm
	awk '!/^S1/ || substr($$0, 5, 4) < "C000" || substr($$0, 5, 4) >= "D000"' fmandel.all > fmandel.s19
	awk '/^S1/ && substr($$0, 5, 4) >= "C000" && substr($$0, 5, 4) < "D000"' fmandel.all > hc11fp.s19
	rm -f fmandel.all

clean:
	-rm -f *.lst *.s19

include ../deps.mk
