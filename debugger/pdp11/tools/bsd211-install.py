#!/usr/bin/env python3
"""Install 2.11BSD from its distribution tape onto an RP06 disk image.

    debugger/pdp11/tools/bsd211-install.py PDP11 TAPE IMAGE [FILE...]

Runs open-simh's PDP11 (simh-fetch.py's), an 11/70 with 4 MB, an RH70 with an RP06 and a
TS11 holding TAPE (bsd211-fetch.py's), and types the installation at
its console as 2.11BSD's setup document has it: the disk label (a root
of 15884 blocks, a swap of 16720, the rest /usr), mkfs, the root from
the tape, the boot block, /usr and the sources by tar, the mounts in
/etc/fstab, and /etc/dtab cut to the RH70, xp, and the second DL11,
the devices the kernel is to look for. The kernel the board boots,
/unix, is BIONIC, built from GENERIC without the drivers the board has
no device for, the RH70 alone left, and with TCP/IP and SLIP on the
second DL11; GENERIC stays as /genunix. The system comes up on the
network over the SLIP line, its clock set by ntp, in JST. wnj, Bill
Joy, has an account, as ast has on Minix. Each FILE goes into
/usr/root, from a tar on a second tape. Then boots the disk from its block 0 as the board will,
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
    """|files| as a tar on a simh tape at |path|: records, a tape mark.
    Their lines end in LF alone, which 2.11BSD's cc wants."""
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode='w', format=tarfile.USTAR_FORMAT) as tar:
        for f in files:
            info = tar.gettarinfo(f, arcname=os.path.basename(f))
            info.uid = info.gid = 0
            info.uname, info.gname = 'root', 'wheel'
            info.mode = 0o644
            with open(f, 'rb') as data:
                text = data.read().replace(b'\r\n', b'\n')
            info.size = len(text)
            tar.addfile(info, io.BytesIO(text))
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
# the board's two drives, 8 ptys, no software UNIBUS map, which only
# 18-bit controllers need, and TCP/IP with one SLIP line on a second
# DL11. The CPU type stays GENERIC, which the simulator's 11/70 runs too.
BIONIC = (('IDENT', 'BIONIC'), ('SOFUB_MAP', 'NO'), ('NPTY', '8'),
          ('NHK', '0'), ('NRAC', '0'), ('NRAD', '0'), ('NRK', '0'),
          ('NRL', '0'), ('NXPC', '1'), ('NXPD', '2'), ('NHT', '0'),
          ('NTM', '0'), ('AVIVTM', 'NO'), ('NTS', '0'), ('NTMSCP', '0'),
          ('NTMS', '0'), ('INET', 'YES'), ('NSL', '1'), ('NKL', '2'))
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
HOSTNAME = 'live-free-or-die.unix'  # DEC's UNIX licence plate; pdp11 too
ZONE = 'Japan'  # JST, UTC+9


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
    sh(b'echo "domain unix" > /etc/resolv.conf')
    sh(f'echo "nameserver {NAMESERVER}" >> /etc/resolv.conf'.encode())
    # telnetd and the other tcpd services answer the host and the other
    # guests.
    sh(f'echo "ALL: {NETWORK}" >> /etc/hosts.allow'.encode())


# A user as Minix has ast: Bill Joy's login at Berkeley, who started BSD
# and wrote vi and csh, with csh, its home under /usr/guest as
# operator's is.
USER, UID, GID = 'wnj', 100, 10  # staff
# crypt(3) of its password, berkeley, which passwd refuses as all lower
# case, even root's.
PASSWORD = 'bj3Rmlg7spxY.'
NAME, USER_HOME = 'Bill Joy', '/usr/guest/wnj'
CSHRC = r"""set path=(/bin /usr/ucb /usr/bin /usr/new /usr/local /usr/games .)
set history=30
if ($?prompt) set prompt="% "
"""
# root's terminal question, as ast's .profile asks one on Minix.
LOGIN = r"""stty dec erase ^H kill ^U intr ^C eof ^D
if ( "$TERM" == dialup || "$TERM" == network ) then
  setenv TERM vt100
  echo -n "Terminal ($TERM)? "
  set argv = "$<"
  if ( "$argv" != '' ) setenv TERM "$argv"
endif
"""


def install_user(sh):
    """USER, with its password and a home."""
    # As vipw does: mkpasswd -p hashes master.passwd and writes the
    # passwd the others read, which take the place of the old.
    sh(f"cd /etc; echo '{USER}:{PASSWORD}:{UID}:{GID}::0:0:{NAME}:"
       f"{USER_HOME}:/bin/csh' >> master.passwd; mkpasswd -p master.passwd"
       .encode())
    sh(b'mv master.passwd.dir passwd.dir; mv master.passwd.pag passwd.pag; '
       b'mv master.passwd.orig passwd; cd /')
    sh(f'mkdir {USER_HOME}'.encode())
    for name, text in (('.cshrc', CSHRC), ('.login', LOGIN)):
        sh(f"cat > {USER_HOME}/{name} <<'EOF'\n{text}EOF".encode())
    sh(f'cd {USER_HOME}; chown {USER} . .??*; chgrp staff . .??*; '
       f'ls -la; cd /'.encode())
    sh(f'grep {USER} /etc/passwd'.encode())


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
set dli enable
set dli lines=1
set dlo0 8b
""")  # the SLIP line, 8 bits wide for SLIP's framing bytes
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
    for k, v in BIONIC:
        sh(b'sed -e "s/^%s[ \t][ \t]*[^ \t]*/%s\t\t%s/" BIONIC > B; mv B BIONIC'
           % (k.encode(), k.encode(), v.encode()))
    sh(b'./config BIONIC; cd ../BIONIC')
    # Without the drivers the base is not over the 48 KB /boot asks of an
    # overlaid kernel, and an overlay goes empty before full ones, which
    # checksys refuses. INET's Makefile keeps the drivers in the base and
    # its own overlays, of which only the last, OV9, goes empty; the base
    # takes ufs_disksubr.o from OV7.
    sh(b'sed -e "s/xp\\.o quota_subr\\.o$/& ufs_disksubr.o/" '
       b'-e "s/^OV7=\\(.*\\)ufs_disksubr\\.o /OV7=\\1/" Makefile > M; '
       b'mv M Makefile')
    sh(b'make > make.log 2>&1; echo make=$?; tail -3 make.log', timeout=3600)
    built = re.search(rb'make=0\r?\n', c.before)
    sh(b'grep -c "NOT BOOTABLE" make.log')
    if not built or not re.search(rb'\n0\r?$', c.before):
        sys.exit('bsd211-install: BIONIC is not bootable, see /sys/BIONIC/make.log')
    sh(b'size unix netnix')
    sh(b'mv /unix /genunix; cp unix /unix; cp netnix /netnix; cd /')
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
    install_net(sh, mark)
    install_user(sh)
    mark(f'{USER} added')
    # /dev keeps the nodes of the devices BIONIC has: the tapes, the other
    # disks, the DH lines and the ptys past NPTY go.
    sh(b'cd /dev; rm -f *mt* ra* rra* rl* rrl* ram rram ttyS*; cd /')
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
