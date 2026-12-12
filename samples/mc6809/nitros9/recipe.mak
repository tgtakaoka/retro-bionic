# NitrOS-9 Level 1 for the Bionic MC6809 boards: a recipe in NitrOS-9's
# own make dialect, run by samples/mc6809/Makefile's `make nitros9` from
# the fetched tree's build directory with NITROS9DIR and PORTDIR set:
#
#   make -f $(PORTDIR)/recipe.mak NITROS9DIR=... PORTDIR=... OUT=...
#
# BASIC09 and RunB, from the fetched nitros9-languages, go in CMDS, and
# FMANDEL, a BASIC09 program, in the root.
#
# It makes OUT/nitros9d0.dsk, /DD with the kernel track on track 34,
# OS9Boot, CMDS, SYS and the startup, which the bootstrap nitros9.s19
# boots; and OUT/nitros9d1.dsk, an empty /D1. CPU=6309 makes the HD6309
# system, which samples/hd6309/Makefile asks for.
#
# NET=1 makes OUT/nitros9netd0.dsk instead, the system on the network:
# DriveWire's virtual channels, /N and /N1-/N4, on the second ACIA, which
# scripts/bionic-net.py --drivewire serves as an IP host, the clock from
# there too, and inetd, telnet, nslookup and sntp.
#
# This file is part of NitrOS-9's Bionic port and is distributed under
# the GNU General Public License version 2, like NitrOS-9 itself.

PORT = bionic
CPU ?= 6809
LEVEL = 1
MACHINE = Bionic MC6809
RECIPE = bionic
MODDIR = .mods
include $(NITROS9DIR)/recipes/rules.mak

# CPU=6309 builds the HD6309 system: the modules with 6309 code take it,
# REL switches to native mode, and the startup names the chip.
ifeq ($(CPU),6309)
AFLAGS += -DH6309=1
STARTUP = $(PORTDIR)/startup_6309
else
STARTUP = $(PORTDIR)/startup
endif

OUT ?= .
PORTDIR ?= $(L1PD)

AFLAGS += -I$(L1PD) -I$(L1PD)/defs -I$(L1PMD) -I$(L1MD)/kernel -I$(L1MD)
LFLAGS += -L $(LIBDIR) -lcoco -lnet -lalib

# Upstream commands with a patch of ours, cmds/NAME.patch: telnet ends a
# line with CR LF, as RFC 854 asks, and inetd keeps its debugging prints,
# and the lines it hears, off the console.
PATCHED = telnet inetd
patched/%.as: $(L1CD)/%.as $(PORTDIR)/cmds/%.patch
	mkdir -p patched
	cp $< $@
	patch -s $@ < $(PORTDIR)/cmds/$*.patch
$(addprefix $(OBJDIR)/,$(addsuffix .o,$(PATCHED))): $(OBJDIR)/%.o: \
		patched/%.as | $(OBJDIR)
	$(ASM) $(AFLAGS) $< $(ASOUT)$@

# dwio for the second ACIA, as the Pico-Thing's, with
# modules/dwinit_picothing.patch: DWInit drops what the ACIA held from
# before the reset. Copies of dwio.asm and dwinit.asm beside it find the
# patched one first.
patched/dwinit/dwinit_picothing.asm: $(L1MD)/dwinit/dwinit_picothing.asm \
		$(PORTDIR)/modules/dwinit_picothing.patch
	mkdir -p patched/dwinit
	cp $< $@
	patch -s $@ < $(PORTDIR)/modules/dwinit_picothing.patch
patched/dwio.asm patched/dwinit.asm: patched/%.asm: $(L1MD)/%.asm
	mkdir -p patched
	cp $< $@
$(MODDIR)/dwio: patched/dwio.asm patched/dwinit.asm \
		patched/dwinit/dwinit_picothing.asm | $(MODDIR)
	$(AS) $(AFLAGS) -Dpicothing=1 $< $(ASOUT)$@

# clock2_dw with modules/clock2_dw.patch: SetTime returns no stray
# carry, so F$STime succeeds.
patched/clock2_dw.asm: $(L1MD)/clock2_dw.asm $(PORTDIR)/modules/clock2_dw.patch
	mkdir -p patched
	cp $< $@
	patch -s $@ < $(PORTDIR)/modules/clock2_dw.patch
$(MODDIR)/clock2_dw: patched/clock2_dw.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@

# krn with modules/fnproc.patch: the RTI frame into a signal intercept
# carries E and F in native mode. A copy of the kernel's sources beside
# it finds the patched one first.
patched/kernel/krn.asm: $(L1MD)/kernel/krn.asm $(PORTDIR)/modules/fnproc.patch
	rm -rf patched/kernel
	mkdir -p patched
	cp -r $(L1MD)/kernel patched/kernel
	patch -s patched/kernel/fnproc.asm < $(PORTDIR)/modules/fnproc.patch
$(MODDIR)/krn: patched/kernel/krn.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@

# The kernel track, 18 sectors: the modules for Krn.Start ($E000) in
# the first 17, REL with the hardware vectors for $FF00 in the last, as
# the bootstrap loads them.
KERNEL_TRACK = krn krnp2 init boot_bionic
KERNEL_BYTES = 4352

RBF = rbf rbbionic ddd0 d0 d1 d2 d3
SCF = scf sc6850 term
PIPE = pipeman piper pipe
CLOCK = clock_bionic clock2_soft
BOOTMODS = ioman $(RBF) $(SCF) $(DW) $(PIPE) $(CLOCK) sysgo_dd shell_21
CMDS = $(STDCMDS) basic09 runb halt

# BASIC09 and RunB for the CPU, built by basic09-build.py from Microware's
# six source files in the fetched nitros9-languages.
B09LANG = $(NITROS9DIR)/../languages
B09SRC = $(B09LANG)/basic09/microware
B09BUILD ?= $(PORTDIR)/../../../debugger/mc6809/tools/basic09-build.py
ifeq ($(CPU),6309)
B09FLAGS = -DH6309=1
endif
$(MODDIR)/basic09: $(B09BUILD) | $(MODDIR)
	$(B09BUILD) $(B09SRC) $(DEFSDIR) basic09 $@ $(B09FLAGS)
$(MODDIR)/runb: $(B09BUILD) | $(MODDIR)
	$(B09BUILD) $(B09SRC) $(DEFSDIR) runb $@ $(B09FLAGS)

FMANDEL ?= $(PORTDIR)/../fmandel.b09

SYS_FILES = $(L1D)/sys/errmsg $(L1D)/sys/motd $(L1D)/sys/password
HELP_FILES = $(wildcard $(L1D)/sys/*.hp)

# The images: /DD of 32768 sectors, /D1 of 16384, as the debugger's
# os9-8m and os9-4m formats have them, formatted as single-sided disks
# of 128 sectors a track, as rbbdesc describes them.
FORMAT_GEOMETRY = -ss -dd -st128 -sz128 -i1 -q
DD_IMAGE = $(OUT)/nitros9d0.dsk
D1_IMAGE = $(OUT)/nitros9d1.dsk

ifeq ($(NET),1)
DW = dwio scdwv n_scdwv.dd n1_scdwv.dd n2_scdwv.dd n3_scdwv.dd n4_scdwv.dd
CLOCK = clock_bionic clock2_dw
CMDS += inetd telnet nslookup sntp
SYS_FILES += $(PORTDIR)/inetd.conf
ifeq ($(CPU),6309)
STARTUP = $(PORTDIR)/startup_net_6309
else
STARTUP = $(PORTDIR)/startup_net
endif
DD_IMAGE = $(OUT)/nitros9netd0.dsk
D1_IMAGE =
endif

all:
	$(MAKE) -f $(PORTDIR)/recipe.mak libs
	$(MAKE) -f $(PORTDIR)/recipe.mak $(DD_IMAGE) $(D1_IMAGE)

LIB_NAMES = libnos96809l1.a libnet.a libalib.a libcoco.a
include $(NITROS9DIR)/recipes/libs.mak

kerneltrack: $(addprefix $(MODDIR)/,$(KERNEL_TRACK)) $(MODDIR)/rel
	$(MERGE) $(addprefix $(MODDIR)/,$(KERNEL_TRACK)) > kernelmods
	test $$(wc -c < kernelmods) -le $(KERNEL_BYTES) || \
		{ echo "kernel modules over $(KERNEL_BYTES) bytes"; exit 1; }
	$(PADROM) $(KERNEL_BYTES) kernelmods
	$(MERGE) kernelmods $(MODDIR)/rel > $@

bootfile: $(addprefix $(MODDIR)/,$(BOOTMODS))
	$(MERGE) $^ > $@

# os9gen writes the kernel track on track 34 and OS9Boot first, before
# any file can take those sectors.
$(DD_IMAGE): kerneltrack bootfile $(addprefix $(MODDIR)/,$(CMDS)) $(STARTUP) $(SYS_FILES) \
		$(FMANDEL) $(PORTDIR)/recipe.mak
	$(RM) $@
	$(OS9FORMAT) -t256 $(FORMAT_GEOMETRY) $@ -n"NitrOS-9/$(CPU) Level $(LEVEL)"
	$(OS9GEN) $@ -t=kerneltrack -b=bootfile
	$(MAKDIR) $@,CMDS
	$(MAKDIR) $@,SYS
	$(OS9COPY) $(addprefix $(MODDIR)/,$(CMDS)) $@,CMDS
	$(OS9ATTR_EXEC) $(foreach file,$(CMDS),$@,CMDS/$(file))
	$(CPL) $(SYS_FILES) $(HELP_FILES) $@,SYS
	$(OS9ATTR_TEXT) $(foreach file,$(SYS_FILES) $(HELP_FILES),$@,SYS/$(notdir $(file)))
	$(CPL) $(STARTUP) $@,startup
	$(OS9ATTR_TEXT) $@,startup
	$(CPL) $(FMANDEL) $@,fmandel.b09
	$(OS9ATTR_TEXT) $@,fmandel.b09

ifneq ($(D1_IMAGE),)
$(D1_IMAGE):
	$(RM) $@
	$(OS9FORMAT) -t128 $(FORMAT_GEOMETRY) $@ -n"NitrOS-9 user disk"
endif

# Modules that need flags of their own.
$(MODDIR)/ddd0: rbbdesc.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@ -DDNum=0 -DDD=1
$(MODDIR)/d0: rbbdesc.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@ -DDNum=0
$(MODDIR)/d1: rbbdesc.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@ -DDNum=1
$(MODDIR)/d2: rbbdesc.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@ -DDNum=2
$(MODDIR)/d3: rbbdesc.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@ -DDNum=3
# DriveWire's channels: the wildcard /N, which takes the first free of
# /N1-/N4.
$(MODDIR)/n_scdwv.dd: scdwvdesc.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@ -DAddr=255
$(MODDIR)/n%_scdwv.dd: scdwvdesc.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@ -DAddr=$*
# No end-of-page pause: a terminal emulator scrolls back.
$(MODDIR)/term: term_sc6850.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@ -DPauses=0
$(MODDIR)/sysgo_dd: sysgo.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@ -DDD=1
$(MODDIR)/pwd: pd.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@ -DPWD=1
$(MODDIR)/pxd: pd.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@ -DPXD=1
$(MODDIR)/tmode: xmode.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@ -DTMODE=1
$(MODDIR)/xmode: xmode.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@ -DXMODE=1

clean:
	$(RM) -r $(MODDIR) $(OBJDIR) $(LIBDIR) patched
	$(RM) kernelmods kerneltrack bootfile buildinfo $(DD_IMAGE) $(D1_IMAGE)

.PHONY: all clean
