#!/usr/bin/env python3
"""Runs a Minix 2 i86 program on the host.

    minix2-run.py ROOT [-C DIR] PROGRAM [ARG...]

ROOT is a host directory holding a Minix tree; the program sees it as /,
and starts in DIR, a Minix path (default /). The program's system calls
become the host's: fork, exec, wait and pipe are real host processes and
pipes, so Minix's own sh, make and cc run as they do on Minix. The CPU is
unicorn's.
"""
import errno
import fcntl
import os
import stat
import struct
import sys
import time

from unicorn import Uc, UcError, UC_ARCH_X86, UC_MODE_16, UC_HOOK_INTR
from unicorn.x86_const import (UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CX,
                               UC_X86_REG_CS, UC_X86_REG_DS, UC_X86_REG_ES,
                               UC_X86_REG_SS, UC_X86_REG_SP, UC_X86_REG_IP)

CODE_SEG = 0x1000
DATA_SEG = 0x2000
SYSVEC = 32
MM, FS = 0, 1
BOTH = 3

# Message offsets in i86 Minix (include/minix/type.h).
M_TYPE = 2
M1_I1, M1_I2, M1_I3, M1_P1, M1_P2, M1_P3 = 4, 6, 8, 10, 12, 14
M2_I1, M2_I2, M2_I3, M2_L1, M2_L2, M2_P1 = 4, 6, 8, 10, 14, 18
M3_I1, M3_I2, M3_P1, M3_CA1 = 4, 6, 8, 10
M4_L1 = 4

S_IFMT = 0o170000
DIRSIZ = 14
F_DUPFD, F_GETFD, F_SETFD, F_GETFL, F_SETFL = 0, 1, 2, 3, 4
MINIX_ERRNO_MAX = 39


class Exit(Exception):
    pass


class Minix:
    def __init__(self, root, cwd):
        self.root = os.path.realpath(root)
        self.cwd = cwd
        self.cloexec = set()
        self.dirs = {}              # fd -> [entries bytes, offset]
        self.children = {}          # Minix pid -> host pid
        self.handlers = {}
        self.mask = 0
        self.uc = None

    # Paths

    def minix_path(self, path):
        if not path.startswith('/'):
            path = self.cwd.rstrip('/') + '/' + path
        parts = []
        for p in path.split('/'):
            if p in ('', '.'):
                continue
            if p == '..':
                if parts:
                    parts.pop()
            else:
                parts.append(p)
        return '/' + '/'.join(parts)

    def host(self, path):
        return self.root + self.minix_path(path)

    # Memory

    def rd(self, off, n):
        return bytes(self.uc.mem_read((self.ds << 4) + (off & 0xFFFF), n))

    def wr(self, off, data):
        self.uc.mem_write((self.ds << 4) + (off & 0xFFFF), bytes(data))

    def w16(self, msg, off, v):
        self.wr(msg + off, struct.pack('<H', v & 0xFFFF))

    def w32(self, msg, off, v):
        self.wr(msg + off, struct.pack('<I', v & 0xFFFFFFFF))

    def i16(self, msg, off):
        return struct.unpack('<h', self.rd(msg + off, 2))[0]

    def u16(self, msg, off):
        return struct.unpack('<H', self.rd(msg + off, 2))[0]

    def l32(self, msg, off):
        return struct.unpack('<i', self.rd(msg + off, 4))[0]

    def string(self, ptr, n=None):
        if n is None:
            out = b''
            while True:
                c = self.rd(ptr + len(out), 1)
                if c == b'\0':
                    return out.decode('latin-1')
                out += c
        return self.rd(ptr, n).split(b'\0')[0].decode('latin-1')

    def name3(self, msg):
        """A name _loadname put in an m3 message."""
        n = self.u16(msg, M3_I1)
        if n <= DIRSIZ:
            return self.string(msg + M3_CA1, n)
        return self.string(self.u16(msg, M3_P1), n)

    def name1(self, msg):
        return self.string(self.u16(msg, M1_P1), self.u16(msg, M1_I1))

    # Loading

    def load(self, path, argv, envp):
        with open(self.host(path), 'rb') as f:
            image = f.read()
        if len(image) < 32 or image[0:2] != b'\x01\x03':
            return -errno.ENOEXEC
        flags, cpu, hdrlen = image[2], image[3], image[4]
        text, data, bss, entry, total = struct.unpack_from('<5I', image, 8)
        if cpu != 0x04:
            return -errno.ENOEXEC
        sep = flags & 0x20
        body = image[hdrlen:]
        if total == 0 or total > 0x10000:
            total = 0x10000
        # The initial stack: argc, argv, 0, envp, 0, then the strings.
        strings = b''
        offs = []
        for s in argv + envp:
            offs.append(len(strings))
            strings += s.encode('latin-1') + b'\0'
        vec = 2 + 2 * (len(argv) + len(envp) + 2)
        size = (vec + len(strings) + 1) & ~1
        base = total - size
        frame = struct.pack('<H', len(argv))
        frame += b''.join(struct.pack('<H', base + vec + o)
                          for o in offs[:len(argv)]) + b'\0\0'
        frame += b''.join(struct.pack('<H', base + vec + o)
                          for o in offs[len(argv):]) + b'\0\0'
        frame += strings
        frame += bytes(size - len(frame))

        uc = Uc(UC_ARCH_X86, UC_MODE_16)
        uc.mem_map(0, 0x100000)
        if sep:
            cs = CODE_SEG
            uc.mem_write(cs << 4, body[:text])
            uc.mem_write(DATA_SEG << 4, body[text:text + data])
            self.brk = data + bss
        else:
            cs = DATA_SEG
            uc.mem_write(DATA_SEG << 4, body[:text + data])
            self.brk = text + data + bss
        self.ds = DATA_SEG
        uc.mem_write((DATA_SEG << 4) + base, frame)
        uc.reg_write(UC_X86_REG_CS, cs)
        for r in (UC_X86_REG_DS, UC_X86_REG_ES, UC_X86_REG_SS):
            uc.reg_write(r, DATA_SEG)
        uc.reg_write(UC_X86_REG_SP, base)
        uc.hook_add(UC_HOOK_INTR, self.intr)
        self.uc = uc
        self.start = (cs << 4) + entry
        self.name = path
        return 0

    def run(self):
        while True:
            self.uc_old = self.uc
            try:
                self.uc.emu_start(self.start, 0x100000)
            except UcError as e:
                cs = self.uc.reg_read(UC_X86_REG_CS)
                ip = self.uc.reg_read(UC_X86_REG_IP)
                sys.stderr.write('minix2-run: %s: %s at %04x:%04x\n'
                                 % (self.name, e, cs, ip))
                os._exit(128 + 11)
            if self.restart:
                self.restart = False
                continue
            cs = self.uc.reg_read(UC_X86_REG_CS)
            ip = self.uc.reg_read(UC_X86_REG_IP)
            sys.stderr.write('minix2-run: %s: stopped at %04x:%04x\n'
                             % (self.name, cs, ip))
            os._exit(128 + 4)

    def intr(self, uc, intno, _):
        if intno != SYSVEC:
            ip = uc.reg_read(UC_X86_REG_IP)
            sys.stderr.write('minix2-run: %s: interrupt %d at %04x\n'
                             % (self.name, intno, ip))
            sys.stdout.flush()
            os._exit(128 + (8 if intno == 0 else 4))
        who = uc.reg_read(UC_X86_REG_AX)
        msg = uc.reg_read(UC_X86_REG_BX)
        func = uc.reg_read(UC_X86_REG_CX)
        if func != BOTH:
            uc.reg_write(UC_X86_REG_AX, (-errno.EINVAL) & 0xFFFF)
            return
        call = self.u16(msg, M_TYPE)
        try:
            r = self.call(who, call, msg)
        except Exit:
            raise
        except OSError as e:
            r = -(e.errno if e.errno and e.errno <= MINIX_ERRNO_MAX
                  else errno.EIO)
        if r is None:           # a successful exec: run the new program
            return
        self.w16(msg, M_TYPE, r)
        uc.reg_write(UC_X86_REG_AX, 0)

    # System calls

    def call(self, who, call, msg):
        h = getattr(self, 'c%d' % call, None)
        if h is None:
            sys.stderr.write('minix2-run: %s: call %d to %d unsupported\n'
                             % (self.name, call, who))
            return -errno.ENOSYS
        return h(msg)

    def c1(self, msg):      # exit
        sys.stdout.flush()
        os._exit(self.i16(msg, M1_I1) & 0xFF)

    def c2(self, msg):      # fork
        sys.stdout.flush()
        pid = os.fork()
        if pid == 0:
            self.children = {}
            return 0
        mpid = self.mpid(pid)
        self.children[mpid] = pid
        return mpid

    @staticmethod
    def mpid(pid):
        return pid % 30000 + 2

    def c3(self, msg):      # read
        fd, n, buf = (self.i16(msg, M1_I1), self.u16(msg, M1_I2),
                      self.u16(msg, M1_P1))
        if fd in self.dirs:
            ent = self.dirs[fd]
            data = ent[0][ent[1]:ent[1] + n]
            ent[1] += len(data)
        else:
            data = os.read(fd, n)
        self.wr(buf, data)
        return len(data)

    def c4(self, msg):      # write
        fd, n, buf = (self.i16(msg, M1_I1), self.u16(msg, M1_I2),
                      self.u16(msg, M1_P1))
        return os.write(fd, self.rd(buf, n))

    def opened(self, fd, path):
        self.cloexec.discard(fd)
        self.dirs.pop(fd, None)
        if stat.S_ISDIR(os.fstat(fd).st_mode):
            self.dirs[fd] = [self.dirents(path), 0]
        return fd

    def c5(self, msg):      # open
        flags = self.u16(msg, M3_I2)
        if flags & os.O_CREAT:
            name = self.name1(msg)
            flags = self.u16(msg, M1_I2)
            mode = self.u16(msg, M1_I3)
        else:
            name = self.name3(msg)
            mode = 0
        path = self.host(name)
        if os.path.isdir(path):
            fd = os.open(path, os.O_RDONLY)
        else:
            fd = os.open(path, flags & 0o7777, mode & 0o7777)
        return self.opened(fd, path)

    def c6(self, msg):      # close
        fd = self.i16(msg, M1_I1)
        os.close(fd)
        self.dirs.pop(fd, None)
        self.cloexec.discard(fd)
        return 0

    def c7(self, msg):      # wait
        return self.waited(msg, -1, 0)

    def c11(self, msg):     # waitpid
        pid, opt = self.i16(msg, M1_I1), self.i16(msg, M1_I2)
        if pid > 0:
            pid = self.children.get(pid, pid)
        return self.waited(msg, pid, opt)

    def waited(self, msg, pid, opt):
        hpid, status = os.waitpid(pid, opt)
        if hpid == 0:
            return 0
        mpid = self.mpid(hpid)
        self.children.pop(mpid, None)
        self.w16(msg, M2_I1, status)
        return mpid

    def c8(self, msg):      # creat
        path = self.host(self.name3(msg))
        fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_TRUNC,
                     self.u16(msg, M3_I2) & 0o7777)
        return self.opened(fd, path)

    def c9(self, msg):      # link
        a = self.string(self.u16(msg, M1_P1), self.u16(msg, M1_I1))
        b = self.string(self.u16(msg, M1_P2), self.u16(msg, M1_I2))
        os.link(self.host(a), self.host(b))
        return 0

    def c10(self, msg):     # unlink
        path = self.host(self.name3(msg))
        if os.path.isdir(path) and not os.path.islink(path):
            return -errno.EPERM
        os.unlink(path)
        return 0

    def c12(self, msg):     # chdir
        name = self.minix_path(self.name3(msg))
        if not os.path.isdir(self.root + name):
            return -(errno.ENOTDIR if os.path.exists(self.root + name)
                     else errno.ENOENT)
        self.cwd = name
        return 0

    def c13(self, msg):     # time
        self.w32(msg, M2_L1, int(time.time()))
        return 0

    def c14(self, msg):     # mknod: FIFOs only
        mode = self.u16(msg, M1_I2)
        if mode & S_IFMT == stat.S_IFIFO:
            os.mkfifo(self.host(self.name1(msg)), mode & 0o7777)
            return 0
        return -errno.EPERM

    def c15(self, msg):     # chmod
        os.chmod(self.host(self.name3(msg)), self.u16(msg, M3_I2) & 0o7777)
        return 0

    def c16(self, msg):     # chown: owners are not kept
        os.stat(self.host(self.name1(msg)))
        return 0

    def c17(self, msg):     # brk
        addr = self.u16(msg, M1_P1)
        sp = self.uc.reg_read(UC_X86_REG_SP)
        if addr >= sp - 256:
            return -errno.ENOMEM
        self.brk = addr
        self.w16(msg, M2_P1, addr)
        return 0

    def stat(self, st, path=None):
        mode = st.st_mode
        if stat.S_ISLNK(mode):
            mode = stat.S_IFREG | 0o644
        return struct.pack('<hHHhhhhIIII', 0x0300, self.ino(st), mode & 0xFFFF,
                           min(st.st_nlink, 0x7FFF), 0, 0,
                           st.st_rdev & 0xFFFF, min(st.st_size, 0x7FFFFFFF),
                           int(st.st_atime), int(st.st_mtime),
                           int(st.st_ctime))

    @staticmethod
    def ino(st):
        i = st.st_ino
        i = (i ^ (i >> 16) ^ (i >> 32) ^ (i >> 48)) & 0xFFFF
        return i or 1

    def c18(self, msg):     # stat
        name = self.string(self.u16(msg, M1_P1), self.u16(msg, M1_I1))
        self.wr(self.u16(msg, M1_P2), self.stat(os.stat(self.host(name))))
        return 0

    def c28(self, msg):     # fstat
        self.wr(self.u16(msg, M1_P1), self.stat(os.fstat(self.i16(msg,
                                                                  M1_I1))))
        return 0

    def c19(self, msg):     # lseek
        fd, off, whence = (self.i16(msg, M2_I1), self.l32(msg, M2_L1),
                           self.i16(msg, M2_I2))
        if fd in self.dirs:
            ent = self.dirs[fd]
            ent[1] = max(0, off + (0, ent[1], len(ent[0]))[whence])
            pos = ent[1]
        else:
            pos = os.lseek(fd, off, whence)
        self.w32(msg, M2_L1, pos)
        return 0

    def c20(self, msg):     # getpid
        self.w16(msg, M2_I1, self.mpid(os.getppid()))
        return self.mpid(os.getpid())

    def c24(self, msg):     # getuid
        self.w16(msg, M2_I1, 0)
        return 0

    def c47(self, msg):     # getgid
        self.w16(msg, M2_I1, 0)
        return 0

    def c23(self, msg):     # setuid
        return 0

    def c46(self, msg):     # setgid
        return 0

    def c27(self, msg):     # alarm: never rings
        return 0

    def c29(self, msg):     # pause
        return -errno.EINTR

    def c30(self, msg):     # utime
        n = self.u16(msg, M2_I1)
        if n == 0:
            name = self.string(self.u16(msg, M2_P1), self.u16(msg, M2_I2))
            os.utime(self.host(name))
        else:
            name = self.string(self.u16(msg, M2_P1), n)
            os.utime(self.host(name), (self.l32(msg, M2_L1),
                                       self.l32(msg, M2_L2)))
        return 0

    def c33(self, msg):     # access
        if not os.path.exists(self.host(self.name3(msg))):
            return -errno.ENOENT
        if not os.access(self.host(self.name3(msg)), self.u16(msg, M3_I2)):
            return -errno.EACCES
        return 0

    def c36(self, msg):     # sync
        return 0

    def c37(self, msg):     # kill
        pid, sig = self.i16(msg, M1_I1), self.i16(msg, M1_I2)
        if pid == self.mpid(os.getpid()) or pid == 0:
            hpid = os.getpid()
        else:
            hpid = self.children.get(pid)
            if hpid is None:
                return -errno.ESRCH
        if sig:
            os.kill(hpid, sig)
        return 0

    def c38(self, msg):     # rename
        a = self.string(self.u16(msg, M1_P1), self.u16(msg, M1_I1))
        b = self.string(self.u16(msg, M1_P2), self.u16(msg, M1_I2))
        os.rename(self.host(a), self.host(b))
        return 0

    def c39(self, msg):     # mkdir
        os.mkdir(self.host(self.name1(msg)), self.u16(msg, M1_I2) & 0o7777)
        return 0

    def c40(self, msg):     # rmdir
        os.rmdir(self.host(self.name3(msg)))
        return 0

    def c42(self, msg):     # pipe
        r, w = os.pipe()
        for fd in (r, w):
            os.set_inheritable(fd, True)
            self.cloexec.discard(fd)
            self.dirs.pop(fd, None)
        self.w16(msg, M1_I1, r)
        self.w16(msg, M1_I2, w)
        return 0

    def c43(self, msg):     # times
        t = os.times()
        for i, v in enumerate((t.user, t.system, t.children_user,
                               t.children_system, t.elapsed)):
            self.w32(msg, M4_L1 + 4 * i, int(v * 60))
        return 0

    def c48(self, msg):     # signal (old style)
        return 0

    def c54(self, msg):     # ioctl: no terminals
        os.fstat(self.i16(msg, M2_I1))
        return -errno.ENOTTY

    def c55(self, msg):     # fcntl
        fd, cmd, arg = (self.i16(msg, M1_I1), self.i16(msg, M1_I2),
                        self.i16(msg, M1_I3))
        if cmd == F_DUPFD:
            new = fcntl.fcntl(fd, fcntl.F_DUPFD, arg)
            self.cloexec.discard(new)
            if fd in self.dirs:
                self.dirs[new] = self.dirs[fd]
            return new
        if cmd == F_GETFD:
            os.fstat(fd)
            return 1 if fd in self.cloexec else 0
        if cmd == F_SETFD:
            os.fstat(fd)
            (self.cloexec.add if arg & 1 else self.cloexec.discard)(fd)
            return 0
        if cmd == F_GETFL:
            return fcntl.fcntl(fd, fcntl.F_GETFL) & 0o7777
        if cmd == F_SETFL:
            fcntl.fcntl(fd, fcntl.F_SETFL, arg & (os.O_APPEND | os.O_NONBLOCK))
            return 0
        return -errno.EINVAL

    def c59(self, msg):     # exec
        path = self.string(self.u16(msg, M1_P1), self.u16(msg, M1_I1))
        size = self.u16(msg, M1_I2)
        frame = self.rd(self.u16(msg, M1_P2), size)
        argc = struct.unpack_from('<H', frame)[0]
        ptrs = []
        i = 2
        while True:
            p = struct.unpack_from('<H', frame, i)[0]
            i += 2
            if p == 0:
                if len(ptrs) >= argc:
                    break
                continue
            ptrs.append(p)
        strs = [frame[p:frame.index(b'\0', p)].decode('latin-1')
                for p in ptrs]
        argv, envp = strs[:argc], strs[argc:]
        host = self.host(path)
        if not os.path.exists(host):
            return -errno.ENOENT
        if not os.access(host, os.X_OK) or os.path.isdir(host):
            return -errno.EACCES
        with open(host, 'rb') as f:
            head = f.read(128)
        if head.startswith(b'#!'):
            line = head[2:].split(b'\n')[0].decode('latin-1').split(None, 1)
            argv = line + [path] + argv[1:]
            path = line[0]
        r = self.load(path, argv, envp)
        if r:
            return r
        for fd in list(self.cloexec):
            try:
                os.close(fd)
            except OSError:
                pass
            self.dirs.pop(fd, None)
        self.cloexec.clear()
        self.handlers = {s: h for s, h in self.handlers.items() if h == 1}
        self.restart = True
        self.uc_old.emu_stop()
        return None

    def c60(self, msg):     # umask
        return os.umask(self.u16(msg, M1_I1) & 0o777)

    def c61(self, msg):     # chroot
        return -errno.EPERM

    def c62(self, msg):     # setsid
        return self.mpid(os.getpid())

    def c63(self, msg):     # getpgrp
        return self.mpid(os.getpgrp())

    def c71(self, msg):     # sigaction
        sig = self.i16(msg, M1_I2)
        act, oact = self.u16(msg, M1_P1), self.u16(msg, M1_P2)
        old = self.handlers.get(sig, (0, 0, 0))
        if oact:
            self.wr(oact, struct.pack('<HIH', *old))
        if act:
            self.handlers[sig] = struct.unpack('<HIH', self.rd(act, 8))
        return 0

    def c72(self, msg):     # sigsuspend
        return -errno.EINTR

    def c73(self, msg):     # sigpending
        self.w32(msg, M2_L1, 0)
        return 0

    def c74(self, msg):     # sigprocmask
        how, s = self.i16(msg, M2_I1), self.l32(msg, M2_L1) & 0xFFFFFFFF
        old = self.mask
        if how == 0:
            self.mask |= s
        elif how == 1:
            self.mask &= ~s
        elif how == 2:
            self.mask = s
        self.w32(msg, M2_L1, old)
        return 0

    def c77(self, msg):     # svrctl
        return -errno.EINVAL

    def dirents(self, path):
        """A V1/V2 directory's 16-byte entries for the host directory."""
        out = []
        for name, p in (('.', path), ('..', os.path.dirname(path)
                                       if path != self.root else path)):
            out.append(struct.pack('<H14s', self.ino(os.stat(p)),
                                   name.encode()))
        for name in sorted(os.listdir(path)):
            st = os.lstat(os.path.join(path, name))
            out.append(struct.pack('<H14s', self.ino(st),
                                   name.encode('latin-1')[:DIRSIZ]))
        return b''.join(out)


def main():
    args = sys.argv[1:]
    if len(args) < 2:
        sys.exit(__doc__.strip())
    root = args.pop(0)
    cwd = '/'
    if args[0] == '-C':
        cwd = args[1]
        args = args[2:]
    m = Minix(root, cwd)
    env = ['PATH=/usr/bin:/bin', 'HOME=/', 'USER=root', 'TERM=dumb']
    prog = args[0]
    if '/' not in prog:
        for d in ('/usr/bin', '/bin'):
            if os.path.exists(m.host(d + '/' + prog)):
                prog = d + '/' + prog
                break
    r = m.load(prog, args, env)
    if r:
        sys.exit('minix2-run: %s: %s' % (prog, os.strerror(-r)))
    m.restart = False
    m.run()


if __name__ == '__main__':
    main()
