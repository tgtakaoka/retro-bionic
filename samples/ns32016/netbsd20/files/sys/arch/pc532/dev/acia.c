/*	$NetBSD$	*/

/*
 * MC6850 ACIAs: unit 0 is the console, unit 1 the line to the network.
 */

#include <sys/cdefs.h>
__KERNEL_RCSID(0, "$NetBSD$");

#include "sl.h"

#include <sys/param.h>
#include <sys/systm.h>
#include <sys/conf.h>
#include <sys/device.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/kernel.h>
#include <sys/proc.h>
#include <sys/tty.h>

#include <dev/cons.h>

#include <machine/autoconf.h>
#include <machine/cpu.h>
#include <machine/icu.h>

#define	ST_RDRF		0x01	/* receive data register full */
#define	ST_TDRE		0x02	/* transmit data register empty */
#define	ST_OVRN		0x20
#define	CT_RESET	0x03
#define	CT_8N1		0x15	/* divide by 16, 8 bits, no parity, 1 stop */
#define	CT_TIE		0x20	/* transmit interrupt */
#define	CT_RIE		0x80	/* receive interrupt */

#define	RXSIZE		256	/* a power of two */
#define	RXBURST		64	/* characters an interrupt */
#define	RXLOOKS		12
#define	PORTS		2

struct acia_softc {
	struct device sc_dev;
	struct tty *sc_tty;
};

static int	acia_match __P((struct device *, struct cfdata *, void *));
static void	acia_attach __P((struct device *, struct device *, void *));
static void	acia_intr __P((void *));
static void	acia_start __P((struct tty *));
static int	acia_param __P((struct tty *, struct termios *));

CFATTACH_DECL(acia, sizeof(struct acia_softc),
    acia_match, acia_attach, NULL, NULL);

extern struct cfdriver acia_cd;

dev_type_open(aciaopen);
dev_type_close(aciaclose);
dev_type_read(aciaread);
dev_type_write(aciawrite);
dev_type_ioctl(aciaioctl);
dev_type_stop(aciastop);
dev_type_tty(aciatty);
dev_type_poll(aciapoll);

const struct cdevsw acia_cdevsw = {
	aciaopen, aciaclose, aciaread, aciawrite, aciaioctl,
	aciastop, aciatty, aciapoll, nommap, ttykqfilter, D_TTY
};

cons_decl(acia);

#if NSL > 0
extern int slinput(int, struct tty *);
extern int slrun(const u_char *, int, struct tty *);
#endif

/* Shared with acia_serve, which runs with CPU interrupts disabled. */
static struct acia_port {
	int up;
	u_char control;
	u_char rx[RXSIZE];
	volatile u_int rxin, rxout;
	u_char *txp;
	volatile int txn, txdone;
} acia_port[PORTS] = { { 1, CT_8N1 }, { 0, CT_8N1 } };

#define	STATUS(u)	IOB(ACIA_STATUS + (u) * ACIA_SIZE)
#define	DATA(u)		IOB(ACIA_DATA + (u) * ACIA_SIZE)
#define	INTR(u)		IOB(ACIA_INTR + (u) * ACIA_SIZE)

static int
acia_match(struct device *parent, struct cfdata *cf, void *aux)
{
	int u = cf->cf_unit;

	if (u == 0)
		return (1);
	if (u >= PORTS)
		return (0);
	/* Memory, or nothing at all, does not answer like a chip. */
	STATUS(u) = CT_RESET;
	STATUS(u) = CT_8N1;
	return ((STATUS(u) & ~ST_RDRF) == ST_TDRE);
}

static void
acia_attach(struct device *parent, struct device *self, void *aux)
{
	int u = self->dv_unit;
	struct acia_port *ap = &acia_port[u];

	printf(u == 0 ? ": console\n" : "\n");
	if (u == 0)		/* for all of them */
		intr_establish(IR_TTY, acia_intr, self, self->dv_xname,
		    IPL_TTY, IPL_TTY);
	else
		INTR(u) = ACIA_NAME(u);
	di();
	ap->up = 1;
	ap->control |= CT_RIE;
	STATUS(u) = ap->control;
	ei();
}

/*
 * Serve the chips: called for every interrupt, with CPU interrupts disabled.
 * Returns whether acia_intr has something to do.
 */
int
acia_serve()
{
	struct acia_port *ap;
	volatile u_char *chip;
	u_int in;
	int u, n, look, todo = 0;
	u_char st;

	for (u = 0, ap = acia_port; u < PORTS; u++, ap++) {
		if (!ap->up)
			continue;
		/*
		 * On a line, the next character comes soon after the last is
		 * read. Look for it a few times: an interrupt costs more.
		 */
		chip = &STATUS(u);
		in = ap->rxin;
		for (n = RXBURST, look = 1;;) {
			st = chip[0];
			if ((st & ST_RDRF) == 0) {
				if (--look <= 0)
					break;
				continue;
			}
			if (in - ap->rxout >= RXSIZE) {
				/* Leave it: the sender waits until we read. */
				ap->control &= ~CT_RIE;
				STATUS(u) = ap->control;
				break;
			}
			ap->rx[in++ & (RXSIZE - 1)] = chip[1];
			if (u == 0 || --n == 0)
				break;
			look = RXLOOKS;
		}
		ap->rxin = in;
		if ((st & ST_TDRE) && (ap->control & CT_TIE)) {
			if (ap->txn > 0) {
				ap->txn--;
				DATA(u) = *ap->txp++;
			} else {
				ap->control &= ~CT_TIE;
				STATUS(u) = ap->control;
				ap->txdone = 1;
			}
		}
		if (ap->rxin != ap->rxout || ap->txdone)
			todo = 1;
	}
	return (todo);
}

static void
acia_intr(void *arg)
{
	struct acia_port *ap;
	struct tty *tp;
	int u, c, n;

	for (u = 0, ap = acia_port; u < PORTS; u++, ap++) {
		if (!ap->up)
			continue;
		tp = aciatty(u);
		while ((n = ap->rxin - ap->rxout) != 0) {
			c = ap->rxout & (RXSIZE - 1);
#if NSL > 0
			/* SLIP takes a run of them at once. */
			if (tp != NULL && (tp->t_state & TS_ISOPEN) &&
			    tp->t_linesw->l_rint == slinput &&
			    (n = slrun(&ap->rx[c], min(n, RXSIZE - c), tp))) {
				ap->rxout += n;
				continue;
			}
#endif
			c = ap->rx[c];
			ap->rxout++;
			if (tp != NULL && (tp->t_state & TS_ISOPEN))
				(*tp->t_linesw->l_rint)(c, tp);
		}
		if ((ap->control & CT_RIE) == 0) {
			di();
			ap->control |= CT_RIE;
			STATUS(u) = ap->control;
			ei();
		}
		if (ap->txdone) {
			ap->txdone = 0;
			if (tp != NULL) {
				tp->t_state &= ~TS_BUSY;
				if (tp->t_state & TS_FLUSH)
					tp->t_state &= ~TS_FLUSH;
				else
					ndflush(&tp->t_outq,
					    (int)(ap->txp - tp->t_outq.c_cf));
				(*tp->t_linesw->l_start)(tp);
			}
		}
	}
}

static void
acia_start(struct tty *tp)
{
	int s = spltty(), u = minor(tp->t_dev), n;
	struct acia_port *ap = &acia_port[u];

	if ((tp->t_state & (TS_TIMEOUT | TS_BUSY | TS_TTSTOP)) == 0) {
		if (tp->t_outq.c_cc <= tp->t_lowat) {
			if (tp->t_state & TS_ASLEEP) {
				tp->t_state &= ~TS_ASLEEP;
				wakeup(&tp->t_outq);
			}
			selwakeup(&tp->t_wsel);
		}
		if (tp->t_outq.c_cc != 0) {
			n = ndqb(&tp->t_outq, 0);
			tp->t_state |= TS_BUSY;
			di();
			ap->txp = tp->t_outq.c_cf;
			ap->txn = n;
			ap->control |= CT_TIE;
			STATUS(u) = ap->control;
			ei();
		}
	}
	splx(s);
}

void
aciastop(struct tty *tp, int flag)
{
	int s = spltty();

	if (tp->t_state & TS_BUSY) {
		di();
		acia_port[minor(tp->t_dev)].txn = 0;
		ei();
		if ((tp->t_state & TS_TTSTOP) == 0)
			tp->t_state |= TS_FLUSH;
	}
	splx(s);
}

static int
acia_param(struct tty *tp, struct termios *t)
{
	if (t->c_ispeed && t->c_ispeed != t->c_ospeed)
		return (EINVAL);
	/* The speed is the board's; take any. */
	tp->t_ispeed = t->c_ispeed;
	tp->t_ospeed = t->c_ospeed;
	tp->t_cflag = t->c_cflag;
	return (0);
}

int
aciaopen(dev_t dev, int flag, int mode, struct proc *p)
{
	struct acia_softc *sc;
	struct tty *tp;
	int error, s;

	if (minor(dev) >= acia_cd.cd_ndevs ||
	    (sc = acia_cd.cd_devs[minor(dev)]) == NULL)
		return (ENXIO);
	if ((tp = sc->sc_tty) == NULL) {
		tp = sc->sc_tty = ttymalloc();
		tty_attach(tp);
	}
	tp->t_oproc = acia_start;
	tp->t_param = acia_param;
	tp->t_dev = dev;
	if ((tp->t_state & TS_ISOPEN) && (tp->t_state & TS_XCLUDE) &&
	    p->p_ucred->cr_uid != 0)
		return (EBUSY);

	s = spltty();
	if ((tp->t_state & TS_ISOPEN) == 0 && tp->t_wopen == 0) {
		tp->t_state |= TS_CARR_ON;
		ttychars(tp);
		tp->t_iflag = TTYDEF_IFLAG;
		tp->t_oflag = TTYDEF_OFLAG;
		tp->t_cflag = TTYDEF_CFLAG | CLOCAL;
		tp->t_lflag = TTYDEF_LFLAG;
		tp->t_ispeed = tp->t_ospeed = 115200;
		ttsetwater(tp);
	}
	splx(s);
	error = ttyopen(tp, 0, (flag & O_NONBLOCK));
	if (error == 0)
		error = (*tp->t_linesw->l_open)(dev, tp);
	return (error);
}

int
aciaclose(dev_t dev, int flag, int mode, struct proc *p)
{
	struct tty *tp = aciatty(dev);

	(*tp->t_linesw->l_close)(tp, flag);
	return (ttyclose(tp));
}

int
aciaread(dev_t dev, struct uio *uio, int flag)
{
	struct tty *tp = aciatty(dev);

	return ((*tp->t_linesw->l_read)(tp, uio, flag));
}

int
aciawrite(dev_t dev, struct uio *uio, int flag)
{
	struct tty *tp = aciatty(dev);

	return ((*tp->t_linesw->l_write)(tp, uio, flag));
}

int
aciapoll(dev_t dev, int events, struct proc *p)
{
	struct tty *tp = aciatty(dev);

	return ((*tp->t_linesw->l_poll)(tp, events, p));
}

struct tty *
aciatty(dev_t dev)
{
	struct acia_softc *sc = acia_cd.cd_devs[minor(dev)];

	return (sc->sc_tty);
}

int
aciaioctl(dev_t dev, u_long cmd, caddr_t data, int flag, struct proc *p)
{
	struct tty *tp = aciatty(dev);
	int error;

	error = (*tp->t_linesw->l_ioctl)(tp, cmd, data, flag, p);
	if (error != EPASSTHROUGH)
		return (error);
	error = ttioctl(tp, cmd, data, flag, p);
	if (error != EPASSTHROUGH)
		return (error);
	switch (cmd) {
	case TIOCMGET:
		*(int *)data = TIOCM_DTR | TIOCM_RTS | TIOCM_CAR;
		return (0);
	case TIOCSBRK:
	case TIOCCBRK:
	case TIOCSDTR:
	case TIOCCDTR:
		return (0);
	}
	return (EPASSTHROUGH);
}

/*
 * Console, polled.
 */
void
aciacnprobe(struct consdev *cn)
{
	extern const struct cdevsw acia_cdevsw;

	cn->cn_dev = makedev(cdevsw_lookup_major(&acia_cdevsw), 0);
	cn->cn_pri = CN_NORMAL;
}

void
aciacninit(struct consdev *cn)
{
	STATUS(0) = CT_RESET;
	STATUS(0) = acia_port[0].control;
}

int
aciacngetc(dev_t dev)
{
	struct acia_port *ap = &acia_port[0];
	int c = -1;

	do {
		di();
		if (ap->rxin != ap->rxout) {
			c = ap->rx[ap->rxout & (RXSIZE - 1)];
			ap->rxout++;
		} else if (STATUS(0) & ST_RDRF)
			c = DATA(0);
		ei();
	} while (c < 0);
	return (c);
}

void
aciacnputc(dev_t dev, int c)
{
	di();
	while ((STATUS(0) & ST_TDRE) == 0)
		;
	DATA(0) = c;
	ei();
}

void
aciacnpollc(dev_t dev, int on)
{
}
