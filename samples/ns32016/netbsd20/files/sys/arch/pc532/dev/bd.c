/*	$NetBSD$	*/

/*
 * The board's block disk: 512-byte blocks, copied at once by the host.
 * No label: partitions a (file system), b (swap) and c are the whole disk.
 */

#include <sys/cdefs.h>
__KERNEL_RCSID(0, "$NetBSD$");

#include <sys/param.h>
#include <sys/systm.h>
#include <sys/buf.h>
#include <sys/conf.h>
#include <sys/device.h>
#include <sys/disk.h>
#include <sys/disklabel.h>
#include <sys/fcntl.h>
#include <sys/ioctl.h>
#include <sys/proc.h>
#include <sys/stat.h>

#include <uvm/uvm_extern.h>

#include <machine/autoconf.h>
#include <machine/cpu.h>
#include <machine/icu.h>

#define	BD_READ		1
#define	BD_WRITE	2

struct bd_softc {
	struct device sc_dev;
	struct disk sc_dk;
	u_int sc_size;		/* blocks */
};

static int	bd_match __P((struct device *, struct cfdata *, void *));
static void	bd_attach __P((struct device *, struct device *, void *));
static void	bd_label __P((struct bd_softc *));
static int	bd_io __P((int, int, u_int, paddr_t, int));

CFATTACH_DECL(bd, sizeof(struct bd_softc),
    bd_match, bd_attach, NULL, NULL);

extern struct cfdriver bd_cd;

dev_type_open(bdkopen);
dev_type_close(bdkclose);
dev_type_read(bdkread);
dev_type_write(bdkwrite);
dev_type_ioctl(bdkioctl);
dev_type_strategy(bdkstrategy);
dev_type_dump(bdkdump);
dev_type_size(bdksize);

const struct bdevsw bd_bdevsw = {
	bdkopen, bdkclose, bdkstrategy, bdkioctl, bdkdump, bdksize, D_DISK
};

const struct cdevsw bd_cdevsw = {
	bdkopen, bdkclose, bdkread, bdkwrite, bdkioctl,
	nostop, notty, nopoll, nommap, nokqfilter, D_DISK
};

static struct dkdriver bd_dkdriver = { bdkstrategy };

static int bd_bounce[DEV_BSIZE / sizeof(int)];

#define	bd_softc(dev)	((struct bd_softc *)(DISKUNIT(dev) < bd_cd.cd_ndevs ? \
			 bd_cd.cd_devs[DISKUNIT(dev)] : NULL))

static int
bd_match(struct device *parent, struct cfdata *cf, void *aux)
{
	return (cf->cf_unit < 4 && (IOB(DISK_MOUNTED) & (1 << cf->cf_unit)));
}

static void
bd_attach(struct device *parent, struct device *self, void *aux)
{
	struct bd_softc *sc = (struct bd_softc *)self;

	IOB(DISK_UNIT) = self->dv_unit;
	sc->sc_size = IOD(DISK_SIZE);
	printf(": %u blocks\n", sc->sc_size);
	sc->sc_dk.dk_name = self->dv_xname;
	sc->sc_dk.dk_driver = &bd_dkdriver;
	disk_attach(&sc->sc_dk);
	bd_label(sc);
}

static void
bd_label(struct bd_softc *sc)
{
	struct disklabel *lp = sc->sc_dk.dk_label;
	int i;

	memset(lp, 0, sizeof(*lp));
	lp->d_magic = lp->d_magic2 = DISKMAGIC;
	lp->d_type = DTYPE_LD;
	strncpy(lp->d_typename, "bionic", sizeof(lp->d_typename));
	lp->d_secsize = DEV_BSIZE;
	lp->d_nsectors = 32;
	lp->d_ntracks = 64;
	lp->d_secpercyl = 32 * 64;
	lp->d_ncylinders = howmany(sc->sc_size, lp->d_secpercyl);
	lp->d_secperunit = sc->sc_size;
	lp->d_rpm = 3600;
	lp->d_interleave = 1;
	lp->d_npartitions = 3;
	for (i = 0; i < 3; i++)
		lp->d_partitions[i].p_size = sc->sc_size;
	lp->d_partitions[0].p_fstype = FS_BSDFFS;
	lp->d_partitions[0].p_fsize = 1024;
	lp->d_partitions[0].p_frag = 8;
	lp->d_partitions[1].p_fstype = FS_SWAP;
	lp->d_checksum = dkcksum(lp);
}

/*
 * Copy count blocks at once. The board holds the CPU meanwhile.
 */
static int
bd_io(int unit, int cmd, u_int block, paddr_t pa, int count)
{
	int error;

	di();
	IOB(DISK_UNIT) = unit;
	IOB(DISK_COUNT) = count;
	IOD(DISK_BLOCK) = block;
	IOD(DISK_DMA) = pa;
	IOB(DISK_COMMAND) = cmd;
	error = IOB(DISK_COMMAND);
	ei();
	return (error ? EIO : 0);
}

int
bdkopen(dev_t dev, int flag, int fmt, struct proc *p)
{
	struct bd_softc *sc = bd_softc(dev);
	int part = DISKPART(dev);

	if (sc == NULL || part >= sc->sc_dk.dk_label->d_npartitions)
		return (ENXIO);
	if (fmt == S_IFCHR)
		sc->sc_dk.dk_copenmask |= 1 << part;
	else
		sc->sc_dk.dk_bopenmask |= 1 << part;
	sc->sc_dk.dk_openmask = sc->sc_dk.dk_copenmask | sc->sc_dk.dk_bopenmask;
	return (0);
}

int
bdkclose(dev_t dev, int flag, int fmt, struct proc *p)
{
	struct bd_softc *sc = bd_softc(dev);
	int part = DISKPART(dev);

	if (fmt == S_IFCHR)
		sc->sc_dk.dk_copenmask &= ~(1 << part);
	else
		sc->sc_dk.dk_bopenmask &= ~(1 << part);
	sc->sc_dk.dk_openmask = sc->sc_dk.dk_copenmask | sc->sc_dk.dk_bopenmask;
	return (0);
}

void
bdkstrategy(struct buf *bp)
{
	struct bd_softc *sc = bd_softc(bp->b_dev);
	int unit = DISKUNIT(bp->b_dev), cmd, n, left, s;
	u_int block;
	vaddr_t va;
	paddr_t pa;

	if (bp->b_blkno < 0 || (bp->b_bcount % DEV_BSIZE) != 0) {
		bp->b_error = EINVAL;
		goto bad;
	}
	if (bp->b_bcount == 0)
		goto done;
	if (bounds_check_with_label(&sc->sc_dk, bp, 1) <= 0)
		goto done;

	s = splbio();
	disk_busy(&sc->sc_dk);
	cmd = (bp->b_flags & B_READ) ? BD_READ : BD_WRITE;
	block = bp->b_blkno;
	va = (vaddr_t)bp->b_data;
	for (left = bp->b_bcount; left > 0; left -= n) {
		pa = vtophys(va);
		n = PAGE_SIZE - (va & PGOFSET);
		if (n >= DEV_BSIZE) {
			n = min(n, left) & ~(DEV_BSIZE - 1);
			bp->b_error = bd_io(unit, cmd, block, pa,
			    n / DEV_BSIZE);
		} else {
			/* A block across two pages. */
			n = DEV_BSIZE;
			if (cmd == BD_WRITE)
				memcpy(bd_bounce, (void *)va, n);
			bp->b_error = bd_io(unit, cmd, block,
			    vtophys((vaddr_t)bd_bounce), 1);
			if (cmd == BD_READ)
				memcpy((void *)va, bd_bounce, n);
		}
		if (bp->b_error)
			break;
		va += n;
		block += n / DEV_BSIZE;
	}
	disk_unbusy(&sc->sc_dk, bp->b_bcount - left, cmd == BD_READ);
	splx(s);
	if (bp->b_error)
		goto bad;
	bp->b_resid = 0;
	biodone(bp);
	return;
bad:
	bp->b_flags |= B_ERROR;
done:
	bp->b_resid = bp->b_bcount;
	biodone(bp);
}

int
bdkread(dev_t dev, struct uio *uio, int flag)
{
	return (physio(bdkstrategy, NULL, dev, B_READ, minphys, uio));
}

int
bdkwrite(dev_t dev, struct uio *uio, int flag)
{
	return (physio(bdkstrategy, NULL, dev, B_WRITE, minphys, uio));
}

int
bdkioctl(dev_t dev, u_long cmd, caddr_t data, int flag, struct proc *p)
{
	struct bd_softc *sc = bd_softc(dev);
	struct disklabel *lp = sc->sc_dk.dk_label;

	switch (cmd) {
	case DIOCGDINFO:
	case DIOCGDEFLABEL:
		*(struct disklabel *)data = *lp;
		return (0);
	case DIOCGPART:
		((struct partinfo *)data)->disklab = lp;
		((struct partinfo *)data)->part =
		    &lp->d_partitions[DISKPART(dev)];
		return (0);
	case DIOCWLABEL:
		return (0);
	}
	return (ENOTTY);
}

int
bdksize(dev_t dev)
{
	struct bd_softc *sc = bd_softc(dev);

	if (sc == NULL || DISKPART(dev) >= sc->sc_dk.dk_label->d_npartitions ||
	    sc->sc_dk.dk_label->d_partitions[DISKPART(dev)].p_fstype != FS_SWAP)
		return (-1);
	return (sc->sc_size);
}

int
bdkdump(dev_t dev, daddr_t blkno, caddr_t va, size_t size)
{
	return (ENXIO);
}
