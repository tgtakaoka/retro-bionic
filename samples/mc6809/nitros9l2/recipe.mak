# NitrOS-9 Level 2 for the Bionic MC6809 boards with the MC6829 MMUs:
# a recipe in NitrOS-9's own make dialect, run by samples/mc6809/
# Makefile's `make nitros9l2` from the fetched tree's buildl2 directory
# with NITROS9DIR, PORTDIR and KERNDIR set:
#
#   make -f $(PORTDIR)/recipe.mak NITROS9DIR=... PORTDIR=... KERNDIR=... OUT=...
#
# The kernel is the Pico-Thing's Level 2 kernel with the MC6829's code
# where it touches the hardware: KERNDIR holds level2/modules/kernel
# with kernel.patch applied, found before the fetched one. OS9Boot is
# laid out as the Pico-Thing's: the modules, padded to whole pages and
# a gap so they end at $E000, then Krn padded from Bt.Start ($E800) to
# Bt.End ($FC00); the bootstrap nitros9l2.s19 loads it there.
#
# It makes OUT/nitros9l2d0.dsk, /DD with OS9Boot, CMDS, SYS, the startup
# and FMANDEL, a BASIC09 program, and OUT/nitros9l2d1.dsk, an empty /D1.
#
# The network is DriveWire's virtual channels, /N and /N1-/N4, on the
# second ACIA, which scripts/bionic-net.py --drivewire serves as an IP
# host; the clock comes from there too. Its commands, patches and
# inetd.conf are the Level 1 port's, NETDIR.
#
# This file is part of NitrOS-9's Bionic port and is distributed under
# the GNU General Public License version 2, like NitrOS-9 itself.

PORT = bionicl2
CPU ?= 6809
LEVEL = 2
MACHINE = Bionic MC6809 MC6829
RECIPE = bionicl2
MODDIR = .mods
# The patched kernel first, then the Level 1 port's shared modules.
vpath %.asm $(KERNDIR)
include $(NITROS9DIR)/recipes/rules.mak
vpath %.asm $(L1D)/bionic/modules

ifeq ($(CPU),6309)
AFLAGS += -DH6309=1
endif

# The Level 1 port's commands, halt and the network's, and its patches.
NETDIR = $(PORTDIR)/../nitros9
vpath %.as $(NETDIR)/cmds

# Upstream commands with a patch of ours, cmds/NAME.patch: telnet ends a
# line with CR LF, as RFC 854 asks, and inetd keeps its debugging prints,
# and the lines it hears, off the console.
PATCHED = telnet inetd
patched/%.as: $(L1CD)/%.as $(NETDIR)/cmds/%.patch
	mkdir -p patched
	cp $< $@
	patch -s $@ < $(NETDIR)/cmds/$*.patch
$(addprefix $(OBJDIR)/,$(addsuffix .o,$(PATCHED))): $(OBJDIR)/%.o: \
		patched/%.as | $(OBJDIR)
	$(ASM) $(AFLAGS) $< $(ASOUT)$@

# dwio with modules/dwinit_picothing.patch: DWInit drops what ACIA2 held
# from before the reset. Copies of dwio.asm and dwinit.asm beside it
# find the patched one first.
patched/dwinit/dwinit_picothing.asm: $(L1MD)/dwinit/dwinit_picothing.asm \
		$(NETDIR)/modules/dwinit_picothing.patch
	mkdir -p patched/dwinit
	cp $< $@
	patch -s $@ < $(NETDIR)/modules/dwinit_picothing.patch
patched/dwio.asm patched/dwinit.asm: patched/%.asm: $(L1MD)/%.asm
	mkdir -p patched
	cp $< $@
$(MODDIR)/dwio: patched/dwio.asm patched/dwinit.asm \
		patched/dwinit/dwinit_picothing.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@

# clock2_dw with modules/clock2_dw.patch: SetTime returns no stray
# carry, so F$STime succeeds.
patched/clock2_dw.asm: $(L1MD)/clock2_dw.asm $(NETDIR)/modules/clock2_dw.patch
	mkdir -p patched
	cp $< $@
	patch -s $@ < $(NETDIR)/modules/clock2_dw.patch
$(MODDIR)/clock2_dw: patched/clock2_dw.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@

OUT ?= .
PORTDIR ?= $(L2PD)

# The Pico-Thing's kernel paths, the MC6829's code where they touch the
# hardware; modules test these before their defsfile.
AFLAGS += -Dpicothing=1 -Dmc6829=1
AFLAGS += -I. -I$(L2PD) -I$(L2PD)/defs -I$(KERNDIR) -I$(L2PMD) -I$(L2MD) \
	-I$(L2MD)/kernel -I$(L1MD)/kernel -I$(L1MD)
ifeq ($(CPU),6309)
LFLAGS += -L$(LIBDIR) -lnos96309l2 -lnet -lalib
LIB_NAMES = libnos96309l2.a libnet.a libalib.a
else
LFLAGS += -L$(LIBDIR) -lnos96809l2 -lnet -lalib
LIB_NAMES = libnos96809l2.a libnet.a libalib.a
endif

RBF = rbf rbbionic ddd0 d0 d1 d2 d3
SCF = scf sc6850 term
DW = dwio scdwv n_scdwv.dd n1_scdwv.dd n2_scdwv.dd n3_scdwv.dd n4_scdwv.dd
PIPE = pipeman piper pipe
CLOCK = clock clock2_dw
BOOTFILE = krnp2 krnp3_perr krnp4_bionic init ioman $(RBF) $(SCF) $(DW) \
	$(PIPE) $(CLOCK) sysgo

SHELLMODS = shellplus echo iniz link load save unlink
CMDS = asm attr backup binex build cmp copy date dcheck debug ded deiniz \
	del deldir devs dir dirsort disasm display dmem dmode dsave dump echo \
	edit error exbin format free grep help ident iniz irqs link list load \
	login makdir mdir merge mfree mmap modpatch more padrom park pmap \
	proc procs printerr prompt pwd pxd rename save setime sleep smap tee \
	tmode touch tsmon unlink verify xmode shell basic09 runb \
	inetd telnet nslookup sntp halt

# BASIC09 and RunB for the CPU, as the Level 1 port builds them.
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

STARTUP = $(PORTDIR)/startup
SYS_FILES = $(L1D)/sys/errmsg $(L2D)/sys/motd $(L1D)/sys/password \
	$(NETDIR)/inetd.conf

# The images: /DD of 32768 sectors, /D1 of 16384, as the debugger's
# os9-8m and os9-4m formats have them, formatted as single-sided disks
# of 128 sectors a track, as rbbdesc describes them.
FORMAT_GEOMETRY = -ss -dd -st128 -sz128 -i1 -q
DD_IMAGE = $(OUT)/nitros9l2d0.dsk
D1_IMAGE = $(OUT)/nitros9l2d1.dsk

all:
	$(MAKE) -f $(PORTDIR)/recipe.mak libs
	$(MAKE) -f $(PORTDIR)/recipe.mak $(DD_IMAGE) $(D1_IMAGE)

include $(NITROS9DIR)/recipes/libs.mak

# Krn from Bt.Start to Bt.End; the rest below $E000, whole pages, then
# the gap up to Krn: the fixed window $E000-$FFFF holds only Krn.
BT_MAX = 0xBC00
KRN_SLOT = 0x1400
WIN_GAP = 0x800
krnslot: $(MODDIR)/krn
	@KRN=$$(wc -c <$<) ; \
	if [ $$KRN -gt $$(($(KRN_SLOT))) ] ; then \
		echo "krn is $$KRN bytes; it must fit $$(($(KRN_SLOT)))" ; \
		exit 1 ; \
	fi
	cp $< $@
	$(PADROM) $$(($(KRN_SLOT))) $@

bootfile: $(addprefix $(MODDIR)/,$(BOOTFILE)) krnslot
	$(MERGE) $(addprefix $(MODDIR)/,$(BOOTFILE)) >$@
	$(PADROM) -b $$(( ($$(wc -c <$@) + 255) / 256 * 256 )) $@
	$(PADROM) $$(( $$(wc -c <$@) + $(WIN_GAP) )) $@
	cat krnslot >>$@
	@SIZE=$$(wc -c <$@) ; \
	if [ $$SIZE -gt $$(($(BT_MAX))) ] ; then \
		echo "bootfile is $$SIZE bytes; it must be at most $$(($(BT_MAX)))" ; \
		rm -f $@ ; exit 1 ; \
	fi

$(DD_IMAGE): bootfile $(addprefix $(MODDIR)/,$(CMDS)) $(STARTUP) $(SYS_FILES) \
		$(FMANDEL) $(PORTDIR)/recipe.mak
	$(RM) $@
	$(OS9FORMAT) -t256 $(FORMAT_GEOMETRY) $@ -n"NitrOS-9/$(CPU) Level $(LEVEL)"
	$(OS9GEN) $@ -b=bootfile
	$(MAKDIR) $@,CMDS
	$(MAKDIR) $@,SYS
	$(OS9COPY) $(addprefix $(MODDIR)/,$(CMDS)) $@,CMDS
	$(OS9ATTR_EXEC) $(foreach file,$(CMDS),$@,CMDS/$(file))
	$(CPL) $(SYS_FILES) $@,SYS
	$(OS9ATTR_TEXT) $(foreach file,$(SYS_FILES),$@,SYS/$(notdir $(file)))
	$(CPL) $(STARTUP) $@,startup
	$(OS9ATTR_TEXT) $@,startup
	$(CPL) $(FMANDEL) $@,fmandel.b09
	$(OS9ATTR_TEXT) $@,fmandel.b09

$(D1_IMAGE):
	$(RM) $@
	$(OS9FORMAT) -t128 $(FORMAT_GEOMETRY) $@ -n"NitrOS-9 user disk"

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
$(MODDIR)/pwd: pd.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@ -DPWD=1
$(MODDIR)/pxd: pd.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@ -DPXD=1
$(MODDIR)/tmode: xmode.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@ -DTMODE=1
$(MODDIR)/xmode: xmode.asm | $(MODDIR)
	$(AS) $(AFLAGS) $< $(ASOUT)$@ -DXMODE=1
# SysGo takes NitrOS-9's own path, chaining into Shell on the console,
# not the Pico-Thing's into TSMon: TSMon's 2 pages are less than the
# stack SysGo chains from, which F$Chain's F$Mem refuses (E$DelSP).
$(MODDIR)/sysgo: sysgo.asm | $(MODDIR)
	$(AS) $(filter-out -Dpicothing=1,$(AFLAGS)) $< $(ASOUT)$@
# Init names the machine by the port; this one isn't the Pico-Thing.
$(MODDIR)/init: init.asm | $(MODDIR)
	$(AS) $(filter-out -Dpicothing=1,$(AFLAGS)) $< $(ASOUT)$@
# The shell is a merged pack in /DD/CMDS, which sysgo starts.
$(MODDIR)/shell: $(addprefix $(MODDIR)/,$(SHELLMODS)) | $(MODDIR)
	$(MERGE) $(addprefix $(MODDIR)/,$(SHELLMODS)) >$@

clean:
	$(RM) -r $(MODDIR) $(OBJDIR) $(LIBDIR) patched
	$(RM) krnslot bootfile $(DD_IMAGE) $(D1_IMAGE)

.PHONY: all clean
