#!/usr/bin/env python3
"""Make the root disk of NetBSD 2.0 for the BionicNS32016.

    debugger/ns32016/tools/netbsd20-root.py DIR PORT DISK MB

Takes the programs netbsd20-build.py built in DIR/dest, the kernel and
our own programs in DIR/extra and the files of PORT/root, and writes
them as an FFS of MB megabytes, without a disk label, to DISK. NetBSD's
own host tools do it, so nobody needs to be root.

root has no password and logs in on the console only; guest, password
netbsd, also over the network.
"""
import os
import re
import shutil
import subprocess
import sys

USR_BIN = """
awk basename bc bdes cal cap_mkdb cksum cmp col colrm column comm compress
cut dc diff dig dirname du ed egrep env ex expand expr false fgrep file find
finger fold fstat ftp getopt grep groups gunzip gzip head hexdump id ipcs
join jot last ldd leave less locate login logger logname look lorder m4 make
man mktemp more netstat nice nl nohup nslookup od passwd paste patch pr
printf renice rev rlogin rs script sed sort split su systat tail tee telnet
time top touch tput tr true tset tsort tty ul uname unexpand uniq unvis
uptime users vi vis vmstat w wall wc what whatis which who whoami xargs yes zcat
"""
USR_SBIN = """
ac arp chown chroot dev_mkdb groupadd inetd iostat mtree ntpdate pstat
pwd_mkdb swapctl sysctl syslogd traceroute trpt user useradd vipw vnconfig
"""
USR_LIBEXEC = 'ftpd getty telnetd utmp_update'
# For devices, file systems and networks the kernel does not have.
NOT_SBIN = """
atactl bim brconfig ccdconfig cgdconfig dhclient dhclient-script dkctl
dump_lfs fsck_ext2fs fsck_lfs fsck_msdos fsdb ipf ipppctl ldconfig lmcctl
mbrlabel modload modunload mount_ados mount_cd9660 mount_ext2fs
mount_filecore mount_lfs mount_msdos mount_ntfs mount_portal mount_smbfs
newbtconf newfs_lfs newfs_msdos ping6 pppoectl raidctl rdump_lfs routed rtsol
savecore scsictl setkey tbrconfig veriexecctl vinum wdogctl wsconsctl
"""
# Of libraries the disk does not have.
NOT_INCLUDE = 'cdk kadm5 kerberosIV krb5 openssl'
# The C compiler, with the headers and these libraries.
CC_BIN = 'ar as cc cpp gcc ld nm ranlib size strip'
CC_LIBEXEC = 'cc1'
CC_LIB = """
crt0.o libc.a libcrypt.a libcurses.a libgcc.a libl.a libm.a libtermcap.a
libutil.a
"""
USR_GAMES = """
arithmetic banner bcd caesar factor fortune hangman number pom ppt primes
rain random worm wump
"""
USR_SHARE = """
games/fortune/fortunes games/fortune/fortunes.dat misc/magic misc/units.lib
"""

# As they come from NetBSD's src/etc.
ETC = """
csh.cshrc csh.login disktab ftpusers gettytab group netconfig networks
nsswitch.conf profile protocols rpc services shells syslog.conf
"""

DIRECTORIES = """
dev dev/fd dev/pts etc home home/guest kern mnt proc root tmp usr/share/misc
usr/share/mk var/db var/empty var/log var/mail var/run var/tmp
"""

ZONES = """
africa antarctica asia australasia europe northamerica southamerica etcetera
backward
"""
ZONE = 'Japan'

GUEST = 'guest'
GUEST_UID, GUEST_GID = 100, 31
# crypt(3) of its password, netbsd.
GUEST_ENTRY = (f'{GUEST}:$1$bionic32$t4nAEPZcMECsC.pE/qBWZ1:{GUEST_UID}:'
               f'{GUEST_GID}::0:0:Guest:/home/{GUEST}:/bin/csh\n')

# name, major, minor, mode: conf/majors.pc532. ps and its like read the
# kernel as group kmem.
KMEM = 2
CHAR_DEVICES = [
    ('console', 0, 0, 0o600), ('tty', 1, 0, 0o666), ('mem', 2, 0, 0o640),
    ('kmem', 2, 1, 0o640), ('null', 2, 2, 0o666), ('zero', 2, 12, 0o666),
    ('drum', 4, 0, 0o640), ('klog', 7, 0, 0o600), ('tty00', 8, 0, 0o600),
    ('tty01', 8, 1, 0o600), ('stdin', 11, 0, 0o666), ('stdout', 11, 1, 0o666),
    ('stderr', 11, 2, 0o666), ('random', 29, 0, 0o444),
    ('urandom', 29, 1, 0o644), ('ksyms', 35, 0, 0o444),
    *((f'ttyp{n:x}', 5, n, 0o666) for n in range(16)),
    *((f'ptyp{n:x}', 6, n, 0o666) for n in range(16)),
    *((f'fd/{n}', 11, n, 0o666) for n in range(16)),
]
BD_BLOCK, BD_CHAR = 15, 36


class Root:
    def __init__(self, top, port):
        self.top = os.path.abspath(top)
        self.port = os.path.abspath(port)
        self.dest = os.path.join(self.top, 'dest')
        self.etc = os.path.join(self.top, 'usr/src/etc')
        self.share = os.path.join(self.top, 'usr/src/share')
        self.stage = os.path.join(self.top, 'stage')
        self.inodes = {}
        self.modes, self.groups = self.metalog()
        shutil.rmtree(self.stage, ignore_errors=True)
        for d in DIRECTORIES.split():
            os.makedirs(self.path(d), exist_ok=True)

    def path(self, name):
        return os.path.join(self.stage, name)

    def tool(self, name, *args, cwd=None):
        subprocess.run([os.path.join(self.top, 'tools/bin', name), *args],
                       cwd=cwd, check=True)

    def metalog(self):
        """The modes and groups NetBSD's unprivileged install noted."""
        with open(os.path.join(self.etc, 'group')) as f:
            gids = {line.split(':')[0]: int(line.split(':')[2]) for line in f}
        modes, groups = {}, {}
        with open(os.path.join(self.dest, 'METALOG')) as f:
            for line in f:
                name, *words = line.split()
                name = os.path.normpath(name)
                for word in words:
                    key, _, value = word.partition('=')
                    if key == 'mode':
                        modes[name] = int(value, 8)
                    elif key == 'gname':
                        groups[name] = gids[value]
        return modes, groups

    def install(self, name):
        src, dst = os.path.join(self.dest, name), self.path(name)
        if not os.path.lexists(src):
            # Some have their place in /bin or /sbin.
            base = os.path.basename(name)
            if not any(os.path.lexists(os.path.join(self.dest, d, base))
                       for d in ('bin', 'sbin')):
                sys.exit(f'{name}: not built, see DIR/log/')
            return
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        inode = os.lstat(src).st_ino
        if os.path.islink(src):
            os.symlink(os.readlink(src), dst)
        elif inode in self.inodes:
            os.link(self.inodes[inode], dst)
        else:
            shutil.copy(src, dst)
            self.inodes[inode] = dst
            with open(src, 'rb') as f:
                magic = f.read(4)
            # An a.out executable: NetBSD's magic is big endian.
            if os.access(src, os.X_OK) and magic[2:] in (b'\x01\x0b',
                                                         b'\x01\x08'):
                self.tool('ns32k--netbsd-strip', dst)

    def install_all(self):
        for d in ('bin', 'sbin'):
            for name in sorted(os.listdir(os.path.join(self.dest, d))):
                if d == 'bin' or name not in NOT_SBIN.split():
                    self.install(f'{d}/{name}')
        for d, names in (('usr/bin', USR_BIN), ('usr/sbin', USR_SBIN),
                         ('usr/libexec', USR_LIBEXEC),
                         ('usr/bin', CC_BIN), ('usr/libexec', CC_LIBEXEC),
                         ('usr/lib', CC_LIB), ('usr/games', USR_GAMES),
                         ('usr/share', USR_SHARE)):
            for name in names.split():
                self.install(f'{d}/{name}')
        shutil.copytree(os.path.join(self.dest, 'usr/include'),
                        self.path('usr/include'), symlinks=True,
                        ignore=lambda _, names: set(names) &
                        set(NOT_INCLUDE.split()))

    def copy(self, src, name):
        shutil.copy(src, self.path(name))
        os.chmod(self.path(name), 0o755 if os.access(src, os.X_OK) else 0o644)

    def configure(self):
        os.symlink('/var/tmp', self.path('usr/tmp'))
        os.symlink(f'/usr/share/zoneinfo/{ZONE}', self.path('etc/localtime'))
        misc = self.path('usr/share/misc')
        self.copy(os.path.join(self.share, 'termcap/termcap.src'),
                  'usr/share/misc/termcap')
        self.tool('nbcap_mkdb', '-l', '-f', 'termcap', 'termcap', cwd=misc)
        self.copy(os.path.join(self.share, 'mk/sys.mk'), 'usr/share/mk/sys.mk')
        self.tool('nbzic', '-d', self.path('usr/share/zoneinfo'),
                  *(os.path.join(self.share, 'zoneinfo', z)
                    for z in ZONES.split()))
        for home, dots in (('root', 'root'), (f'home/{GUEST}', 'skel')):
            for name in ('cshrc', 'login', 'profile'):
                self.copy(os.path.join(self.etc, dots, 'dot.' + name),
                          f'{home}/.{name}')
            # Short prompts, as sh has them.
            with open(self.path(f'{home}/.cshrc')) as f:
                text = f.read()
            text = re.sub(r'"`hostname -s`([#%] )"', r'"\1"', text)
            text = re.sub(r'"\$\{mch:q\}: .*"', '"% "', text)
            with open(self.path(f'{home}/.cshrc'), 'w') as f:
                f.write(text)
        for name in ETC.split():
            self.copy(os.path.join(self.etc, name), 'etc/' + name)
        files = os.path.join(self.port, 'root')
        for p, _, names in os.walk(files):
            for name in names:
                src = os.path.join(p, name)
                self.copy(src, os.path.relpath(src, files))
        with open(os.path.join(self.etc, 'master.passwd')) as f:
            passwd = re.sub(r'(?m)^root:[^:]*:', 'root::', f.read())
        with open(self.path('etc/master.passwd'), 'w') as f:
            f.write(passwd + GUEST_ENTRY)
        self.tool('nbpwd_mkdb', '-L', '-p', '-d', self.stage,
                  self.path('etc/master.passwd'))
        shutil.copytree(os.path.join(self.top, 'extra'), self.stage,
                        dirs_exist_ok=True)

    def mode(self, name):
        path = self.path(name)
        if name in ('tmp', 'var/tmp'):
            return 0o1777
        if os.path.isdir(path):
            return 0o755
        if name in ('etc/master.passwd', 'etc/spwd.db'):
            return 0o600
        return self.modes.get(name, os.stat(path).st_mode & 0o755)

    def spec(self):
        """What is on the disk, owners and devices too, as mtree has it."""
        lines = []
        for p, dirs, files in os.walk(self.stage):
            for n in dirs + files:
                name = os.path.relpath(os.path.join(p, n), self.stage)
                path = self.path(name)
                if os.path.islink(path):
                    lines.append(f'./{name} type=link mode=0755 uid=0 gid=0 '
                                 f'link={os.readlink(path)}')
                    continue
                uid, gid = 0, self.groups.get(name, 0)
                if name.startswith(f'home/{GUEST}'):
                    uid, gid = GUEST_UID, GUEST_GID
                kind = 'dir' if os.path.isdir(path) else 'file'
                lines.append(f'./{name} type={kind} mode={self.mode(name):05o} '
                             f'uid={uid} gid={gid}')
        for name, major, minor, mode in CHAR_DEVICES:
            gid = KMEM if name in ('mem', 'kmem', 'drum') else 0
            lines.append(f'./dev/{name} type=char mode={mode:04o} uid=0 '
                         f'gid={gid} device=netbsd,{major},{minor}')
        for unit in range(4):
            for n, part in enumerate('abc'):
                for name, kind, major in (('bd', 'block', BD_BLOCK),
                                          ('rbd', 'char', BD_CHAR)):
                    lines.append(f'./dev/{name}{unit}{part} type={kind} '
                                 f'mode=0640 uid=0 gid=0 '
                                 f'device=netbsd,{major},{unit * 8 + n}')
        return '#mtree\n. type=dir mode=0755 uid=0 gid=0\n' + \
            ''.join(line + '\n' for line in sorted(lines))

    def write(self, disk, megabytes):
        spec = os.path.join(self.top, 'root.spec')
        with open(spec, 'w') as f:
            f.write(self.spec())
        self.tool('nbmakefs', '-t', 'ffs', '-B', 'little',
                  '-s', str(megabytes << 20), '-f', '2000', '-F', spec,
                  '-N', self.path('etc'),
                  '-o', 'bsize=8192,fsize=1024,version=1',
                  os.path.abspath(disk), self.stage)


def main(argv):
    if len(argv) != 4:
        sys.exit(__doc__)
    root = Root(argv[0], argv[1])
    root.install_all()
    root.configure()
    root.write(argv[2], int(argv[3]))


if __name__ == '__main__':
    main(sys.argv[1:])
