/* The Bionic 8086 board's serial lines: the debugger's i8251 USART at 40H
 * as tty line 0, the console, in place of the PC's screen and keyboard,
 * and USART2 at 48H, on the Teensy's third USB serial, as /dev/tty00.
 * Each USART's receive and transmit interrupts come as one IRQ's type,
 * 4's and 3's.  Each interrupt is cleared before its handler returns,
 * since there is no 8259 to mask it.  TxEN stays on, so putk can poll
 * TxRDY; the transmit interrupt is turned on by giving it its type, while
 * the queue holds characters.  With the input buffer full, the receive
 * interrupt is turned off the same way and the character left waiting:
 * a line's next one waits on the USB until it is read, so a SLIP frame
 * longer than the buffer loses nothing.
 */
#include "kernel.h"
#include <termios.h>
#include <signal.h>
#include <unistd.h>
#include <minix/callnr.h>
#include <minix/com.h>
#include "tty.h"
#include "proc.h"

#define DATA		0	/* the registers from a USART's base */
#define CTRL		1	/* read: status */
#define RXV		2	/* the receive interrupt's type */
#define TXV		3	/* the transmit interrupt's type */
#define ST_TXRDY	0x01
#define ST_RXRDY	0x02
#define CMD_RXTX	0x37	/* RTS, error reset, RxEN, DTR, TxEN */
#define CMD_IR		0x40	/* internal reset: the mode comes next */
#define MODE_ASYNC	0x4E	/* 1 stop bit, 8 bits, x16 clock */

#define IBUF_SIZE	128
#define OBUF_SIZE	128

typedef struct uart {
  tty_t *tty;
  port_t base;
  int irq;
  irq_hook_t hook;
  char ibuf[IBUF_SIZE], *ihead, *itail;
  int icount;
  char obuf[OBUF_SIZE], *ohead, *otail;
  int ocount;
  int txon;			/* the transmit interrupt is on */
  int rxoff;			/* receive interrupt off: the buffer is full */
} uart_t;

PRIVATE uart_t uarts[1 + NR_RS_LINES] = {
  { NULL, 0x40, RS232_IRQ },
#if NR_RS_LINES > 0
  { NULL, 0x48, SECONDARY_IRQ },
#endif
};
#define console	(&uarts[0])

/* For klib88.s's video copies, which nothing calls here. */
PUBLIC u16_t vid_seg;
PUBLIC vir_bytes vid_off;
PUBLIC unsigned vid_size, vid_mask, blank_color;

PRIVATE int panicking;		/* putk polls once interrupts are gone */

FORWARD _PROTOTYPE( void uart_init, (uart_t *up, tty_t *tp) );
FORWARD _PROTOTYPE( int uart_handler, (irq_hook_t *hook) );
FORWARD _PROTOTYPE( void uart_read, (tty_t *tp) );
FORWARD _PROTOTYPE( void uart_write, (tty_t *tp) );
FORWARD _PROTOTYPE( void uart_echo, (tty_t *tp, int c) );
FORWARD _PROTOTYPE( void uart_icancel, (tty_t *tp) );
FORWARD _PROTOTYPE( void uart_ocancel, (tty_t *tp) );
FORWARD _PROTOTYPE( void uart_ostart, (uart_t *up) );
FORWARD _PROTOTYPE( void uart_take, (uart_t *up) );
FORWARD _PROTOTYPE( void uart_rxon, (uart_t *up) );
FORWARD _PROTOTYPE( void uart_put, (int c) );
_PROTOTYPE( void halt_cpu, (void) );	/* mpx88.s */

/*===========================================================================*
 *				scr_init				     *
 *===========================================================================*/
PUBLIC void scr_init(tp)
tty_t *tp;
{
  if (tp == &tty_table[0]) uart_init(console, tp);
}

#if NR_RS_LINES > 0
/*===========================================================================*
 *				rs_init					     *
 *===========================================================================*/
PUBLIC void rs_init(tp)
tty_t *tp;
{
  int line = tp - &tty_table[NR_CONS];

  if (line < NR_RS_LINES) uart_init(&uarts[1 + line], tp);
}
#endif

PRIVATE void uart_init(up, tp)
uart_t *up;
tty_t *tp;
{
  up->tty = tp;
  tp->tty_priv = up;
  tp->tty_devread = uart_read;
  tp->tty_devwrite = uart_write;
  tp->tty_echo = uart_echo;
  tp->tty_icancel = uart_icancel;
  tp->tty_ocancel = uart_ocancel;
  up->ihead = up->itail = up->ibuf;
  up->ohead = up->otail = up->obuf;

  lock();
  if (up != console) {
	/* The BIOS set the console's mode; the others start from a reset,
	 * whatever byte a control write would be taken as.
	 */
	outb(up->base + CTRL, 0);
	outb(up->base + CTRL, 0);
	outb(up->base + CTRL, 0);
	outb(up->base + CTRL, CMD_IR);
	outb(up->base + CTRL, MODE_ASYNC);
  }
  put_irq_handler(&up->hook, up->irq, uart_handler);
  outb(up->base + RXV, BIOS_VECTOR(up->irq));
  outb(up->base + TXV, 0);
  outb(up->base + CTRL, CMD_RXTX);
  up->txon = FALSE;
  uart_ostart(up);
  unlock();
}

/*===========================================================================*
 *				uart_handler				     *
 *===========================================================================*/
PRIVATE int uart_handler(hook)
irq_hook_t *hook;
{
/* Take a received character, send the next one or turn the transmit
 * interrupt off.
 */
  uart_t *up = hook->irq == RS232_IRQ ? console : &uarts[1];
  tty_t *tp = up->tty;
  int st;

  st = inb(up->base + CTRL);
  if (st & ST_RXRDY) uart_take(up);
  if (st & ST_TXRDY) {
	if (up->ocount > 0 && !tp->tty_inhibited) {
		outb(up->base + DATA, *up->otail);
		if (++up->otail == up->obuf + OBUF_SIZE) up->otail = up->obuf;
		if (--up->ocount == 0) {
			tp->tty_events = 1;
			force_timeout();
		}
	} else {
		up->txon = FALSE;
		outb(up->base + TXV, 0);
		tp->tty_events = 1;
		force_timeout();
	}
  }
  return 1;
}

/* Moves a received character into the buffer, interrupts off; with no
 * room, leaves it in the USART and turns its interrupt off.
 */
PRIVATE void uart_take(up)
uart_t *up;
{
  if (up->icount == IBUF_SIZE) {
	if (!up->rxoff) {
		up->rxoff = TRUE;
		outb(up->base + RXV, 0);
	}
	return;
  }
  *up->ihead = inb(up->base + DATA);
  if (++up->ihead == up->ibuf + IBUF_SIZE) up->ihead = up->ibuf;
  up->icount++;
  up->tty->tty_events = 1;
  force_timeout();
}

/* Starts the queue, interrupts off: the transmit interrupt comes as each
 * character goes, so the first is sent here unless one is in flight.
 */
PRIVATE void uart_ostart(up)
uart_t *up;
{
  if (up->ocount > 0 && !up->txon && !up->tty->tty_inhibited) {
	up->txon = TRUE;
	outb(up->base + TXV, BIOS_VECTOR(up->irq));
	if (inb(up->base + CTRL) & ST_TXRDY) {
		outb(up->base + DATA, *up->otail);
		if (++up->otail == up->obuf + OBUF_SIZE) up->otail = up->obuf;
		up->ocount--;
	}
  }
}

/*===========================================================================*
 *				uart_read				     *
 *===========================================================================*/
PRIVATE void uart_read(tp)
tty_t *tp;
{
  uart_t *up = tp->tty_priv;
  int count, n;

  while ((count = up->icount) > 0) {
	n = up->ibuf + IBUF_SIZE - up->itail;
	if (count > n) count = n;
	if ((count = in_process(tp, up->itail, count)) == 0) break;
	lock();
	up->icount -= count;
	unlock();
	if ((up->itail += count) == up->ibuf + IBUF_SIZE) up->itail = up->ibuf;
  }
  uart_rxon(up);
}

/* With room again, takes the waiting character, whose read lets the next
 * one come, and turns the receive interrupt back on.
 */
PRIVATE void uart_rxon(up)
uart_t *up;
{
  lock();
  if (up->rxoff && up->icount < IBUF_SIZE) {
	up->rxoff = FALSE;
	outb(up->base + RXV, BIOS_VECTOR(up->irq));
	if (inb(up->base + CTRL) & ST_RXRDY) uart_take(up);
  }
  unlock();
}

/*===========================================================================*
 *				uart_write				     *
 *===========================================================================*/
PRIVATE void uart_write(tp)
tty_t *tp;
{
  uart_t *up = tp->tty_priv;
  int count, ocnt;
  phys_bytes user_phys;

  for (;;) {
	ocnt = OBUF_SIZE - up->ocount;
	count = up->obuf + OBUF_SIZE - up->ohead;
	if (count > ocnt) count = ocnt;
	if (count > tp->tty_outleft) count = tp->tty_outleft;
	if (count == 0 || tp->tty_inhibited) break;

	user_phys = proc_vir2phys(proc_addr(tp->tty_outproc), tp->tty_out_vir);
	phys_copy(user_phys, vir2phys(up->ohead), (phys_bytes) count);
	out_process(tp, up->obuf, up->ohead, up->obuf + OBUF_SIZE, &count,
								&ocnt);
	if (count == 0) break;
	tp->tty_reprint = TRUE;

	lock();
	up->ocount += ocnt;
	uart_ostart(up);
	unlock();
	if ((up->ohead += ocnt) >= up->obuf + OBUF_SIZE)
		up->ohead -= OBUF_SIZE;
	tp->tty_out_vir += count;
	tp->tty_outcum += count;
	if ((tp->tty_outleft -= count) == 0) {
		tty_reply(tp->tty_outrepcode, tp->tty_outcaller,
					tp->tty_outproc, tp->tty_outcum);
		tp->tty_outcum = 0;
	}
  }
  if (!tp->tty_inhibited) {
	lock();
	uart_ostart(up);
	unlock();
  }
}

/*===========================================================================*
 *				uart_echo				     *
 *===========================================================================*/
PRIVATE void uart_echo(tp, c)
tty_t *tp;
int c;
{
  uart_t *up = tp->tty_priv;
  int count, ocnt;

  ocnt = OBUF_SIZE - up->ocount;
  if (ocnt == 0) return;
  count = 1;
  *up->ohead = c;
  out_process(tp, up->obuf, up->ohead, up->obuf + OBUF_SIZE, &count, &ocnt);
  if (count == 0) return;
  lock();
  up->ocount += ocnt;
  uart_ostart(up);
  unlock();
  if ((up->ohead += ocnt) >= up->obuf + OBUF_SIZE) up->ohead -= OBUF_SIZE;
}

PRIVATE void uart_icancel(tp)
tty_t *tp;
{
  uart_t *up = tp->tty_priv;

  lock();
  up->icount = 0;
  up->itail = up->ihead;
  unlock();
  uart_rxon(up);
}

PRIVATE void uart_ocancel(tp)
tty_t *tp;
{
  uart_t *up = tp->tty_priv;

  lock();
  up->ocount = 0;
  up->otail = up->ohead;
  unlock();
}

/*===========================================================================*
 *				putk					     *
 *===========================================================================*/
PUBLIC void putk(c)
int c;
{
/* The kernel's printf: polled, waiting for what the queue still holds. */
  if (c == 0) return;
  if (c == '\n') putk('\r');
  uart_put(c);
}

PRIVATE void uart_put(c)
int c;
{
  unsigned long n;

  /* Let the queue drain first, but never wait forever. */
  for (n = 0; console->ocount > 0 && console->txon && !panicking &&
							n < 100000L; n++) {}
  for (n = 0; !(inb(console->base + CTRL) & ST_TXRDY) && n < 100000L;
								n++) {}
  outb(console->base + DATA, c);
}

/*===========================================================================*
 *				cons_stop				     *
 *===========================================================================*/
PUBLIC void cons_stop()
{
/* Back to the polled USART the BIOS and the monitor expect. */
  uart_t *up;

  panicking = TRUE;
  for (up = uarts; up < uarts + 1 + NR_RS_LINES; up++) {
	outb(up->base + RXV, 0);
	outb(up->base + TXV, 0);
  }
  outb(console->base + CTRL, CMD_RXTX);
}

/* The PC console's ioctls that mean nothing here. */
PUBLIC int kbd_loadmap(user_phys)
phys_bytes user_phys;
{
  return(ENOTTY);
}

PUBLIC int con_loadfont(user_phys)
phys_bytes user_phys;
{
  return(ENOTTY);
}

/*===========================================================================*
 *				wreboot					     *
 *===========================================================================*/
PUBLIC void wreboot(how)
int how;		/* 0 = halt, 1 = reboot, 2 = panic!, ... */
{
/* Real mode has no monitor to go back to: a halt or a panic stops the
 * CPU with a HLT, where the debugger ends the run, and a reboot starts
 * the BIOS again.
 */
  lock();
  cons_stop();
  clock_stop();

  if (how == RBT_HALT) printf("System Halted\n");
  if (how == RBT_HALT || how == RBT_PANIC) halt_cpu();

  printf("Rebooting\n");
  level0(reset);
}
