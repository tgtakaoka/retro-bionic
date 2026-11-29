#!/usr/bin/env python3
"""Install 2.11BSD from its distribution tape onto an MSCP disk image.

    debugger/pdp11/tools/bsd211-install.py [--net] PDP11 TAPE IMAGE [FILE...]

Runs open-simh's PDP11 (simh-fetch.py's), an 11/73 with 4 MB, an RQDX3 with an RD54 and a
TS11 holding TAPE (bsd211-fetch.py's), and types the installation at
its console as 2.11BSD's setup document has it: the disk label (a root
of 15884 blocks, a swap of 16720, the rest /usr), mkfs, the root from
the tape, the boot block, /usr and the sources by tar, the mounts in
/etc/fstab, and /etc/dtab cut to the MSCP controller, the one device
the kernel is to look for. Each FILE goes into /usr/root, from a tar on
a second tape. With --net the kernel the board boots is BIONIC, built
from the sources with TCP/IP and SLIP, GENERIC staying as /genunix,
and the system comes up on the network over the SLIP line, which dtab
lists too, its clock set by ntp, in JST. Then boots the disk from its
block 0 as the board will,
to the single-user prompt, and halts. IMAGE is the RD54's 311200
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
SWAP_BLOCKS = 16720

# The SLIP link: the board's second DL11 (176500, vector 300, tty unit 1)
# to the host, where scripts/bionic-slirp.py routes it through libslirp.
ADDRESS = '10.211.0.2'
GATEWAY = '10.211.0.1'
NAMESERVER = '8.8.8.8'
HOSTNAME = 'pdp11.home.arpa'
ZONE = 'Japan'  # JST, UTC+9
# GENERIC's settings BIONIC changes: the J11's CPU type, TCP/IP with one
# SLIP line, a second DL11, ptys for telnetd, and none of the drivers the
# board lacks, which would overflow the kernel's text.
BIONIC = (('IDENT', 'BIONIC'), ('PDP11', '73'), ('NKL', '2'),
          ('INET', 'YES'), ('NSL', '1'), ('NPTY', '8'), ('SOFUB_MAP', 'NO'),
          ('NHK', '0'), ('NRK', '0'), ('NRL', '0'), ('NXPC', '0'),
          ('NXPD', '0'), ('NHT', '0'), ('NTM', '0'), ('AVIVTM', 'NO'),
          ('NTS', '0'), ('NTMSCP', '0'), ('NTMS', '0'))



def install_net(sh, mark):
    """BIONIC as /unix and the network over the SLIP line."""
    # One setting a line: the console takes no more than 256 characters.
    sh(b'cd /sys/conf; cp GENERIC BIONIC')
    for k, v in BIONIC:
        sh(b'sed -e "s/^%s[ \t][ \t]*[^ \t]*/%s\t\t%s/" BIONIC > B; mv B BIONIC'
           % (k.encode(), k.encode(), v.encode()))
    sh(b'./config BIONIC; cd ../BIONIC; make > make.log 2>&1; tail -3 make.log',
       timeout=3600)
    sh(b'size unix netnix')
    sh(b'cp /unix /genunix; cp unix netnix /; cd /')
    mark('BIONIC kernel built')
    # The board emulates the console, the line clock, the MSCP disk and
    # the SLIP line, so autoconfig is to look for those alone.
    sh(b'grep "^ra" /etc/dtab > /etc/dtab.new; mv /etc/dtab.new /etc/dtab')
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
    # telnetd and the other tcpd services answer the host.
    sh(f'echo "ALL: {GATEWAY}" >> /etc/hosts.allow'.encode())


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
        f.write(f"""set cpu 11/73
set cpu 4m
set rq enable
set rq rqdx3
set rq0 rd54
set rq1 disable
set rq2 disable
set rq3 disable
set ts enable
set rl disable
set rp disable
set rx disable
set tq disable
set xq disable
set dz disable
""")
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
    for cmd in (f'attach rq0 {new}', f'attach -r ts0 {tape}', 'boot ts0'):
        c.expect(rb'sim> ')
        c.sendline(cmd.encode())
    c.expect(rb'Boot from ts\(0,0,0\) at 017252[02]')
    c.expect(rb': ')
    mark('tape boot')

    # disklabel, tape file 1: single keys at its menus, Return after a value.
    c.sendline(b'ts(0,1)')
    c.expect(rb'Disk\? ')
    c.sendline(b'ra(0,0)')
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
    c.sendline(b'ra(0,0)')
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
    c.sendline(b'ra(0,0)')
    c.expect(rb'Last chance before scribbling on .*\. ')
    c.sendline(b'')
    c.expect(rb'End of tape')
    c.expect(rb': ')
    mark('root restored')

    c.sendline(b'ra(0,0)unix')
    c.expect(rb'erase .* kill .* intr .*\r\n# ', timeout=600)
    mark('GENERIC up single-user')

    def sh(cmd, timeout=900):
        c.sendline(cmd)
        c.expect(rb'\r\n# ', timeout=timeout)

    # The label is block 1; the boot block goes to block 0.
    sh(b'dd if=/mdec/rauboot of=/dev/rra0a bs=512 count=1')
    sh(b'echo "/dev/ra0a\t/\tufs\trw\t1\t1" > /etc/fstab')
    sh(b'echo "/dev/ra0b\tnone\tswap\tsw\t0\t0" >> /etc/fstab')
    sh(b'echo "/dev/ra0g\t/usr\tufs\trw\t1\t2" >> /etc/fstab')
    sh(b'cd /dev; rm -f *mt*; ./MAKEDEV ts0; sync')
    sh(b'newfs ra0g')
    sh(b'mount /dev/ra0g /usr; umask 22; cd /usr')
    sh(b'mt rew; mt -f /dev/rmt12 fsf 6')
    sh(b'tar xpbf 20 /dev/rmt12', timeout=3600)
    mark('/usr unpacked')
    sh(b'mkdir src; cd src; mt -f /dev/rmt12 fsf')
    sh(b'tar xpbf 20 /dev/rmt12', timeout=3600)
    sh(b'mt -f /dev/rmt12 fsf')
    sh(b'tar xpbf 20 /dev/rmt12', timeout=3600)
    mark('sources unpacked')
    sh(b'cd /; chmod 755 / /usr /usr/src /usr/src/sys')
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
        # The board emulates the console, the line clock and the MSCP
        # disk, so autoconfig is to look for that disk alone.
        sh(b'grep "^ra" /etc/dtab > /etc/dtab.new; mv /etc/dtab.new /etc/dtab')
        sh(b'cat /etc/dtab')
    sh(b'umount /dev/ra0g; sync; sync')
    c.sendline(b'halt')
    c.expect(rb'sim> ', timeout=120)
    mark('installed')

    # From block 0 through rauboot and /boot to the kernel, as the board
    # boots it.
    c.sendline(b'boot rq0')
    c.expect(rb'Boot from ra\(0,0,0\) at 0172150', timeout=120)
    c.expect(rb': ')
    for _ in range(5):  # the simulator's console may drop the first Return
        c.sendline(b'')
        if c.expect([rb'ra0: RD54', pexpect.TIMEOUT], timeout=60) == 0:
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
