#!/usr/bin/env python3
"""Install Unix V7 from its distribution tape onto an RP06 disk image.

    debugger/pdp11/tools/v7-install.py PDP11 TAPE IMAGE [FILE...]

Runs open-simh's PDP11 (simh-fetch.py's), an 11/45 with an RH70, an RP06
and a TM11 holding TAPE (v7-fetch.py's), and types the installation at
its console as V7's setup document has it: mkfs and restor of the root
from the tape's standalone programs, the RP06 and tape nodes in /dev,
/usr made on the rest of the pack and restored from the tape, and the
boot block. It builds /unix with the hp driver alone, the board's disk,
sizing memory up to the I/O page, the board's 4 MB, with V7's 64-byte
click addresses and counts unsigned, as they pass an int's range at
2 MB, and without the setting of the 11/70's UNIBUS map, which the
board has not; ps and pstat are rebuilt for the unsigned clicks. root gets an empty password. Each FILE goes into /usr/mandel, from
a tar on a second tape, whose nodes are then removed.
Then boots the disk from its block 0 on an 11/70 with 4 MB, as the
board will, to the single-user prompt, takes it to multi-user and
root's login, and stops. IMAGE is the RP06's 340670 blocks;
IMAGE.log is the console's transcript, which goes to stdout too.
"""
import io
import os
import struct
import sys
import tarfile
import time

import pexpect

HOME = '/usr/mandel'
RECORD = 10240  # tar's blocking factor 20
BLOCK = 512
RP06_BLOCKS = 815 * 19 * 22
# hp.c's partitions: 0 the root, 1 the swap, 7 the rest of an RP06.
ROOT_BLOCKS = 9614
USR_BLOCKS = 322278


def tape_of(files, path):
    """|files| as a tar on a simh tape at |path|: records, a tape mark."""
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode='w', format=tarfile.USTAR_FORMAT) as tar:
        for f in files:
            info = tar.gettarinfo(f, arcname=os.path.basename(f))
            info.uid, info.gid = 0, 1
            info.uname, info.gname = 'root', 'other'
            info.mode = 0o644
            with open(f, 'rb') as data:
                tar.addfile(info, data)
    data = buf.getvalue()
    data += b'\0' * (-len(data) % RECORD)
    with open(path, 'wb') as out:
        for i in range(0, len(data), RECORD):
            out.write(struct.pack('<I', RECORD) + data[i:i + RECORD] +
                      struct.pack('<I', RECORD))
        out.write(struct.pack('<I', 0) * 2)


class Tee:
    """The console to the log and to stdout."""

    def __init__(self, *files):
        self.files = files

    def write(self, data):
        for f in self.files:
            f.write(data)

    def flush(self):
        for f in self.files:
            f.flush()


def simh_ini(path, cpu, memory):
    with open(path, 'w') as f:
        f.write(f"""set cpu {cpu}
set cpu {memory}
set rp enable
set rp0 rp06
set rp1 disable
set tm enable
set rq disable
set rl disable
set rk disable
set hk disable
set tq disable
set ts disable
set rx disable
set xq disable
set dz disable
""")


def main(argv):
    if len(argv) < 3:
        sys.exit(__doc__)
    pdp11, tape, image = argv[:3]
    files = argv[3:]
    # Relative paths, as the simulator's console shows them.
    pdp11, tape = os.path.relpath(pdp11), os.path.relpath(tape)
    files_tape = os.path.relpath(image + '.files.tap')
    if files:
        tape_of(files, files_tape)
    new = os.path.relpath(image + '.new')
    if os.path.exists(new):
        os.remove(new)
    ini = os.path.relpath(image + '.ini')
    log = open(image + '.log', 'wb')
    out = Tee(log, sys.stdout.buffer)
    t0 = time.time()

    def mark(what):
        out.write(f'\n[{time.time() - t0:.0f} s  {what}]\n'.encode())
        out.flush()

    def simh(cpu, memory, attach):
        simh_ini(ini, cpu, memory)
        print('+', pdp11, ini, flush=True)
        c = pexpect.spawn(pdp11, [ini], timeout=600, encoding=None)
        c.logfile_read = out
        # At the prompt, not in the ini, whose lines the simulator echoes
        # with its absolute path.
        for cmd in attach:
            c.expect(rb'sim> ')
            c.sendline(cmd.encode())
        return c

    # The tape's standalone programs load on an 11/45, not on an 11/70.
    c = simh('11/45', '256k',
             (f'attach rp0 {new}', f'attach -r tm0 {tape}', 'boot tm0'))
    BOOT = rb'Boot\r?\n\r?: '
    c.expect(BOOT)
    mark('tape boot')
    # mkfs, tape file 3
    c.sendline(b'tm(0,3)')
    c.expect(rb'file sys size: ')
    c.sendline(str(ROOT_BLOCKS).encode())
    c.expect(rb'file system: ')
    c.sendline(b'hp(0,0)')
    c.expect(BOOT)
    # restor, tape file 4, the root's dump from tape file 5
    c.sendline(b'tm(0,4)')
    c.expect(rb'Tape\? ')
    c.sendline(b'tm(0,5)')
    c.expect(rb'Disk\? ')
    c.sendline(b'hp(0,0)')
    c.expect(rb'Last chance before scribbling on disk\. ')
    c.sendline(b'')
    c.expect(rb'End of tape')
    c.expect(BOOT)
    mark('root restored')
    c.sendline(b'hp(0,0)hptmunix')
    c.expect(rb'mem = \d+\r?\n\r?# ')
    mark('hptmunix up single-user')

    def sh(cmd, timeout=900):
        c.sendline(cmd)
        c.expect(rb'\r\n# ', timeout=timeout)

    def ed(path, *commands):
        """|commands| on |path| in ed, which prompts for nothing."""
        c.sendline(b'ed - ' + path)
        for line in commands + (b'w', b'q'):
            time.sleep(0.5)
            c.sendline(line)
        c.expect(rb'\r\n# ')

    sh(b'stty -lcase')
    sh(b'cd /dev; make rp06 tm; cd /')
    # /usr: the rest of the pack, from tape file 6.
    sh(f'/etc/mkfs /dev/rrp3 {USR_BLOCKS}'.encode(), timeout=1800)
    sh(b'dd if=/dev/nrmt0 of=/dev/null bs=20b files=6')
    c.sendline(b'restor rf /dev/rmt0 /dev/rp3')
    c.expect(rb'Last chance before scribbling on /dev/rp3\. ')
    sh(b'', timeout=1800)
    sh(b'/etc/mount /dev/rp3 /usr')
    mark('/usr restored')
    # The boot block reads /boot, which loads hp(0,0)unix.
    sh(b'dd if=/usr/mdec/hpuboot of=/dev/rrp0 count=1')
    # /unix: the RP06 kernel, sizing memory up to the I/O page and
    # leaving the UNIBUS map alone; cputype stays 70, as the RH70 takes
    # 22-bit addresses only then. Click addresses and counts above 2 MB
    # pass 077777, so they are unsigned, and the maps hold a free piece
    # for every process and text, which mfree does not check.
    sh(b'cd /usr/sys/sys')
    ed(b'machdep.c', b'/^startup/', b'/register i;/s//register unsigned i;/p',
       b'/for(;;) {/s//while(i < 0177600) {/p',
       b'/if(cputype == 70)/s//if(0)/p')
    ed(b'malloc.c', b'/^register int a;/s//register unsigned a;/p')
    ed(b'../h/systm.h', b'/^int\tmaxmem;/s//unsigned\tmaxmem;/p')
    ed(b'../h/map.h', b'/short\tm_size;/s//unsigned short m_size;/p')
    ed(b'../h/param.h', b'/CMAPSIZ\t50/s/50/(NPROC+NTEXT)/p',
       b'/SMAPSIZ\t50/s/50/(NPROC+NTEXT)/p')
    for h in (b'../h', b'/usr/include/sys'):
        ed(h + b'/proc.h', b'/short\tp_addr;/s//unsigned short p_addr;/p')
        ed(h + b'/text.h', b'/short\tx_caddr;/s//unsigned short x_caddr;/p')
    # ed - is silent on a missed edit; the log shows each line.
    sh(b'egrep -n "unsigned i;|0177600|if\\(0\\)" machdep.c')
    sh(b'grep -n "unsigned a;" malloc.c; grep -n "maxmem;" ../h/systm.h')
    sh(b'grep -n "m_size;" ../h/map.h; grep -n "MAPSIZ" ../h/param.h')
    sh(b'egrep -n "p_addr;|x_caddr;" ../h/proc.h ../h/text.h '
       b'/usr/include/sys/proc.h /usr/include/sys/text.h')
    sh(b'cd ../conf; make all; cd ../sys', timeout=3600)
    # ps reads a process's u area at ctob((long)p_addr).
    sh(b'cd /usr/src/cmd; cc -O ps.c; cp a.out /bin/ps', timeout=1800)
    sh(b'cc -O pstat.c; cp a.out /bin/pstat; rm a.out; cd /usr/sys/sys',
       timeout=1800)
    # The board's disk alone, the root and swap where hptmconf has them.
    sh(b'cd ../conf; echo hp > hpconf; echo "root hp 0" >> hpconf')
    sh(b'echo "swap hp 1" >> hpconf; echo "swplo 0" >> hpconf')
    sh(b'echo "nswap 8778" >> hpconf')
    # The clock is not set, so make would take the tape's objects, of the
    # last kernel built, for newer than mkconf's sources.
    sh(b'mkconf < hpconf; rm -f l.o mch.o c.o; make unix', timeout=1800)
    sh(b'mv unix /unix; ls -l /unix; cd /')
    mark('/unix built')
    ed(b'/etc/passwd', b'/^root:/s/:[^:]*:/::/p')
    if files:
        # The files' tape in the drive, while the kernel is stopped.
        c.sendcontrol('e')
        c.expect(rb'sim> ')
        c.sendline(b'detach tm0')
        c.expect(rb'sim> ')
        c.sendline(b'attach -r tm0 ' + files_tape.encode())
        c.expect(rb'sim> ')
        c.sendline(b'continue')
        sh(f'mkdir {HOME}; cd {HOME}; tar xf /dev/rmt0; ls -l; cd /'.encode())
        mark(f'{len(files)} file(s) in {HOME}')
    # The tape's nodes go with the tape, which /unix has no driver for.
    sh(b'rm /dev/mt0 /dev/rmt0 /dev/nrmt0')
    sh(b'/etc/umount /dev/rp3; sync; sync')
    sh(b'icheck /dev/rp0 /dev/rp3', timeout=1800)
    sh(b'sync; sync')
    c.sendcontrol('e')
    c.expect(rb'sim> ')
    c.sendline(b'exit')
    c.expect(pexpect.EOF)
    mark('installed')

    # From block 0 through /boot to /unix, as the board boots it, on an
    # 11/70 with 4 MB, which a stock V7 kernel would hang on.
    c = simh('11/70', '4m', (f'attach rp0 {new}', 'boot rp0'))
    # The boot block reads the file to load, unprompted.
    time.sleep(1)
    c.sendline(b'boot')
    c.expect(BOOT)
    c.sendline(b'hp(0,0)unix')
    c.expect(rb'mem = \d+\r?\n\r?# ', timeout=300)
    mark('booted from the disk')
    sh(b'stty -lcase')
    c.sendcontrol('d')
    c.expect(rb'login: ', timeout=300)
    c.sendline(b'root')
    c.expect(rb'\r\n# ', timeout=60)
    mark('multi-user, root logged in')
    names = [os.path.basename(f) for f in files]
    if 'fmandel.s' in names:
        sh(b'cd /usr/mandel; as fmandel.s; mv a.out fmandel; time fmandel',
           timeout=1800)
    if 'dmandel.c' in names:
        sh(b'cd /usr/mandel; cc dmandel.c; mv a.out dmandel; time dmandel',
           timeout=1800)
    if files:
        # The demo builds them again.
        sh(b'cd /usr/mandel; rm -f fmandel dmandel *.o; ls -l')
    sh(b'cd /; sync; sync')
    c.sendcontrol('e')
    c.expect(rb'sim> ')
    c.sendline(b'exit')
    c.expect(pexpect.EOF)
    os.remove(ini)
    if files:
        os.remove(files_tape)
    # The whole pack, so that its size tells the board's RP06 from the
    # other disks.
    with open(new, 'r+b') as f:
        f.truncate(RP06_BLOCKS * BLOCK)
    os.replace(new, image)
    mark(f'{image} written')
    log.close()


if __name__ == '__main__':
    main(sys.argv[1:])
