#!/usr/bin/env python3
"""Install 2.11BSD from its distribution tape onto an RP06 disk image.

    debugger/pdp11/tools/bsd211-install.py [--net] PDP11 TAPE IMAGE [FILE...]

Runs open-simh's PDP11 (simh-fetch.py's), an 11/70 with 4 MB, an RH70 with an RP06 and a
TS11 holding TAPE (bsd211-fetch.py's), and types the installation at
its console as 2.11BSD's setup document has it: the disk label (a root
of 15884 blocks, a swap of 16720, the rest /usr), mkfs, the root from
the tape, the boot block, /usr and the sources by tar, the mounts in
/etc/fstab, and /etc/dtab cut to the RH70, xp, the one device
the kernel is to look for. The kernel the board boots, /unix, is BIONIC,
built from GENERIC without the drivers the board has no device for,
the RH70 alone left; GENERIC stays as
/genunix. Each FILE goes into /usr/root, from a tar on
a second tape. With --net BIONIC has TCP/IP and SLIP too, and dtab
lists the SLIP line: the system comes up on the network over it, its
clock set by ntp, in JST. Then boots the disk from its block 0 as the board will,
to the single-user prompt, and halts. IMAGE is the RP06's 340670
blocks; IMAGE.log is the console's transcript, which goes to stdout
too.
"""
import io
import os
import re
import struct
import sys
import tarfile
import time

import pexpect

HOME = '/usr/root'
RECORD = 10240  # tar's blocking factor 20


def tape_of(files, path):
    """|files| as a tar on a simh tape at |path|: records, a tape mark."""
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode='w', format=tarfile.USTAR_FORMAT) as tar:
        for f in files:
            info = tar.gettarinfo(f, arcname=os.path.basename(f))
            info.uid = info.gid = 0
            info.uname, info.gname = 'root', 'wheel'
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


ROOT_BLOCKS = 15884
# GENERIC's settings BIONIC changes: no drivers but the RH70's, xp, with
# the board's two drives, 8 ptys, and no software UNIBUS map, which only 18-bit
# controllers need. The CPU type stays GENERIC, which the simulator's
# 11/70 runs too.
BIONIC = (('IDENT', 'BIONIC'), ('SOFUB_MAP', 'NO'), ('NPTY', '8'),
          ('NHK', '0'), ('NRAC', '0'), ('NRAD', '0'), ('NRK', '0'),
          ('NRL', '0'), ('NXPC', '1'), ('NXPD', '2'), ('NHT', '0'),
          ('NTM', '0'), ('AVIVTM', 'NO'), ('NTS', '0'), ('NTMSCP', '0'),
          ('NTMS', '0'))
# GENERIC's overlays 4-10, packed for BIONIC: OV7's ufs_disksubr.o goes
# to the base, OV6's mem.o to OV4, OV8 and OV9 move up to OV5 and OV6
# with the empty drivers' objects, and the rest stay empty.
BIONIC_OVERLAYS = (
    ('OV4', 'hk.o init_main.o kern_prot.o tty_pty.o quota_kern.o quota_subr.o '
            'quota_ufs.o vm_swp.o vm_swap.o vm_proc.o mem.o'),
    ('OV5', 'ht.o tm.o ts.o tmscp.o tmscpdump.o mch_fpsim.o ingreslock.o '
            'rx.o kern_sysctl.o vm_sched.o vm_text.o'),
    ('OV6', 'kern_pdp.o kern_xxx.o ufs_syscalls2.o ufs_subr.o rk.o sys_pipe.o '
            'kern_sig2.o toy.o subr_log.o rl.o'),
    ('OV7', ''), ('OV8', ''), ('OV9', ''), ('OV10', ''))
SWAP_BLOCKS = 16720

# The SLIP link: the board's second DL11 (176500, vector 300, tty unit 1)
# to the host, where scripts/bionic-slirp.py routes it through libslirp
# and to the other boards' guests, as Minix at 10.211.0.4.
ADDRESS = '10.211.0.2'
GATEWAY = '10.211.0.1'
NETWORK = '10.211.0.'
# The bridge, which answers the guests' names and asks the host's
# resolver the rest: the resolver reads /etc/hosts only without a name
# server.
NAMESERVER = '10.211.0.3'
HOSTNAME = 'pdp11.home.arpa'
ZONE = 'Japan'  # JST, UTC+9
# What --net adds to BIONIC: TCP/IP with one SLIP line and a second DL11.
BIONIC_NET = (('INET', 'YES'), ('NSL', '1'), ('NKL', '2'))


def install_net(sh, mark):
    """The network over the SLIP line."""
    # The board emulates the console, the line clock, the RH70 and the
    # SLIP line, so autoconfig is to look for those alone.
    sh(b'grep "^xp" /etc/dtab > /etc/dtab.new; mv /etc/dtab.new /etc/dtab')
    sh(b'echo "cn\t1 176500 300\t5\tcnrint\tcnxint\t# dl-11, SLIP" '
       b'>> /etc/dtab')
    sh(b'cat /etc/dtab')
    sh(b'cd /dev; ./MAKEDEV dl1 pty0 > /dev/null 2>&1; cd /')
    # netstart brings sl0 up on the SLIP line, with the host as the
    # default route; then /etc/rc sets the clock, which the board lacks,
    # with ntp.
    sh(b'sed -e "s/^ntp=NO/ntp=YES/" /etc/rc.conf > /tmp/r; '
       b'mv /tmp/r /etc/rc.conf')
    for line in (f'hostname={HOSTNAME}', f'address={ADDRESS}',
                 f'gateway={GATEWAY}'):
        sh(f'echo "{line}" >> /etc/rc.conf'.encode())
    sh(f'cp /usr/share/zoneinfo/{ZONE} /etc/localtime'.encode())
    sh(b"sed -e 's|ifconfig $interface inet netmask $netmask $address up|"
       b"ifconfig sl0 inet $address $gateway -arp up >/dev/console 2>\\&1; "
       b"slattach /dev/ttyl1 9600|' /etc/netstart > /tmp/n")
    sh(b'mv /tmp/n /etc/netstart; grep sl0 /etc/netstart')
    sh(f'echo "{ADDRESS} {HOSTNAME} pdp11" >> /etc/hosts'.encode())
    sh(f'echo "{GATEWAY} host.home.arpa host" >> /etc/hosts'.encode())
    sh(b'echo "domain home.arpa" > /etc/resolv.conf')
    sh(f'echo "nameserver {NAMESERVER}" >> /etc/resolv.conf'.encode())
    # telnetd and the other tcpd services answer the host and the other
    # guests.
    sh(f'echo "ALL: {NETWORK}" >> /etc/hosts.allow'.encode())


def main(argv):
    net = argv[:1] == ['--net']
    if net:
        argv = argv[1:]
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
    with open(ini, 'w') as f:
        f.write(f"""set cpu 11/70
set cpu 4m
set rq disable
set ts enable
set rl disable
set rp enable
set rp0 rp06
set rp1 disable
set rx disable
set tm disable
set tq disable
set xq disable
set dz disable
""")
        if net:
            # The SLIP line, 8 bits wide for SLIP's framing bytes.
            f.write('set dli enable\nset dli lines=1\nset dlo0 8b\n')
    log = open(image + '.log', 'wb')
    out = Tee(log, sys.stdout.buffer)
    t0 = time.time()

    def mark(what):
        out.write(f'\n[{time.time() - t0:.0f} s  {what}]\n'.encode())
        out.flush()

    print('+', pdp11, ini, flush=True)
    c = pexpect.spawn(pdp11, [ini], timeout=600, encoding=None)
    c.logfile_read = out
    # At the prompt, not in the ini, whose lines the simulator echoes with
    # its absolute path.
    for cmd in (f'attach rp0 {new}', f'attach -r ts0 {tape}', 'boot ts0'):
        c.expect(rb'sim> ')
        c.sendline(cmd.encode())
    c.expect(rb'Boot from ts\(0,0,0\) at 017252[02]')
    c.expect(rb': ')
    mark('tape boot')

    # disklabel, tape file 1: single keys at its menus, Return after a value.
    c.sendline(b'ts(0,1)')
    c.expect(rb'Disk\? ')
    c.sendline(b'xp(0,0)')
    TOP = rb'd\(isplay\) D\(efault\) m\(odify\) w\(rite\) q\(uit\)\? '
    MOD = rb'd\(isplay\) g\(eometry\) m\(isc\) p\(artitions\) q\(uit\)\? '
    PART = rb'd\(isplay\) n\(umber\) s\(elect\) q\(uit\)\? '
    SEL = rb'a b c d e f g h q\(uit\)\? '
    FIELD = rb'd\(isplay\) z\(ero\) t\(ype\) o\(ffset\) s\(ize\) f\(rag\) ' \
            rb'F\(size\) q\(uit\)\? '
    if c.expect([rb'Proceed\? \[y/n\]', TOP]) == 0:  # no label yet
        c.send(b'y')
        c.expect(TOP)
    c.send(b'D')  # the default label, from the controller's unit size
    c.expect(TOP)
    c.send(b'd')
    c.expect(TOP)
    total = int(re.search(rb'a:\s+(\d+)\s+0\s+2\.11BSD', c.before).group(1))
    usr = ROOT_BLOCKS + SWAP_BLOCKS
    mark(f'disk of {total} blocks')
    c.send(b'm')
    c.expect(MOD)
    c.send(b'p')

    def partition(letter, offset, size, fstype):
        c.expect(PART)
        c.send(b's')
        c.expect(SEL)
        c.send(letter)
        for key, prompt, value in ((b'o', rb'offset \[.*\]: ', offset),
                                   (b's', rb'size \[.*\]: ', size),
                                   (b't', rb'fstype \[.*\]: ', fstype)):
            c.expect(FIELD)
            c.send(key)
            c.expect(prompt)
            c.sendline(str(value).encode())
        c.expect(FIELD)
        c.send(b'q')

    partition(b'a', 0, ROOT_BLOCKS, '2.11BSD')
    partition(b'b', ROOT_BLOCKS, SWAP_BLOCKS, 'swap')
    partition(b'c', 0, total, 'unused')
    partition(b'g', usr, total - usr, '2.11BSD')
    c.expect(PART)
    c.send(b'n')
    c.expect(rb'Number of partitions \(8 max\) \[.*\]\? ')
    c.sendline(b'7')
    c.expect(PART)
    c.send(b'q')
    c.expect(MOD)
    c.send(b'q')
    c.expect(TOP)
    c.send(b'w')
    c.expect(TOP)
    c.send(b'q')
    c.expect(rb': ')
    mark('label written')

    # mkfs, tape file 2
    c.sendline(b'ts(0,2)')
    c.expect(rb'file ?system: ')
    c.sendline(b'xp(0,0)')
    for prompt in (rb'file sys size \[\d+\]: ', rb'bytes per inode \[\d+\]: ',
                   rb'interleaving factor \(m; \d+ default\): ',
                   rb'interleaving modulus \(n; \d+ default\): '):
        c.expect(prompt)
        c.sendline(b'')
    c.expect(rb': ')
    mark('root made')

    # restor, tape file 3, the root dump from tape file 5
    c.sendline(b'ts(0,3)')
    c.expect(rb'Tape\? ')
    c.sendline(b'ts(0,5)')
    c.expect(rb'Disk\? ')
    c.sendline(b'xp(0,0)')
    c.expect(rb'Last chance before scribbling on .*\. ')
    c.sendline(b'')
    c.expect(rb'End of tape')
    c.expect(rb': ')
    mark('root restored')

    c.sendline(b'xp(0,0)unix')
    c.expect(rb'erase .* kill .* intr .*\r\n# ', timeout=600)
    mark('GENERIC up single-user')

    def sh(cmd, timeout=900):
        c.sendline(cmd)
        c.expect(rb'\r\n# ', timeout=timeout)

    # The label is block 1; the boot block goes to block 0.
    sh(b'dd if=/mdec/hpuboot of=/dev/rxp0a bs=512 count=1')
    sh(b'echo "/dev/xp0a\t/\tufs\trw\t1\t1" > /etc/fstab')
    sh(b'echo "/dev/xp0b\tnone\tswap\tsw\t0\t0" >> /etc/fstab')
    sh(b'echo "/dev/xp0g\t/usr\tufs\trw\t1\t2" >> /etc/fstab')
    sh(b'cd /dev; rm -f *mt*; ./MAKEDEV ts0; sync')
    sh(b'newfs xp0g')
    sh(b'mount /dev/xp0g /usr; umask 22; cd /usr')
    sh(b'mt rew; mt -f /dev/rmt12 fsf 6')
    sh(b'tar xpbf 20 /dev/rmt12', timeout=3600)
    mark('/usr unpacked')
    sh(b'mkdir src; cd src; mt -f /dev/rmt12 fsf')
    sh(b'tar xpbf 20 /dev/rmt12', timeout=3600)
    sh(b'mt -f /dev/rmt12 fsf')
    sh(b'tar xpbf 20 /dev/rmt12', timeout=3600)
    mark('sources unpacked')
    sh(b'cd /; chmod 755 / /usr /usr/src /usr/src/sys')
    # One setting a line: the console takes no more than 256 characters.
    sh(b'cd /sys/conf; cp GENERIC BIONIC')
    for k, v in BIONIC + (BIONIC_NET if net else ()):
        sh(b'sed -e "s/^%s[ \t][ \t]*[^ \t]*/%s\t\t%s/" BIONIC > B; mv B BIONIC'
           % (k.encode(), k.encode(), v.encode()))
    sh(b'./config BIONIC; cd ../BIONIC')
    # Without the drivers the base is not over the 48 KB /boot asks of an
    # overlaid kernel, and some overlays are empty before full ones, which
    # checksys refuses: ufs_disksubr.o joins the base, and the overlays
    # are packed again, the later definitions overriding GENERIC's.
    if net:
        # INET's Makefile keeps the drivers in the base and its own
        # overlays, of which only the last, OV9, goes empty; the base
        # takes ufs_disksubr.o from OV7.
        sh(b'sed -e "s/xp\\.o quota_subr\\.o$/& ufs_disksubr.o/" '
           b'-e "s/^OV7=\\(.*\\)ufs_disksubr\\.o /OV7=\\1/" Makefile > M; '
           b'mv M Makefile')
    else:
        sh(b'sed -e "s/xp\\.o$/xp.o ufs_disksubr.o/" Makefile > M; mv M Makefile')
        for k, v in BIONIC_OVERLAYS:
            sh(f'echo "{k}=\t{v}" >> Makefile'.encode())
    sh(b'make > make.log 2>&1; echo make=$?; tail -3 make.log', timeout=3600)
    built = re.search(rb'make=0\r?\n', c.before)
    sh(b'grep -c "NOT BOOTABLE" make.log')
    if not built or not re.search(rb'\n0\r?$', c.before):
        sys.exit('bsd211-install: BIONIC is not bootable, see /sys/BIONIC/make.log')
    sh(b'size unix netnix' if net else b'size unix')
    sh(b'mv /unix /genunix; cp unix /unix; cd /')
    if net:
        sh(b'cp /sys/BIONIC/netnix /')
    mark('BIONIC kernel built')
    if files:
        # The files' tape in the drive, while the kernel is stopped.
        c.sendcontrol('e')
        c.expect(rb'sim> ')
        c.sendline(b'detach ts0')
        c.expect(rb'sim> ')
        c.sendline(b'attach -r ts0 ' + files_tape.encode())
        c.expect(rb'sim> ')
        c.sendline(b'continue')
        sh(b'mkdir ' + HOME.encode() + b'; cd ' + HOME.encode() +
           b'; mt rew; tar xpbf 20 /dev/rmt12; ls -l; cd /')
        mark(f'{len(files)} file(s) in {HOME}')
    if net:
        install_net(sh, mark)
    else:
        # The board emulates the console, the line clock and the RH70,
        # so autoconfig is to look for that disk alone.
        sh(b'grep "^xp" /etc/dtab > /etc/dtab.new; mv /etc/dtab.new /etc/dtab')
        sh(b'cat /etc/dtab')
    # /dev keeps the nodes of the devices BIONIC has: the tapes, the other
    # disks, the DH lines, the ptys past NPTY and, without --net, the
    # second DL11 go.
    sh(b'cd /dev; rm -f *mt* ra* rra* rl* rrl* ram rram ttyS*; cd /')
    if not net:  # the console alone
        sh(b'rm -f /dev/ttyl1')
    sh(b'grep "^NPTY" /sys/conf/BIONIC')
    npty = int(re.search(rb'NPTY\s+(\d+)', c.before).group(1))
    gone = '0123456789abcdef'[npty:]
    if gone:
        sh(f'cd /dev; rm -f ptyp[{gone}] ttyp[{gone}]; cd /'.encode())
    sh(b'ls /dev')
    sh(b'umount /dev/xp0g; sync; sync')
    c.sendline(b'halt')
    c.expect(rb'sim> ', timeout=120)
    mark('installed')

    # From block 0 through hpuboot and /boot to the kernel, as the board
    # boots it.
    c.sendline(b'boot rp0')
    c.expect(rb'Boot from xp\(0,0,0\) at 0176700', timeout=120)
    c.expect(rb': ')
    for _ in range(5):  # the simulator's console may drop the first Return
        c.sendline(b'')
        if c.expect([rb'xp 0 csr 176700 vector 254 attached',
                     pexpect.TIMEOUT], timeout=60) == 0:
            break
    c.expect(rb'\r\n# ', timeout=600)
    mark('booted from the disk')
    c.sendline(b'halt')
    c.expect(rb'HALT instruction', timeout=600)
    c.expect(rb'sim> ', timeout=120)
    c.sendline(b'exit')
    c.expect(pexpect.EOF)
    os.remove(ini)
    if files:
        os.remove(files_tape)
    os.replace(new, image)
    mark(f'{image} written')
    log.close()


if __name__ == '__main__':
    main(sys.argv[1:])
