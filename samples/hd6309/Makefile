ASM=asm

.PHONY: clean distclean nitros9 nitros9-dsk nitros9net nitros9net-dsk \
	nitros9l2 nitros9l2-dsk

# The samples and NitrOS-9's bootstrap; its disks are `make nitros9`.
all: echo.s19 echoir.s19 echoitr.s19 arith.s19 mandelbrot.s19 \
     fmandel_mc6839.s19 mc6839_hd6309.s19 hc11fp.s19 fmandel_ffp.s19 \
     ffp.s19 mc6x09.s19 hd6309cycles.s19 nitros9.s19 nitros9l2.s19

%.s19:	%.asm
	$(ASM) -l $*.lst -o $@ $<

# fmandel's image split in two: fmandel_mc6839.s19, the program, and
# mc6839_hd6309.s19, the floating-point ROM at 4000, loaded like a ROM.
# hc11fp.s19, HC11FP behind the MC6839 interface, loads there in its
# place.
fmandel_mc6839.s19 mc6839_hd6309.s19 &: fmandel_mc6839.asm
	$(ASM) -l fmandel_mc6839.lst -o fmandel_mc6839.all fmandel_mc6839.asm
	awk '!/^S1/ || substr($$0, 5, 4) < "4000" || substr($$0, 5, 4) >= "FF00"' \
	    fmandel_mc6839.all > fmandel_mc6839.s19
	awk '/^S1/ && substr($$0, 5, 4) >= "4000" && substr($$0, 5, 4) < "FF00"' \
	    fmandel_mc6839.all > mc6839_hd6309.s19
	rm -f fmandel_mc6839.all

# NitrOS-9 Level 1 built for the HD6309, on disks for the bootstrap
# nitros9.s19: the port in ../mc6809/nitros9/ assembled with CPU=6309,
# so the kernel and the modules with 6309 code use the native
# instructions and REL switches the chip to native mode. The sources
# and tools are ../mc6809's fetch, shared; `make nitros9` makes the
# disks.
NITROS9 ?= ../mc6809/nitros9.fetch
PORT = $(abspath ../mc6809/nitros9)

nitros9: nitros9d0.dsk nitros9d1.dsk

# `make nitros9-dsk` makes them, and `make -C .. sync-sd
# CARD=<card> DISKS=1` puts them in hd6309/ on an SD card.
nitros9-dsk: nitros9

FETCH = ../../debugger/mc6809/tools/nitros9-fetch.py

$(NITROS9)/.fetched: $(FETCH)
	$(FETCH) $(NITROS9) $(PORT)

# The recipe builds in its own directory of the fetch, apart from the
# MC6809's modules, with the same fixed date.
BUILD = $(NITROS9)/build6309
RECIPE = SOURCE_DATE_EPOCH=1795613622 $(MAKE) -C $(BUILD) \
	-f $(PORT)/recipe.mak CPU=6309 NITROS9DIR=$(abspath $(NITROS9))/nitros9 \
	PORTDIR=$(PORT) OUT=$(CURDIR) PATH=$(abspath $(NITROS9))/bin:$$PATH

nitros9d0.dsk nitros9d1.dsk &: $(NITROS9)/.fetched \
		$(wildcard $(PORT)/* $(PORT)/*/*)
	mkdir -p $(BUILD)
	$(RECIPE)

# NitrOS-9 Level 1 on the network, nitros9netd0.dsk: the same port
# with NET=1 in $(BUILDNET), a /DD that nitros9.s19 boots as it does
# nitros9d0.dsk. `make nitros9net` makes it.
nitros9net: nitros9netd0.dsk

nitros9net-dsk: nitros9net

BUILDNET = $(NITROS9)/buildnet6309
RECIPENET = SOURCE_DATE_EPOCH=1795613622 $(MAKE) -C $(BUILDNET) \
	-f $(PORT)/recipe.mak CPU=6309 NET=1 \
	NITROS9DIR=$(abspath $(NITROS9))/nitros9 PORTDIR=$(PORT) OUT=$(CURDIR) \
	PATH=$(abspath $(NITROS9))/bin:$$PATH

nitros9netd0.dsk: $(NITROS9)/.fetched $(wildcard $(PORT)/* $(PORT)/*/*)
	mkdir -p $(BUILDNET)
	$(RECIPENET)

# NitrOS-9 Level 2 for the MC6829 MMUs (I MMU), for the bootstrap
# nitros9l2.s19: ../mc6809/nitros9l2/ assembled with CPU=6309, the
# fetched kernel with its kernel.patch in $(NITROS9)/buildl2_6309/kernel.
# `make nitros9l2` makes the disks.
nitros9l2: nitros9l2d0.dsk nitros9l2d1.dsk

nitros9l2-dsk: nitros9l2

PORTL2 = $(abspath ../mc6809/nitros9l2)
BUILDL2 = $(NITROS9)/buildl2_6309
KERNDIR = $(abspath $(BUILDL2))/kernel
RECIPEL2 = SOURCE_DATE_EPOCH=1795613622 $(MAKE) -C $(BUILDL2) \
	-f $(PORTL2)/recipe.mak CPU=6309 NITROS9DIR=$(abspath $(NITROS9))/nitros9 \
	PORTDIR=$(PORTL2) KERNDIR=$(KERNDIR) OUT=$(CURDIR) \
	PATH=$(abspath $(NITROS9))/bin:$$PATH

nitros9l2d0.dsk nitros9l2d1.dsk &: $(NITROS9)/.fetched \
		$(wildcard $(PORTL2)/* $(PORTL2)/*/* $(PORT)/* $(PORT)/*/*)
	ln -sfn ../../../nitros9l2 $(NITROS9)/nitros9/level2/bionicl2
	rm -rf $(KERNDIR)
	mkdir -p $(BUILDL2)
	cp -r $(NITROS9)/nitros9/level2/modules/kernel $(KERNDIR)
	patch -s -d $(BUILDL2) -p1 < $(PORTL2)/kernel.patch
	$(RECIPEL2)

clean:
	-rm -f *.lst *.s19

# What is not in the repository: the disks and the build; the fetch
# is ../mc6809's, and so is its distclean.
distclean:
	-rm -f *.dsk
	-rm -rf $(BUILD) $(BUILDNET) $(BUILDL2)

include ../deps.mk
