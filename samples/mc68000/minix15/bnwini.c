#if (MACHINE == ATARI)
/*
 * The winchester task on the Bionic board's disk. Minor n is drive n,
 * A-D, a 32 MB image on the SD card, whole: no partitions. A sector moves
 * by DMA as the CPU waits on the COMMAND write, so a transfer takes no
 * interrupt.
 *
 * The task takes the messages the ST's took, in format m2:
 *
 *    m_type      DEVICE    PROC_NR     COUNT    POSITION  ADRRESS
 * ----------------------------------------------------------------
 * |  DISK_READ | device  | proc nr |  bytes  |  offset | buf ptr |
 * |------------+---------+---------+---------+---------+---------|
 * | DISK_WRITE | device  | proc nr |  bytes  |  offset | buf ptr |
 * |------------+---------+---------+---------+---------+---------|
 * |SCATTERED_IO| device  | proc nr | requests|         | iov ptr |
 * ----------------------------------------------------------------
 */
#include "kernel.h"
#include <minix/callnr.h>
#include <minix/com.h>
#include "proc.h"
#include "bionic.h"

#define SECTOR_SIZE	512	/* physical sector size in bytes */
#define DRIVES		4
#define HD32_SECTORS	65536L	/* the sectors of a 32 MB image */

PRIVATE message mess;		/* message buffer for in and out */

FORWARD int do_rdwt();
FORWARD long drive_size();

/*===========================================================================*
 *				winchester_task				     *
 *===========================================================================*/
PUBLIC void winchester_task()
{
  register int r, caller, procno;

  while (TRUE) {
	receive(ANY, &mess);
	if (mess.m_source < 0)
		panic("disk task got message from ", mess.m_source);
	caller = mess.m_source;
	procno = mess.PROC_NR;

	switch (mess.m_type) {
	    case DISK_READ:
	    case DISK_WRITE:	r = do_rdwt(&mess);	break;
	    case SCATTERED_IO:	r = do_vrdwt(&mess, do_rdwt); break;
	    default:		r = EINVAL;		break;
	}

	mess.m_type = TASK_REPLY;
	mess.REP_PROC_NR = procno;
	mess.REP_STATUS = r;	/* # of bytes transferred or error code */
	send(caller, &mess);
  }
}

/*===========================================================================*
 *				drive_size				     *
 *===========================================================================*/
PRIVATE long drive_size(drive)
int drive;
{
/* The sectors of |drive|'s image, 0 when it has none of the hd32 format. */

  if ((BN_DISK->dk_mounted & (1 << drive)) == 0)
	return(0L);
  BN_DISK->dk_drive = drive;
  if (((BN_DISK->dk_drive >> 4) & 0x0F) != DK_HD32)
	return(0L);
  return(HD32_SECTORS);
}

/*===========================================================================*
 *				do_rdwt					     *
 *===========================================================================*/
PRIVATE int do_rdwt(mp)
register message *mp;
{
  register struct proc *rp;
  register int count, drive, i;
  long secnum, avail;
  phys_bytes address;

  drive = mp->DEVICE;
  if (drive < 0 || drive >= DRIVES)
	return(EIO);
  if ((mp->POSITION % SECTOR_SIZE) != 0)
	return(EINVAL);
  secnum = (long)(mp->POSITION / SECTOR_SIZE);
  count = mp->COUNT;
  if ((count % SECTOR_SIZE) != 0)
	return(EINVAL);
  rp = proc_addr(mp->PROC_NR);
  address = umap(rp, D, (vir_bytes) mp->ADDRESS, (vir_bytes) count);
  if (address == 0)
	return(EINVAL);
  count /= SECTOR_SIZE;
  avail = drive_size(drive) - secnum;
  if (avail <= 0)
	return(avail == -secnum ? EIO : 0);
  if (avail < count)
	count = avail;

  rp->p_physio = 1;		/* disable (un)shadowing */
  BN_DISK->dk_drive = drive;
  for (i = 0; i < count; i++, secnum++, address += SECTOR_SIZE) {
	BN_DISK->dk_track = secnum >> 8;
	BN_DISK->dk_sector = secnum;
	BN_DISK->dk_dmal = address;
	BN_DISK->dk_dmah = address >> 8;
	BN_DISK->dk_dmax = address >> 16;
	BN_DISK->dk_command = mp->m_type == DISK_READ ? DK_READ : DK_WRITE;
	if (BN_DISK->dk_command != 0)
		break;
  }
  rp->p_physio = 0;		/* enable (un)shadowing */
  if (i == 0)
	return(EIO);
  return(i * SECTOR_SIZE);
}
#endif
