#if (MACHINE == ATARI)
/* The board has no printer and no floppy: their tasks keep their slots in
 * the task table and answer every request with ENXIO. Nor has it the
 * ST's MFP, whose interrupt handlers stmpx.s still names.
 */
#include "kernel.h"
#include <minix/callnr.h>
#include <minix/com.h>

PRIVATE void no_device()
{
  message m;
  int caller, procno;

  for (;;) {
	receive(ANY, &m);
	caller = m.m_source;
	procno = m.PROC_NR;
	m.m_type = TASK_REPLY;
	m.REP_PROC_NR = procno;
	m.REP_STATUS = ENXIO;
	send(caller, &m);
  }
}

PUBLIC void printer_task()
{
  no_device();
}

PUBLIC void floppy_task()
{
  no_device();
}

PUBLIC void fd_timer()
{
}

PUBLIC void prtc(c)
int c;
{
}

/* The ST's MFP vectors, which nothing on the board raises. */
PUBLIC void dmaint()
{
  panic("unexpected DMA interrupt", NO_NUM);
}

PUBLIC void siaint()
{
  panic("unexpected RS232 interrupt", NO_NUM);
}

PUBLIC void piaint()
{
  panic("unexpected printer interrupt", NO_NUM);
}
#endif
