#if (MACHINE == ATARI)
/* The console on the Bionic board's ACIA, in place of the ST's screen and
 * keyboard: output goes out a byte at a time as the ACIA takes it, input
 * interrupts and reaches the tty task as the ST's keyboard did. There are
 * no RS232 lines; their entry points do nothing.
 */
#include "kernel.h"
#include <sgtty.h>
#include <minix/com.h>
#include "tty.h"
#include "bionic.h"

#define THRESHOLD	20	/* # chars to accumulate before msg */

PRIVATE void console();

/*===========================================================================*
 *				out_char				     *
 *===========================================================================*/
PUBLIC void out_char(tp, c)
register struct tty_struct *tp;
int c;
{
  if (c == '\n' && (tp->tty_mode & CRMOD))
	out_char(tp, '\r');
  while ((BN_ACIA->ac_cs & AC_TDRE) == 0)
	;
  BN_ACIA->ac_da = c;
}

/*===========================================================================*
 *				flush					     *
 *===========================================================================*/
PUBLIC void flush(tp)
register struct tty_struct *tp;
{
  register char *rq;

  if (tp->tty_rwords == 0)
	return;
  rq = (char *)tp->tty_ramqueue;
  do {
	if (tp->tty_inhibited == TRUE)
		return;
	out_char(tp, *rq++);	/* write 1 byte to terminal */
	tp->tty_phys++;		/* advance physical data pointer */
	tp->tty_cum++;		/* number of characters printed */
  } while (--tp->tty_rwords != 0);
}

/*===========================================================================*
 *				console					     *
 *===========================================================================*/
PRIVATE void console(tp)
register struct tty_struct *tp;	/* tells which terminal is to be used */
{
/* Copy the user's bytes to the ACIA, then reply once all are out. */

  int count = 0;
  char *charptr = (char *)tp->tty_phys;

  while (tp->tty_outleft > 0 && tp->tty_inhibited == RUNNING) {
	out_char(tp, *charptr++);	/* write 1 byte to terminal */
	count++;
	tp->tty_outleft--;	/* decrement count */
  }
  flush(tp);			/* clear out the pending characters */

  tp->tty_phys += count;	/* advance physical data pointer */
  tp->tty_cum += count;		/* number of characters printed */
  if (tp->tty_outleft == 0) finish(tp, tp->tty_cum);
}

/*===========================================================================*
 *				vduinit, vducursor			     *
 *===========================================================================*/
PUBLIC void vduinit()
{
  tty_struct[CONSOLE].tty_devstart = (int (*)())console;
}

PUBLIC void vducursor(onoff)
int onoff;
{
}

/*===========================================================================*
 *				kbdinit					     *
 *===========================================================================*/
PUBLIC void kbdinit()
{
  BN_ACIA->ac_cs = AC_RESET;
  BN_ACIA->ac_cs = AC_8N1 | AC_RXINT;
}

/*===========================================================================*
 *				kbdput					     *
 *===========================================================================*/
PUBLIC void kbdput(c, line)
int c;
int line;
{
  register int k;

  /* Store the character in memory so the task can get at it later.
   * tty_driver_buf[0] is the current count, and tty_driver_buf[2] is the
   * maximum allowed to be stored.
   */
  if ( (k = tty_buf_count(tty_driver_buf)) >= tty_buf_max(tty_driver_buf))
	return;			/* too many characters buffered: discard */
  k <<= 1;				/* each entry uses two bytes */
  tty_driver_buf[k+4] = c;		/* store the char code */
  tty_driver_buf[k+5] = line;		/* which line it came from */
  tty_buf_count(tty_driver_buf)++;	/* increment counter */
}

/*===========================================================================*
 *				kbdint					     *
 *===========================================================================*/
PUBLIC void kbdint()
{
/* The ACIA has received: hand the bytes on, at once on a line's end,
 * else at the clock's next flush.
 */
  register int c, eol = FALSE;
  int s = lock();

  while (BN_ACIA->ac_cs & AC_RDRF) {
	c = BN_ACIA->ac_da & 0xFF;
	kbdput(c, CONSOLE);
	if (c == '\r' || c == '\n') eol = TRUE;
  }
  if (!eol && tty_buf_count(tty_driver_buf) < THRESHOLD)
	flush_flag++;		/* let the clock send the message */
  else
	rs_flush();		/* send TTY task a message */
  restore(s);
}

PUBLIC void kb_timer()
{
}

/*===========================================================================*
 *				rs_flush	  		 	     *
 *===========================================================================*/
PUBLIC void rs_flush()
{
/* Flush the tty_driver_buf by sending a message to TTY.  This procedure can
 * be triggered locally, when a character arrives, or by the clock task.
 */
  int s = lock();

  flush_flag = 0;
  if (tty_buf_count(tty_driver_buf) != 0 || output_done != 0)
	interrupt(TTY);		/* send a message to the tty task */
  restore(s);
}

/*===========================================================================*
 *				RS232 lines: none			     *
 *===========================================================================*/
PUBLIC int tty_o_done()
{
  return(0);
}

PUBLIC void init_rs232()
{
}

PUBLIC void set_uart(line, mode, speeds)
int line, mode, speeds;
{
}

PUBLIC void rs_out_char(tp, c)
struct tty_struct *tp;
int c;
{
}

PUBLIC void rs_sig(tp)
struct tty_struct *tp;
{
}
#endif
