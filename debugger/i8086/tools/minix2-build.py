#!/usr/bin/env python3
"""Builds Minix 2.0.4 for the 8086 board on the host.

    minix2-build.py system FETCHED BUNDLE WORK OUT
    minix2-build.py user USER OUT

FETCHED is what minix2-fetch.py downloaded (the distribution and the
runner's Python); BUNDLE is samples/i8086/minix2. In WORK, the
distribution's root and /usr become one tree, where Minix's own tools
under minix2-run.py build the board's kernel (BUNDLE/build.sh). system
writes OUT/minix2c.dsk, the 32 MB hard disk: Minix's masterboot, the
root file system with the boot monitor and /minix on partition 0, /usr
on 1. user writes OUT/minix2d.dsk, a disk of one file system holding
the files in USER.
"""
import os
import re
import shutil
import subprocess
import sys

TOOLS = os.path.dirname(os.path.abspath(__file__))
RUN = os.path.join(TOOLS, 'minix2-run.py')
DISK = os.path.join(TOOLS, 'minix2-disk.py')

# hd32's sectors: the MBR's track, then root and /usr.
ROOT_START, ROOT_BLOCKS, ROOT_INODES = 16, 4088, 1024
USR_START, USR_BLOCKS, USR_INODES = 8192, 28672, 6144
USER_START, USER_BLOCKS, USER_INODES = 16, 32760, 2048
# /dev keeps the kernel's devices: the BIOS's two hard disks with their
# partitions, the console, tty00 on USART2, two ptys and memory; and the
# TCP/IP devices, which inet makes the rest of from /dev/ip.
DEVICES = re.compile(r'dev/(c0d[01](p[0-3])?|console|tty|tty00|[pt]typ[01]|'
                     r'log|mem|kmem|null|ram|(ip|tcp|udp)0?)$')
# Files the build adds or changes get the release's time.
TIME = 1061769600   # 2003-08-25, Minix 2.0.4


def run(*args, **kw):
    print('+', ' '.join(args), flush=True)
    subprocess.run(args, check=True, **kw)


def disk(*args):
    run(sys.executable, '-I', DISK, *args)


def fix_nopt(path):
    """The 8086 optimizer loses two names of a file that has more than
    216 when its allocator moves from the 6400-byte buffer on main()'s
    stack to sbrk(); boot.c has that many. Leaving the buffer out keeps
    them all."""
    with open(path, 'rb') as f:
        image = bytearray(f.read())
    at = 32 + 0xB0       # main()'s call coreinit(buffer, buffer + 6400)
    if image[at:at + 3] != b'\xe8\x07\x18':
        sys.exit('%s: not the 2.0.4 optimizer' % path)
    image[at:at + 3] = b'\x90\x90\x90'
    with open(path, 'wb') as f:
        f.write(image)


def trim_dev(meta):
    with open(meta, encoding='latin-1') as f:
        lines = [l for l in f if not l.startswith('dev/') or
                 DEVICES.match(l.split()[0])]
    with open(meta, 'w', encoding='latin-1') as f:
        f.writelines(lines)


def system(fetched, bundle, work, out):
    python = os.path.join(fetched, 'venv', 'bin', 'python')
    tree = os.path.join(work, 'tree')

    def minix(cwd, *args):
        run(python, '-I', RUN, tree, '-C', cwd, *args)

    if os.path.exists(work):
        shutil.rmtree(work)
    os.makedirs(tree)
    disk('extract', os.path.join(fetched, 'ROOT.MNX'), tree)
    usr = os.path.join(tree, 'usr')
    disk('extract', os.path.join(fetched, 'USR.MNX'), usr)
    for taz in ('USR.TAZ', 'SYS.TAZ'):
        disk('taz', os.path.join(fetched, taz), usr)
    # mkfs and fsck look for the mounts.
    open(os.path.join(tree, 'etc', 'mtab'), 'w').close()
    fix_nopt(os.path.join(usr, 'lib', 'nopt'))
    trim_dev(os.path.join(tree, '.meta'))

    stage = os.path.join(tree, 'tmp', 'bionic')
    shutil.copytree(bundle, stage)
    minix('/tmp/bionic', '/bin/sh', 'build.sh')
    shutil.rmtree(stage)

    # The file systems, checked by Minix's fsck, and the boot monitor's
    # addresses in the root's boot block.
    img = os.path.join(tree, 'tmp')
    disk('mkfs', os.path.join(img, 'root.img'), str(ROOT_BLOCKS),
         str(ROOT_INODES), tree, '--time', str(TIME), '--empty', 'usr')
    disk('mkfs', os.path.join(img, 'usr.img'), str(USR_BLOCKS),
         str(USR_INODES), usr, '--time', str(TIME))
    for fs in ('root.img', 'usr.img'):
        minix('/tmp', 'fsck', fs)
    minix('/tmp', 'installboot', '-d', 'root.img', '/usr/mdec/bootblock',
          'boot')

    # The board's RAM goes on past 640K to the BIOS at FE000H: inet and
    # its daemons need more than the PC's 640K leaves.
    c = os.path.join(img, 'minix2c.dsk')
    disk('disk', c, '%d:%s:boot' % (ROOT_START, os.path.join(img, 'root.img')),
         '%d:%s' % (USR_START, os.path.join(img, 'usr.img')),
         '--params', 'rootdev=c0d0p0\\nc0=bios\\n'
         'memory=800:9F800,A0000:50000\\n'
         'minix(=,Start Minix) {boot}\\n'
         'net(n,Start Minix on the network) {servers=inet;boot}\\n')
    minix('/tmp', 'installboot', '-m', 'minix2c.dsk', '/usr/mdec/masterboot')
    os.makedirs(out, exist_ok=True)
    shutil.move(c, os.path.join(out, 'minix2c.dsk'))
    shutil.rmtree(work)


def user(userdir, out):
    img = os.path.join(out, 'minix2d.img')
    disk('mkfs', img, str(USER_BLOCKS), str(USER_INODES), userdir,
         '--time', str(TIME))
    disk('disk', os.path.join(out, 'minix2d.dsk'), '%d:%s' % (USER_START, img))
    os.unlink(img)


def main():
    a = [os.path.abspath(x) for x in sys.argv[2:]]
    if len(sys.argv) == 6 and sys.argv[1] == 'system':
        system(*a)
    elif len(sys.argv) == 4 and sys.argv[1] == 'user':
        user(*a)
    else:
        sys.exit(__doc__.strip())


if __name__ == '__main__':
    main()
