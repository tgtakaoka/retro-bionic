ASM=asm

.PHONY: clean distclean fmandel_fplib51

all: echo.hex echoir.hex echoitr.hex arith.hex mandelbrot.hex \
    uart.hex uartir.hex uartitr.hex fmandel_fplib51.hex

%.hex:	%.asm
	$(ASM) -l $*.lst -o $@ $<

# fmandel runs its float arithmetic on GmEsoft's FPLIB-51, GPL-3.0, so
# neither it nor what is built from it is in the repository. `make
# fmandel_fplib51` fetches fplib.s03 once into $(FPLIB51)/ and converts
# it into fplib51.hex, the package at 4000H the cast loads from the SD
# card; fmandel_fplib51.hex calls it at the addresses fplib51_entry.inc
# gives.
FPLIB51 ?= fplib51.fetch
FPLIB51_CONVERT = ../../debugger/i8051/tools/fplib51-convert.py

fmandel_fplib51: fmandel_fplib51.hex fplib51.hex

fplib51.asm: $(FPLIB51_CONVERT)
	$(FPLIB51_CONVERT) $(FPLIB51) $@

clean:
	-rm -f *.lst *.hex

# What is not in the repository: FPLIB-51 and what is built from it.
distclean:
	-rm -f fplib51.asm fplib51.hex fplib51.lst
	-rm -rf $(FPLIB51)

include ../deps.mk
