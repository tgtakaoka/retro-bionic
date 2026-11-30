# `make` lists what follows and each directory's `<os>-dsk` targets.
#
# `make sync-sd CARD=/run/media/$USER/<label>` copies each directory's
# loadable images (.hex, .s19, .s28, .s37, any case), the OS boot
# images `make <os>-dsk` built included, into <dir>/ on an SD card
# mounted on this host, where L and F find them; it writes only what
# differs. DELETE=1 also deletes everything else in those folders, the
# images samples/ lacks too, except the OS boot images and the disks;
# the card's other folders and files are not touched. DISKS=1 copies the built disk images the card lacks, so a
# card disk holding saved files stays; DISKS=new also replaces those
# that differ.

# Only the card's folders named after a samples/ directory.
FOLDERS = $(foreach d,$(wildcard */),--include='/$d')

# Disks a directory boots from another's, as its `<os>-dsk` makes them.
SHARED_DISKS = v30:i8080/cpm80a.dsk v30:i8080/cpm80b.dsk \
	       z180:z80/cpm80b.dsk \
	       z380:z180/cpm80a.dsk z380:z80/cpm80b.dsk

# What a directory's .gitignore names, its OS boot images and disks, is
# built only by `make <os>-dsk`; DELETE=1 never deletes it from the card.
PROTECT = $(foreach g,$(wildcard */.gitignore),\
	    $(foreach n,$(shell sed -e '/^[#!]/d' -e 's,^/,,' $g),--filter='P /$(dir $g)$n'))

# Neither bench files nor the OS downloads go on the card.
RSYNC = rsync -rt -O --modify-window=1 -m -i --exclude='bench/' \
	--exclude='*.fetch/'
IMAGES = $(foreach e,[hH][eE][xX] [sS]19 [sS]28 [sS]37,--include='/*/*.$e')
# DELETE=1 leaves a samples/ folder on the card holding only the images
# and its disks; the card's other folders and top files stay.
DELETE_ARGS = --delete --delete-excluded $(PROTECT) --filter='P /*/*.dsk'
DISK_RSYNC =$(RSYNC) $(if $(filter new,$(DISKS)),--checksum,--ignore-existing)

.PHONY: help sync-sd

help:
	@echo 'make sync-sd CARD=/run/media/$$USER/<label> [DELETE=1] [DISKS=1|new]'
	@echo '    copy the sample and OS images, and the built disks, onto a mounted card'
	@echo 'make -C <dir> <os>-dsk'
	@echo "    build an OS's boot image and disks on the host:"
	@grep -o '^[a-z0-9_]*-dsk:' */Makefile | sed 's,/Makefile:, ,;s,:$$,,' | \
	    awk '{ t[$$1] = t[$$1] " " $$2 } \
	        END { for (d in t) printf "        %-8s%s\n", d, t[d] }' | sort

# A udisks mount point of a vfat card, never a path inside another disk.
sync-sd:
	@case '$(CARD)' in /run/media/*|/media/*) ;; \
	    *) echo 'make sync-sd CARD=/run/media/$$USER/<label>' >&2; exit 1;; esac
	@test "$$(findmnt -n -M '$(CARD)' -o FSTYPE)" = vfat || \
	    { echo '$(CARD): not a mounted vfat card' >&2; exit 1; }
	$(RSYNC) --checksum $(if $(DELETE),$(DELETE_ARGS)) \
	    $(FOLDERS) $(IMAGES) $(if $(DELETE),--filter='P /*') \
	    --exclude='*' ./ '$(CARD)'/
ifneq ($(DISKS),)
	$(DISK_RSYNC) $(FOLDERS) --include='/*/*.dsk' --exclude='*' \
	    ./ '$(CARD)'/
	$(foreach d,$(SHARED_DISKS),$(if $(wildcard $(word 2,$(subst :, ,$d))),\
	    $(DISK_RSYNC) $(word 2,$(subst :, ,$d)) \
	        '$(CARD)'/$(word 1,$(subst :, ,$d))/;))
endif
