#!/usr/bin/env python3
"""Install Unix V6 from its distribution tape's disks onto an RP06 image.

    debugger/pdp11/tools/v6-install.py PDP11 DISKS IMAGE [FILE...]

Runs open-simh's PDP11 (simh-fetch.py's), an 11/40 with 256 KB and an
RK11 holding the tape's three RK05 disks from DISKS (v6-fetch.py's
rk0.dsk-rk2.dsk), and types V6's setup at its console:

  - boots the tape's rkunix single-user;
  - builds /unix from /usr/sys for the 11/40 (m40.s) with the hp driver
    alone, the RP04's, which runs an RP06 too, its root and swap on
    hp0, and makes /dev's nodes for hp0-hp2;
  - adds the mounts of hp1 on /usr/source and hp2 on /usr/doc to
    /etc/rc;
  - types each FILE into /usr/mandel, reading it back to check it;
  - puts the RP04 boot block, hpuboot, in block 0 and checks the root
    with icheck and dcheck.

The three disks then go into the pack where hp.c's partitions start:
the root at cylinder 0, /usr/source at 44 and /usr/doc at 201. Then
boots the pack on an RP06 alone from its block 0, as the board will,
and checks the mounts and the root. Each step's output is checked
before the next. IMAGE is the RP06's 340670 blocks; IMAGE.log is the
console's transcript.
"""
import os
import re
import sys
import time

import pexpect

BLOCK = 512
RK05_BLOCKS = 4872
DRIVES = 3
RP06_BLOCKS = 815 * 19 * 22
CYLINDER_BLOCKS = 19 * 22
# hp.c's partitions 0-2, where the tape's disks go.
PARTITIONS = [0, 44, 201]
SAMPLES = '/usr/mandel'
CONF = ['hp']
NODES = ['hp0 b 6 0', 'hp1 b 6 1', 'hp2 b 6 2',
         'rhp0 c 14 0', 'rhp1 c 14 1', 'rhp2 c 14 2']
RC = ['/etc/mount /dev/hp1 /usr/source', '/etc/mount /dev/hp2 /usr/doc']
# After a newline the console sends a CR and DELs as fill.
PROMPT = rb'\n[\r\x7f]*# '


def fail(why):
    sys.exit('v6-install: ' + why)


class V6:
    def __init__(self, pdp11, ini, log):
        self.c = pexpect.spawn(pdp11, [ini], timeout=60, logfile=log, echo=False)
        self.c.expect(rb'sim> ')

    def boot(self, drive, kernel):
        """|drive|'s block 0, then |kernel| single-user to its # prompt."""
        c = self.c
        c.sendline(b'boot ' + drive.encode())
        c.expect(rb'@')
        c.sendline(kernel.encode())
        c.expect(rb'mem = ')
        c.expect(PROMPT)
        self.sh('stty -lcase')

    def sh(self, line, timeout=120, expect=None, quiet=True):
        """Run |line| at the # prompt; its output, checked."""
        self.c.sendline(line.encode())
        self.c.expect(PROMPT, timeout=timeout)
        out = self.c.before.decode('latin-1').replace('\r', '').replace('\x7f', '')
        # The first line is the command's echo.
        body = out.partition('\n')[2]
        if body:
            body += '\n'
        if 'panic' in out:
            fail('%s: panic' % line)
        if expect is not None and expect not in body:
            fail('%s: no %r in %r' % (line, expect, body))
        if quiet and expect is None and body.strip():
            fail('%s: unexpected output %r' % (line, body))
        return body

    def type(self, text):
        """|text| into a program reading the console, then ^D."""
        self.c.send(text.encode('latin-1') + b'\x04')
        self.c.expect(PROMPT)

    def halt(self):
        for _ in range(3):
            self.sh('sync')
        time.sleep(1)
        self.c.sendcontrol('e')
        self.c.expect(rb'sim> ')

    def exit(self):
        self.c.sendline(b'exit')
        self.c.expect(pexpect.EOF)


def build_kernel(v6):
    v6.sh('chdir /usr/sys/conf')
    v6.sh('cc mkconf.c', 300)
    v6.sh('mv a.out mkconf')
    # mkconf reads device names up to "done".
    v6.c.sendline(b'./mkconf')
    for name in CONF + ['done']:
        v6.c.sendline(name.encode())
    v6.c.expect(PROMPT)
    if b'cannot find' in v6.c.before:
        fail('mkconf: unknown device')
    v6.sh('as m40.s', 300)
    v6.sh('mv a.out m40.o')
    v6.sh('cc -c c.c', 300)
    v6.sh('as l.s', 300)
    v6.sh('ld -x a.out m40.o c.o ../lib1 ../lib2', 300)
    v6.sh('ls a.out', expect='a.out')
    v6.sh('rm /unix')
    v6.sh('mv a.out /unix')
    for node in NODES:
        v6.sh('/etc/mknod /dev/' + node)


def put_file(v6, path):
    name = os.path.basename(path)
    with open(path) as f:
        text = f.read()
    if '#' in text or '@' in text:
        fail('%s: # and @ are the console\'s erase and kill' % path)
    v6.c.sendline(('cat >%s/%s' % (SAMPLES, name)).encode())
    time.sleep(0.5)
    v6.type(text)
    back = v6.sh('cat %s/%s' % (SAMPLES, name), quiet=False)
    # The console may print tabs as spaces.
    if back not in (text, text.expandtabs()):
        fail('%s: reads back different' % name)


def simh_ini(path, attach):
    with open(path, 'w') as f:
        f.write('set cpu 11/40\nset cpu 256k\n')
        # V6 sends a parity bit; 173030 in the switches boots single-user.
        f.write('set tto 7b\ndeposit sr 173030\n')
        for dev in ('rl', 'rk', 'rp', 'rx', 'tm', 'hk', 'rq', 'tq', 'ts', 'xq',
                    'dz'):
            f.write('set %s disable\n' % dev)
        f.write(attach)


def main(argv):
    if len(argv) < 3:
        sys.exit(__doc__)
    pdp11, disks, image = argv[:3]
    files = argv[3:]
    pdp11 = os.path.abspath(pdp11)
    drives = [os.path.abspath('%s.rk%d' % (image, d)) for d in range(DRIVES)]
    for d, path in enumerate(drives):
        with open(os.path.join(disks, 'rk%d.dsk' % d), 'rb') as f:
            data = f.read()
        with open(path, 'wb') as f:
            f.write(data.ljust(RK05_BLOCKS * BLOCK, b'\0'))
    ini = os.path.abspath(image + '.ini')
    simh_ini(ini, 'set rk enable\n' + ''.join(
        'attach rk%d %s\n' % (d, path) for d, path in enumerate(drives)))
    log = open(image + '.log', 'wb')
    t0 = time.time()

    def mark(what):
        print(f'{time.time() - t0:6.0f} s  {what}', flush=True)

    v6 = V6(pdp11, ini, log)
    v6.boot('rk0', 'rkunix')
    mark('rkunix up single-user')
    build_kernel(v6)
    mark('/unix built')
    v6.sh('mkdir /usr/doc')
    v6.c.sendline(b'cat >>/etc/rc')
    time.sleep(0.5)
    v6.type(''.join(line + '\n' for line in RC))
    v6.sh('cat /etc/rc', expect=RC[-1], quiet=False)
    if files:
        v6.sh('mkdir ' + SAMPLES)
        for path in files:
            put_file(v6, path)
        mark(f'{len(files)} file(s) in {SAMPLES}')
    # The root's own node while it is on the RK11, gone before the board
    # sees it.
    v6.sh('/etc/mknod /dev/rrk0 c 9 0')
    v6.sh('dd if=/usr/mdec/hpuboot of=/dev/rrk0 count=1', expect='records out',
          quiet=False)
    v6.sh('sync')
    v6.sh('icheck /dev/rrk0', expect='free', quiet=False)
    v6.sh('dcheck /dev/rrk0', quiet=False)
    v6.sh('rm /dev/rrk0')
    v6.halt()
    v6.exit()
    mark('installed')

    new = os.path.abspath(image + '.new')
    with open(new, 'wb') as out:
        out.truncate(RP06_BLOCKS * BLOCK)
        for path, cylinder in zip(drives, PARTITIONS):
            with open(path, 'rb') as f:
                out.seek(cylinder * CYLINDER_BLOCKS * BLOCK)
                out.write(f.read())
    simh_ini(ini, 'set rp enable\nset rp0 rp06\nset rp1 disable\n'
             'attach rp0 %s\n' % new)

    # From block 0 to the new kernel on the RP06 alone, as the board
    # boots it.
    v6 = V6(pdp11, ini, log)
    v6.boot('rp0', 'unix')
    mark('/unix up single-user from the RP06')
    for line in RC:
        v6.sh(line)
    v6.sh('ls /usr/source /usr/doc', expect='sys', quiet=False)
    v6.sh('/etc/umount /dev/hp1')
    v6.sh('/etc/umount /dev/hp2')
    v6.sh('ls ' + SAMPLES, quiet=False)
    v6.sh('icheck /dev/rhp0', expect='free', quiet=False)
    v6.halt()
    v6.exit()
    log.close()
    mark('booted from the disk')

    os.replace(new, image)
    for path in drives + [ini]:
        os.remove(path)
    mark(f'{image} written')


if __name__ == '__main__':
    main(sys.argv[1:])
