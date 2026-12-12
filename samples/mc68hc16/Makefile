ASM=asm

.PHONY: clean

all: echo.s19 echoir.s19 echoitr.s19 arith.s19 mandelbrot.s19 \
     fmandel_hc11fp.s19 hc11fp_mc68hc16.s19 fmandel_ffp.s19 ffp.s19

%.s19:	%.asm
	$(ASM) -l $*.lst -o $@ $<

# fmandel calls HC11FP for the CPU16 at 4000, which its casts load from
# the SD card as mc68hc16/hc11fp_mc68hc16.s19, apart from the program in
# fmandel_hc11fp.s19.
fmandel_hc11fp.s19 hc11fp_mc68hc16.s19 &: fmandel_hc11fp.asm
	$(ASM) -l fmandel_hc11fp.lst -o fmandel_hc11fp.all fmandel_hc11fp.asm
	awk '!/^S1/ || substr($$0, 5, 4) < "4000" || substr($$0, 5, 4) >= "5000"' fmandel_hc11fp.all > fmandel_hc11fp.s19
	awk '/^S1/ && substr($$0, 5, 4) >= "4000" && substr($$0, 5, 4) < "5000"' fmandel_hc11fp.all > hc11fp_mc68hc16.s19
	rm -f fmandel_hc11fp.all

clean:
	-rm -f *.lst *.s19

include ../deps.mk
