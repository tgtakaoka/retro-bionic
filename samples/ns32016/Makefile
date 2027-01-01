ASM=asm

.PHONY: clean distclean netbsd20-dsk

all: echo.hex echoir.hex echoitr.hex arith.hex mandelbrot.hex \
     fmandel_ffp.hex ffp.hex chase.hex svcint.hex restart.hex \
     blkdisk.hex netbsd20.hex arith_ffp.hex

%.hex:	%.asm
	$(ASM) -l $*.lst -o $@ $<

# NetBSD 2.0, on the two disks netbsd20d0.dsk, the root with the kernel,
# and netbsd20d1.dsk, for paging. netbsd20-fetch.py downloads its
# sources into $(NETBSD)/, once, and netbsd20-build.py builds the cross
# compiler, the kernel and the programs there, with the port in
# netbsd20/. `make netbsd20-dsk` makes the disks, and `make -C ..
# sync-sd CARD=<card> DISKS=1` puts them in ns32016/ on an SD card.
# FPU=1 builds them for a board with an NS32081.
NETBSD ?= netbsd20.fetch
TOOLS = ../../debugger/ns32016/tools
NETBSDFILES = netbsd20/pt.c ../arith/dmandel.c ../arith/imandel.c
# Sources in guest's home.
NETBSDGUEST = ../arith/imandel.c ../arith/fmandel.c

netbsd20-dsk: netbsd20d0.dsk netbsd20d1.dsk

$(NETBSD)/.fetched: $(TOOLS)/netbsd20-fetch.py
	$< $(NETBSD)

netbsd20d0.dsk netbsd20d1.dsk &: $(NETBSD)/.fetched \
		$(TOOLS)/netbsd20-build.py $(TOOLS)/netbsd20-root.py \
		$(shell find netbsd20 -type f) $(NETBSDFILES) \
		$(NETBSDGUEST)
	$(TOOLS)/netbsd20-build.py $(if $(FPU),--fpu) $(NETBSD) netbsd20 \
	    netbsd20d0.dsk netbsd20d1.dsk $(NETBSDFILES) \
	    --guest $(NETBSDGUEST)

clean:
	-rm -f *.lst *.hex

# What is not in the repository: the disks, and what was downloaded and
# built for them.
distclean:
	-rm -f *.dsk
	-rm -rf $(NETBSD)

include ../deps.mk
