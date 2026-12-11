ASM=asm

.PHONY: clean

all: echo.s19 echoir.s19 echoitr.s19 arith.s19 mandelbrot.s19 fmandel.s19 \
     hc11fp_mc68hc16.s19

%.s19:	%.asm
	$(ASM) -l $*.lst -o $@ $<

# fmandel calls HC11FP for the CPU16 at 4000, which its casts load from
# the SD card as mc68hc16/hc11fp_mc68hc16.s19, apart from the program in
# fmandel.s19.
fmandel.s19 hc11fp_mc68hc16.s19 &: fmandel.asm
	$(ASM) -l fmandel.lst -o fmandel.all fmandel.asm
	awk '!/^S1/ || substr($$0, 5, 4) < "4000" || substr($$0, 5, 4) >= "5000"' fmandel.all > fmandel.s19
	awk '/^S1/ && substr($$0, 5, 4) >= "4000" && substr($$0, 5, 4) < "5000"' fmandel.all > hc11fp_mc68hc16.s19
	rm -f fmandel.all

clean:
	-rm -f *.lst *.s19

include ../deps.mk
