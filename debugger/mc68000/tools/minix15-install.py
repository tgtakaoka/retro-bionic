#!/usr/bin/env python3
"""Build Minix for the 68000 boards with Minix for the Atari ST.

    debugger/mc68000/tools/minix15-install.py HATARI MINIX BUNDLE OUT [FILE...]

Runs hatari-fetch.py's emulator (HATARI is its directory) on the
Minix-ST 1.5 disks minix15-fetch.py fetched into MINIX, with an ACSI hard
disk of four partitions: 1 the distribution's /usr, merged from
disk03-disk09, where the build runs; 2 and 3 the board's disks; 4 a
/tmp, as the compiler's files outgrow the RAM disk.

It boots the floppies, logs in as bin at the keyboard, starts a shell
on the serial line and becomes root there; the rest goes over the
serial line. The files in BUNDLE, and each FILE, go in as a tar on a
floppy in drive B,
and its build.sh runs with /usr on partition 1: it builds the system
and the board's disks, the root with the system as /minix, which
minix15.asm boots. Then OUT/minix15a.dsk and OUT/minix15b.dsk are taken from
partitions 2 and 3. OUT/minix15-dist.img keeps the hard disk as the
distribution filled it, for the next run.
OUT/minix15-install.log is the serial line's transcript, which goes to
stdout too.
"""
import io
import os
import shutil
import struct
import subprocess
import sys
import tarfile
import tempfile
import time

import pexpect
import pexpect.fdpexpect

FLOPPY = 737280         # a 720K disk, as Minix-ST's dd0 and dd1 take
SECTOR = 512
PART_SECTORS = 65536    # 32 MB, a board disk: hd32
PARTS = 4
# Minix takes a partition whose flag is nonzero; TOS boots one with bit 0
# set, and EmuTOS would boot the hard disk instead of the Minix floppy.
PART_FLAG = 0x02
PART_ID = b'MIX'

BUILD_TIMEOUT = 4 * 3600

# The ST keyboard's scan codes, a US layout: character -> (code, shift).
KEYS = {'\n': (0x1C, False), ' ': (0x39, False)}
for row, code in (('1234567890-=', 0x02), ('qwertyuiop[]', 0x10),
                  ("asdfghjkl;'`", 0x1E), ('zxcvbnm,./', 0x2C)):
    for i, c in enumerate(row):
        KEYS[c] = (code + i, False)
for row, code in (('!@#$%^&*()_+', 0x02), ('QWERTYUIOP{}', 0x10),
                  ('ASDFGHJKL:"~', 0x1E), ('ZXCVBNM<>?', 0x2C)):
    for i, c in enumerate(row):
        KEYS[c] = (code + i, True)
KEYS['\\'] = (0x2B, False)
KEYS['|'] = (0x2B, True)


class Tee:
    """The serial line to the log and to stdout."""

    def __init__(self, *files):
        self.files = files

    def write(self, data):
        for f in self.files:
            f.write(data)

    def flush(self):
        for f in self.files:
            f.flush()


def hard_disk(path):
    """An AHDI root sector with PARTS partitions of PART_SECTORS each."""
    root = bytearray(SECTOR)
    struct.pack_into('>I', root, 0x1C2, PARTS * PART_SECTORS + 1)
    for i in range(PARTS):
        struct.pack_into('>B3sII', root, 0x1C6 + 12 * i, PART_FLAG, PART_ID,
                         1 + i * PART_SECTORS, PART_SECTORS)
    with open(path, 'wb') as f:
        f.write(root)
        f.truncate(SECTOR + PARTS * PART_SECTORS * SECTOR)


def partition(image, n, path):
    with open(image, 'rb') as f:
        f.seek(SECTOR + (n - 1) * PART_SECTORS * SECTOR)
        data = f.read(PART_SECTORS * SECTOR)
    with open(path, 'wb') as f:
        f.write(data)


def floppy_of(files, path):
    """|files| as a flat tar on a raw floppy: Minix's tar makes no
    directories."""
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode='w', format=tarfile.USTAR_FORMAT) as tar:
        for f in files:
            info = tar.gettarinfo(f, arcname=os.path.basename(f))
            info.uid = info.gid = 0
            info.uname = info.gname = ''
            info.mode = 0o755 if info.mode & 0o100 else 0o644
            with open(f, 'rb') as data:
                tar.addfile(info, data)
    data = buf.getvalue()
    if len(data) > FLOPPY:
        sys.exit(f'{path}: {len(data)} bytes do not fit a floppy')
    with open(path, 'wb') as f:
        f.write(data + bytes(FLOPPY - len(data)))


class Hatari:
    """Hatari without a window: commands through a FIFO, the serial line
    through two more."""

    def __init__(self, hatari, minix, work, disk, log):
        self.minix = minix
        self.cmds = os.path.join(work, 'cmd.fifo')
        rin = os.path.join(work, 'rs232.in')
        rout = os.path.join(work, 'rs232.out')
        for p in (rin, rout):
            os.mkfifo(p)
        # Opened both ways, so neither side waits for the other to open.
        self.rin = os.open(rin, os.O_RDWR)
        self.rout = os.open(rout, os.O_RDWR)
        args = [os.path.join(hatari, 'hatari', 'build', 'src', 'hatari'),
                '--tos', os.path.join(hatari, 'etos256us.img'),
                '--machine', 'st', '--memsize', '4', '--sound', 'off',
                '--confirm-quit', 'off', '--cmd-fifo', self.cmds,
                '--log-file', os.path.join(work, 'hatari.log'),
                '--rs232-in', rin, '--rs232-out', rout,
                '--acsi', f'0={disk}',
                '--disk-a', os.path.join(minix, 'disk01.st')]
        env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
        self.p = subprocess.Popen(args, env=env, stdout=subprocess.DEVNULL,
                                  stderr=subprocess.STDOUT)
        for _ in range(100):
            if os.path.exists(self.cmds):
                break
            time.sleep(0.1)
        else:
            sys.exit('hatari: no command FIFO')
        self.f = open(self.cmds, 'w')
        self.s = pexpect.fdpexpect.fdspawn(self.rout, encoding='latin-1',
                                          timeout=120)
        self.s.logfile_read = log

    def command(self, line):
        self.f.write(line + '\n')
        self.f.flush()

    def option(self, opt):
        self.command(f'hatari-option {opt}')
        time.sleep(1)

    def type(self, text):
        """Keys at the ST keyboard, the console."""
        for ch in text:
            code, shift = KEYS[ch]
            if shift:
                self.command('hatari-event keydown 0x2a')
                time.sleep(0.05)
            self.command(f'hatari-event keypress 0x{code:02x}')
            time.sleep(0.1)
            if shift:
                self.command('hatari-event keyup 0x2a')
                time.sleep(0.05)

    def send(self, text):
        os.write(self.rin, text.encode('latin-1'))

    def sh(self, line, timeout=600, prompt='# '):
        """A command at the serial shell, which echoes it; its output."""
        self.send(line + '\n')
        self.s.expect_exact(line, timeout=timeout)
        self.s.expect_exact('\n' + prompt, timeout=timeout)
        return self.s.before

    def quit(self):
        try:
            self.command('hatari-shortcut quit')
            self.p.wait(timeout=10)
        except (OSError, subprocess.TimeoutExpired):
            self.p.kill()


def boot(h):
    """The floppies to a root shell on the serial line. The keyboard is
    typed blind at the ST's own speed, so the waits hold on any host;
    fast forward comes on once the serial shell answers."""
    disk = lambda n: os.path.join(h.minix, f'disk0{n}.st')
    time.sleep(15)                      # TOS runs disk01's boot sector
    h.option(f'--disk-a {disk(2)}')     # the root, to the RAM disk
    h.type('\n')
    time.sleep(40)
    h.option(f'--disk-a {disk(3)}')     # /usr, which /etc/rc mounts
    h.type('\n')
    time.sleep(15)
    h.type('120691120000\n')            # /etc/rc's date
    time.sleep(5)
    h.type('bin\n')                     # bin has no password
    time.sleep(5)
    h.type('sh </dev/tty1 >/dev/tty1 2>&1 &\n')
    h.s.expect_exact('$ ', timeout=60)
    h.option('--fast-forward on')
    # tty1 starts raw, where su reads one character of the password.
    h.send('stty -raw -cbreak echo\n')
    h.s.expect_exact('$ ')
    h.send('su\n')
    h.s.expect_exact('Password:')
    time.sleep(1)
    h.send('Geheim\n')                  # root's, as Minix 1.x shipped it
    h.s.expect_exact('# ')


def distribute(h):
    """Partition 1 as the distribution's /usr: disk03 from /usr, then
    disk04-disk09 one by one from drive B."""
    h.sh('mkfs /dev/hd1 32768')
    h.sh('mkdir /fd; /etc/mount /dev/hd1 /user')
    h.sh('cpdir -ms /usr /user', timeout=1800)
    for n in range(4, 10):
        h.option(f'--disk-b {os.path.join(h.minix, f"disk0{n}.st")}')
        h.sh('/etc/mount /dev/dd1 /fd')
        h.sh('cpdir -ms /fd /user', timeout=1800)
        h.sh('/etc/umount /dev/dd1')
    h.sh('/etc/umount /dev/hd1; sync')


def build(h, bundle):
    """/usr on partition 1, /tmp on 4, BUNDLE's build.sh."""
    h.sh('/etc/umount /dev/dd0')
    h.sh('/etc/mount /dev/hd1 /usr')
    h.sh('mkfs /dev/hd4 32768')
    h.sh('/etc/mount /dev/hd4 /tmp; chmod 777 /tmp')
    h.option(f'--disk-b {bundle}')
    h.sh('mkdir /tmp/bundle; cd /tmp/bundle; tar xf /dev/dd1')
    out = h.sh('sh build.sh; echo build.sh $?', timeout=BUILD_TIMEOUT)
    if 'build.sh 0' not in out:
        sys.exit('build.sh failed')
    h.sh('sync')


def main(argv):
    if len(argv) < 4:
        sys.exit(__doc__)
    hatari, minix, bundle_dir, out, *extra = argv
    os.makedirs(out, exist_ok=True)
    for f in ('minix15a.dsk', 'minix15b.dsk'):
        if os.path.exists(os.path.join(out, f)):
            os.remove(os.path.join(out, f))
    dist = os.path.join(out, 'minix15-dist.img')
    log = open(os.path.join(out, 'minix15-install.log'), 'w', encoding='latin-1')
    tee = Tee(log, sys.stdout)
    with tempfile.TemporaryDirectory(prefix='minix15-install-') as work:
        disk = os.path.join(work, 'hd.img')
        if not os.path.exists(dist):
            hard_disk(disk)
            h = Hatari(hatari, minix, work, disk, tee)
            try:
                boot(h)
                distribute(h)
            finally:
                h.quit()
            shutil.copy(disk, dist + '.tmp')
            os.rename(dist + '.tmp', dist)
            for p in ('cmd.fifo', 'rs232.in', 'rs232.out'):
                if os.path.exists(os.path.join(work, p)):
                    os.remove(os.path.join(work, p))
        shutil.copy(dist, disk)
        bundle = os.path.join(work, 'bundle.st')
        floppy_of(sorted(os.path.join(bundle_dir, f) for f in os.listdir(bundle_dir))
                  + extra, bundle)
        h = Hatari(hatari, minix, work, disk, tee)
        try:
            boot(h)
            build(h, bundle)
        finally:
            h.quit()
        partition(disk, 2, os.path.join(out, 'minix15a.dsk'))
        partition(disk, 3, os.path.join(out, 'minix15b.dsk'))


if __name__ == '__main__':
    main(sys.argv[1:])
