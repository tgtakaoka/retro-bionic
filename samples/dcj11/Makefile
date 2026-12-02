ASM=asm

.PHONY: clean distclean unix_v6 unix_v6-dsk unix_v7 unix_v7-dsk bsd211 bsd211-dsk \
	bsd211_net bsd211_net-dsk

# The samples and the systems' boot loaders; their disks are
# `make unix_v6`, `make unix_v7`, `make bsd211` and `make bsd211_net`.
all: mandelbrot.hex fmandel.hex dmandel.hex clock.hex rh70.hex unix_v6.hex unix_v7.hex \
	bsd211.hex bsd211_net.hex

%.hex:	%.asm
	$(ASM) -l $*.lst -o $@ $<

# The simulator both systems install on, open-simh's PDP-11, which
# simh-fetch.py builds once into $(SIMH)/.
SIMH ?= simh.fetch
SIMHFETCH = ../../debugger/pdp11/tools/simh-fetch.py
PDP11 = $(SIMH)/open-simh/BIN/pdp11
$(SIMH)/.fetched: $(SIMHFETCH)
	$(SIMHFETCH) $(SIMH)

# `make <system>-dsk` makes a system's files, and `make -C .. sync-sd
# CARD=<card> DISKS=1` puts them in dcj11/ on an SD card.

# Unix V6 for L unix_v6.hex: the root, /usr/source and /usr/doc from
# the V6 distribution tape, which v6-fetch.py downloads once into
# $(V6)/, installed by v6-install.py typing V6's setup at the
# simulator's console, on an RP06 pack where hp.c's partitions 0-2
# start. `make unix_v6` fetches and installs.
V6 ?= unix_v6.fetch
V6FETCH = ../../debugger/pdp11/tools/v6-fetch.py
V6INSTALL = ../../debugger/pdp11/tools/v6-install.py
$(V6)/.fetched: $(V6FETCH)
	$(V6FETCH) $(V6)

unix_v6: unix_v6.hex unix_v6.dsk

unix_v6-dsk: unix_v6

# /usr/mandel holds fmandel.s for V6's as, in single precision, and
# dmandel.c for its cc, in double.
V6FILES = v6/fmandel.s ../arith/dmandel.c
unix_v6.dsk: $(V6)/.fetched $(SIMH)/.fetched $(V6INSTALL) $(V6FILES)
	$(V6INSTALL) $(PDP11) $(V6) $@ $(V6FILES)

# Unix V7 for L unix_v7.hex: v7-fetch.py fetches the distribution tape
# once into $(V7)/, and v7-install.py types V7's setup at the
# simulator's console onto an RP06. `make unix_v7` fetches and installs.
V7 ?= unix_v7.fetch
V7FETCH = ../../debugger/pdp11/tools/v7-fetch.py
V7INSTALL = ../../debugger/pdp11/tools/v7-install.py
$(V7)/.fetched: $(V7FETCH)
	$(V7FETCH) $(V7)

unix_v7: unix_v7.hex unix_v7.dsk

unix_v7-dsk: unix_v7

# /usr/mandel holds dmandel.f for V7's f77, in double precision.
V7FILES = v7/dmandel.f
unix_v7.dsk: $(V7)/.fetched $(SIMH)/.fetched $(V7INSTALL) $(V7FILES)
	$(V7INSTALL) $(PDP11) $(V7)/v7.tap $@ $(V7FILES)

# 2.11BSD for L bsd211.hex: bsd211-fetch.py fetches the tape once into
# $(BSD)/, and bsd211-install.py types the installation at the
# simulator's console. `make bsd211` fetches and installs.
BSD ?= bsd211.fetch
BSDFETCH = ../../debugger/pdp11/tools/bsd211-fetch.py
BSDINSTALL = ../../debugger/pdp11/tools/bsd211-install.py
$(BSD)/.fetched: $(BSDFETCH)
	$(BSDFETCH) $(BSD)

bsd211: bsd211.hex bsd211.dsk

bsd211-dsk: bsd211

# /usr/root holds dmandel.c for 2.11BSD's cc, whose floating point is
# double precision.
BSDFILES = ../arith/dmandel.c
bsd211.dsk: $(BSD)/.fetched $(SIMH)/.fetched $(BSDINSTALL) $(BSDFILES)
	$(BSDINSTALL) $(PDP11) $(BSD)/PL500.tap $@ $(BSDFILES)

# 2.11BSD on the network over the second DL11's SLIP line: the BIONIC
# kernel with TCP/IP, on a disk of its own, as autoconfig reads /unix
# alone.
# L bsd211_net.hex, the same loader, mounts it.
bsd211_net: bsd211_net.hex bsd211_net.dsk

bsd211_net-dsk: bsd211_net

bsd211_net.hex: bsd211.hex
	cp bsd211.hex $@

bsd211_net.dsk: $(BSD)/.fetched $(SIMH)/.fetched $(BSDINSTALL) $(BSDFILES)
	$(BSDINSTALL) --net $(PDP11) $(BSD)/PL500.tap $@ $(BSDFILES)

clean:
	-rm -f *.lst *.hex

# What is not in the repository: the disks and their install logs, the
# tapes and the simulator the fetch tools downloaded and built.
distclean:
	-rm -f *.dsk *.dsk.*
	-rm -rf $(SIMH) $(V6) $(V7) $(BSD)

include ../deps.mk
