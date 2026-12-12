ASM=asm

.PHONY: clean distclean nitros9 nitros9-dsk nitros9net nitros9net-dsk \
	nitros9l2 nitros9l2-dsk

# The samples and NitrOS-9's bootstraps; their disks are `make nitros9`
# and `make nitros9l2`.
all: echo.s19 echoir.s19 echoitr.s19 arith.s19 mandelbrot.s19 \
     fmandel_mc6839.s19 mc6839.s19 hc11fp.s19 fmandel_ffp.s19 ffp.s19 \
     mc6x09.s19 nitros9.s19 mc6829.s19 nitros9l2.s19

%.s19:	%.asm
	$(ASM) -l $*.lst -o $@ $<

# fmandel's image split in two: fmandel_mc6839.s19, the program, and
# mc6839.s19, the floating-point ROM at 4000, loaded like a ROM.
# hc11fp.s19, HC11FP behind the MC6839 interface, loads there in its
# place.
fmandel_mc6839.s19 mc6839.s19 &: fmandel_mc6839.asm
	$(ASM) -l fmandel_mc6839.lst -o fmandel_mc6839.all fmandel_mc6839.asm
	awk '!/^S1/ || substr($$0, 5, 4) < "4000" || substr($$0, 5, 4) >= "FF00"' \
	    fmandel_mc6839.all > fmandel_mc6839.s19
	awk '/^S1/ && substr($$0, 5, 4) >= "4000" && substr($$0, 5, 4) < "FF00"' \
	    fmandel_mc6839.all > mc6839.s19
	rm -f fmandel_mc6839.all

# NitrOS-9 Level 1's disks for the bootstrap nitros9.s19: the system
# from the NitrOS-9 Project's sources with the port in nitros9/, its
# kernel track and OS9Boot on /DD. nitros9-fetch.py downloads the
# sources, LWTOOLS and ToolShed into $(NITROS9)/, once, and builds
# LWTOOLS there. `make nitros9` makes the disks.
NITROS9 ?= nitros9.fetch

nitros9: nitros9d0.dsk nitros9d1.dsk

# `make nitros9-dsk` makes them, and `make -C .. sync-sd
# CARD=<card> DISKS=1` puts them in mc6809/ on an SD card.
nitros9-dsk: nitros9

FETCH = ../../debugger/mc6809/tools/nitros9-fetch.py

$(NITROS9)/.fetched: $(FETCH)
	$(FETCH) $(NITROS9) nitros9

# nitros9/recipe.mak builds in $(NITROS9)/build with NitrOS-9's own
# rules and the fetched tools; these two are its products. The date
# stamped into the disks is the fetched commit's, so a rebuild makes
# the same bytes.
PORT = $(CURDIR)/nitros9
RECIPE = SOURCE_DATE_EPOCH=1795613622 $(MAKE) -C $(NITROS9)/build \
	-f $(PORT)/recipe.mak NITROS9DIR=$(CURDIR)/$(NITROS9)/nitros9 \
	PORTDIR=$(PORT) OUT=$(CURDIR) PATH=$(CURDIR)/$(NITROS9)/bin:$$PATH

nitros9d0.dsk nitros9d1.dsk &: $(NITROS9)/.fetched \
		$(wildcard nitros9/* nitros9/*/*)
	mkdir -p $(NITROS9)/build
	$(RECIPE)

# NitrOS-9 Level 1 on the network: the same port built with NET=1 in
# $(NITROS9)/buildnet makes nitros9netd0.dsk, a /DD that nitros9.s19
# boots as it does nitros9d0.dsk. `make nitros9net` makes it.
nitros9net: nitros9netd0.dsk

nitros9net-dsk: nitros9net

RECIPENET = SOURCE_DATE_EPOCH=1795613622 $(MAKE) -C $(NITROS9)/buildnet \
	-f $(PORT)/recipe.mak NITROS9DIR=$(CURDIR)/$(NITROS9)/nitros9 \
	PORTDIR=$(PORT) OUT=$(CURDIR) NET=1 PATH=$(CURDIR)/$(NITROS9)/bin:$$PATH

nitros9netd0.dsk: $(NITROS9)/.fetched $(wildcard nitros9/* nitros9/*/*)
	mkdir -p $(NITROS9)/buildnet
	$(RECIPENET)

# NitrOS-9 Level 2 for the MC6829 MMUs (I MMU), for the bootstrap
# nitros9l2.s19: the port in nitros9l2/, linked as level2/bionicl2 in
# the fetched tree, and the fetched kernel with nitros9l2/kernel.patch
# in $(NITROS9)/buildl2/kernel. `make nitros9l2` makes the disks.
nitros9l2: nitros9l2d0.dsk nitros9l2d1.dsk

nitros9l2-dsk: nitros9l2

PORTL2 = $(CURDIR)/nitros9l2
KERNDIR = $(CURDIR)/$(NITROS9)/buildl2/kernel
RECIPEL2 = SOURCE_DATE_EPOCH=1795613622 $(MAKE) -C $(NITROS9)/buildl2 \
	-f $(PORTL2)/recipe.mak NITROS9DIR=$(CURDIR)/$(NITROS9)/nitros9 \
	PORTDIR=$(PORTL2) KERNDIR=$(KERNDIR) OUT=$(CURDIR) \
	PATH=$(CURDIR)/$(NITROS9)/bin:$$PATH

nitros9l2d0.dsk nitros9l2d1.dsk &: $(NITROS9)/.fetched \
		$(wildcard nitros9l2/* nitros9l2/*/* nitros9/* nitros9/*/*)
	ln -sfn ../../../nitros9l2 $(NITROS9)/nitros9/level2/bionicl2
	rm -rf $(KERNDIR)
	mkdir -p $(dir $(KERNDIR))
	cp -r $(NITROS9)/nitros9/level2/modules/kernel $(KERNDIR)
	patch -s -d $(dir $(KERNDIR)) -p1 < nitros9l2/kernel.patch
	$(RECIPEL2)

clean:
	-rm -f *.lst *.s19

# What is not in the repository: the disks and the sources and tools
# the fetch downloaded; the samples' outputs are `make clean`.
distclean:
	-rm -f *.dsk
	-rm -rf $(NITROS9)

include ../deps.mk
