ASM=asm

.PHONY: clean

all: echo.s19 echoir.s19 echoitr.s19 \
     sci_mc68hc12b.s19 sciir_mc68hc12b.s19 sciitr_mc68hc12b.s19 \
     sci_mc9s12d.s19 sciir_mc9s12d.s19 sciitr_mc9s12d.s19 \
     arith.s19 mandelbrot.s19 fmandel.s19 hc11fp.s19

%.s19:	%.asm
	$(ASM) -l $*.lst -o $@ $<

# fmandel calls HC11FP at 8000, which its casts load from the SD card
# as mc68hc12/hc11fp.s19, apart from the program in fmandel.s19.
fmandel.s19 hc11fp.s19 &: fmandel.asm
	$(ASM) -l fmandel.lst -o fmandel.all fmandel.asm
	awk '!/^S1/ || substr($$0, 5, 4) < "8000" || substr($$0, 5, 4) >= "9000"' fmandel.all > fmandel.s19
	awk '/^S1/ && substr($$0, 5, 4) >= "8000" && substr($$0, 5, 4) < "9000"' fmandel.all > hc11fp.s19
	rm -f fmandel.all

clean:
	-rm -f *.lst *.s19

include ../deps.mk
