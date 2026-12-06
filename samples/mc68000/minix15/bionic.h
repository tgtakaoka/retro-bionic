/* The Bionic 68000 boards' devices. Their registers are bytes at the top
 * of the address space, FFFFE0H-FFFFFFH; a board with fewer address lines
 * sees them at its masked address, as the CPU drives all of its lines.
 */

/* The disk: four drives of SD card images, a sector moved by DMA as the
 * CPU waits on the COMMAND write.
 */
struct bn_disk {
  char dk_drive;		/* 0-3; reads back its format in bits 4-7 */
  char dk_track;		/* the sector number's bits 8-15 */
  char dk_sector;		/* bits 0-7 */
  char dk_dmal;			/* DMA address bits 0-7 */
  char dk_dmah;			/* bits 8-15 */
  char dk_command;		/* 1 reads, 2 writes; reads back 0 when done */
  char dk_mounted;		/* bit n while drive n has its image */
  char dk_dmax;			/* DMA address bits 16-23 */
};
#define BN_DISK		((struct bn_disk *) 0xFFFFE0L)
#define DK_READ		1
#define DK_WRITE	2
#define DK_HD32		2	/* the format of a 32 MB image */

/* The tick timer: interrupts RATE times a second with the vector in INTR,
 * until a read of STATUS acknowledges it.
 */
struct bn_tick {
  char tk_cs;			/* write: bit 0 runs; read: status */
  char tk_intr;			/* vector number, 0 for none */
  char tk_rate;			/* ticks per second */
};
#define BN_TICK		((struct bn_tick *) 0xFFFFE8L)
#define TK_RUN		0x01
#define TICK_VECTOR	65

/* The MC6850 ACIA, the console: received bytes interrupt with vector 64. */
struct bn_acia {
  char ac_cs;			/* write: control; read: status */
  char ac_da;			/* data */
};
#define BN_ACIA		((struct bn_acia *) 0xFFFFF0L)
#define AC_RESET	0x03	/* master reset */
#define AC_8N1		0x14	/* 8 data bits, no parity, 1 stop bit */
#define AC_RXINT	0x80	/* interrupt on a received byte */
#define AC_RDRF		0x01	/* a byte received */
#define AC_TDRE		0x02	/* ready to send */
