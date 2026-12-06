#!/usr/bin/env python3
"""Minix V2 file systems and hard disks for the 8086 board's Minix 2.

    minix2-disk.py extract IMAGE DIR
        Unpacks a Minix V1 or V2 file system image into DIR, and writes
        each file's owner, mode and time to DIR/.meta.
    minix2-disk.py taz TAZ DIR
        Unpacks a compressed tar (the distribution's .TAZ) into DIR, adding
        to DIR/.meta.
    minix2-disk.py mkfs IMAGE BLOCKS INODES DIR [--time T] [--empty SUB]...
        Makes a V2 file system of 1K blocks holding DIR's tree: owners,
        modes, times and device nodes from DIR/.meta where it has them,
        else root's, the host's mode and T; host hard links stay links.
        Each SUB, a mount point, goes in empty.
    minix2-disk.py disk IMAGE START:FS[:boot] ... [--params TEXT]
        Makes a 32 MB hd32 disk with a partition of type 81H for each file
        system at its START sector, the one marked boot active, and TEXT
        in that partition's boot parameter sector.

Minix's own mkfs cannot hold a file past its single indirect zone, nor
fill more than 8 MB from a prototype, on the 8086.
"""
import os
import stat
import struct
import subprocess
import sys
import tarfile

BLOCK = 1024
DIRSIZ = 14
V2_MAGIC = 0x2468
V1_MAGIC = 0x137F
NR_DZONES = 7
INDIRECTS = BLOCK // 4
HD32_SECTORS = 65536
HEADS, SPT = 4, 16          # the PC BIOS's view of hd32: 1024 x 4 x 16


# Metadata: "path mode(octal) uid gid mtime [dev]" a line, path relative.

def read_meta(top):
    meta = {}
    path = os.path.join(top, '.meta')
    if os.path.exists(path):
        for line in open(path, encoding='latin-1'):
            f = line.split()
            meta[f[0]] = (int(f[1], 8), int(f[2]), int(f[3]), int(f[4]),
                          int(f[5]) if len(f) > 5 else 0)
    return meta


def write_meta(top, meta):
    with open(os.path.join(top, '.meta'), 'w', encoding='latin-1') as f:
        for p in sorted(meta):
            m, uid, gid, t, dev = meta[p]
            f.write('%s %o %d %d %d%s\n' % (p, m, uid, gid, t,
                                            ' %d' % dev if dev else ''))


# Reading

class Reader:
    def __init__(self, data):
        self.d = data
        (self.ninodes, nzones, self.imap, self.zmap, self.first, logz, _,
         magic) = struct.unpack_from('<HHhhHhIh', data, BLOCK)
        if magic == V1_MAGIC:
            self.v, self.isize, self.fmt, self.ndz = 1, 32, 'H', 7
        elif magic == V2_MAGIC:
            self.v, self.isize, self.fmt, self.ndz = 2, 64, 'I', 7
        else:
            sys.exit('not a Minix file system (magic %04x)' % magic)
        self.zone = BLOCK << logz
        self.itab = (2 + self.imap + self.zmap) * BLOCK

    def inode(self, n):
        off = self.itab + (n - 1) * self.isize
        if self.v == 1:
            mode, uid, size, mtime, gid, _ = struct.unpack_from(
                '<HHIIBB', self.d, off)
            zones = struct.unpack_from('<9H', self.d, off + 14)
        else:
            mode, _, uid, gid, size, _, mtime, _ = struct.unpack_from(
                '<HHhHIIII', self.d, off)
            zones = struct.unpack_from('<10I', self.d, off + 24)
        return mode, uid, gid, size, mtime, list(zones)

    def zones_of(self, zones, size):
        per = self.zone // struct.calcsize(self.fmt)
        need = (size + self.zone - 1) // self.zone

        def ind(z, level):
            if z == 0:
                return [0] * per ** level
            ent = struct.unpack_from('<%d%s' % (per, self.fmt), self.d,
                                     z * self.zone)
            if level == 1:
                return list(ent)
            return [x for e in ent for x in ind(e, level - 1)]
        out = zones[:self.ndz]
        level = 1
        while len(out) < need:
            out += ind(zones[self.ndz + level - 1], level)
            level += 1
        return out[:need]

    def read(self, n):
        mode, uid, gid, size, mtime, zones = self.inode(n)
        out = bytearray()
        for z in self.zones_of(zones, size):
            out += (self.d[z * self.zone:(z + 1) * self.zone] if z
                    else bytes(self.zone))
        return bytes(out[:size])

    def extract(self, top):
        meta = read_meta(top)
        seen = {}

        def walk(n, rel):
            mode, uid, gid, size, mtime, zones = self.inode(n)
            path = os.path.join(top, rel) if rel else top
            t = stat.S_IFMT(mode)
            dev = 0
            if t == stat.S_IFDIR:
                os.makedirs(path, exist_ok=True)
                data = self.read(n)
                for i in range(0, len(data), 16):
                    ino = struct.unpack_from('<H', data, i)[0]
                    name = data[i + 2:i + 16].split(b'\0')[0].decode(
                        'latin-1')
                    if ino and name not in ('.', '..'):
                        walk(ino, os.path.join(rel, name))
            elif t == stat.S_IFREG:
                if os.path.lexists(path):
                    os.unlink(path)
                if n in seen:
                    os.link(seen[n], path)
                else:
                    with open(path, 'wb') as f:
                        f.write(self.read(n))
                    seen[n] = path
            elif t in (stat.S_IFCHR, stat.S_IFBLK):
                dev = zones[0]
            else:
                return
            if rel:
                meta[rel] = (mode, uid, gid, mtime, dev)
            if t != stat.S_IFCHR and t != stat.S_IFBLK:
                os.chmod(path, (mode & 0o777) | 0o200)
        walk(1, '')
        write_meta(top, meta)


def unpack_taz(taz, top):
    """The distribution's .TAZ: a tar compressed by compress(1)."""
    data = subprocess.run(['gzip', '-dc', taz], check=True,
                          stdout=subprocess.PIPE).stdout
    meta = read_meta(top)
    import io
    with tarfile.open(fileobj=io.BytesIO(data)) as tf:
        for m in tf.getmembers():
            rel = os.path.normpath(m.name.lstrip('/'))
            if rel.startswith('..'):
                sys.exit('%s: unsafe path %s' % (taz, m.name))
            path = os.path.join(top, rel)
            if m.isdir():
                os.makedirs(path, exist_ok=True)
                mode = stat.S_IFDIR
            elif m.isreg():
                os.makedirs(os.path.dirname(path), exist_ok=True)
                if os.path.lexists(path):
                    os.unlink(path)
                with open(path, 'wb') as f:
                    f.write(tf.extractfile(m).read())
                mode = stat.S_IFREG
            elif m.islnk():
                target = os.path.join(top, os.path.normpath(
                    m.linkname.lstrip('/')))
                if os.path.lexists(path):
                    os.unlink(path)
                os.link(target, path)
                continue
            else:
                continue
            os.chmod(path, (m.mode & 0o777) | 0o200)
            meta[rel] = (mode | (m.mode & 0o7777), m.uid, m.gid,
                         int(m.mtime), 0)
    write_meta(top, meta)


# Writing

class Writer:
    def __init__(self, blocks, inodes):
        self.blocks = blocks
        self.ninodes = inodes
        self.imap = (inodes + 1 + BLOCK * 8 - 1) // (BLOCK * 8)
        self.zmap = (blocks + BLOCK * 8 - 1) // (BLOCK * 8)
        self.inode_off = 2 + self.imap + self.zmap
        self.first = self.inode_off + (inodes * 64 + BLOCK - 1) // BLOCK
        self.img = bytearray(blocks * BLOCK)
        self.next_zone = self.first
        self.next_inode = 1
        self.inodes = {}        # number -> [mode, nlinks, uid, gid, size, t, zones]

    def alloc_zone(self):
        z = self.next_zone
        if z >= self.blocks:
            sys.exit('file system full')
        self.next_zone += 1
        return z

    def alloc_inode(self, mode, uid, gid, t):
        n = self.next_inode
        if n > self.ninodes:
            sys.exit('out of inodes')
        self.next_inode += 1
        self.inodes[n] = [mode, 0, uid, gid, 0, t, [0] * 10]
        return n

    def write_data(self, n, data):
        ino = self.inodes[n]
        ino[4] = len(data)
        zones = []
        for off in range(0, len(data), BLOCK):
            z = self.alloc_zone()
            chunk = data[off:off + BLOCK]
            self.img[z * BLOCK:z * BLOCK + len(chunk)] = chunk
            zones.append(z)
        ino[6][:min(len(zones), NR_DZONES)] = zones[:NR_DZONES]
        rest = zones[NR_DZONES:]
        if rest:
            ino[6][7] = self.indirect(rest[:INDIRECTS])
            rest = rest[INDIRECTS:]
        if rest:
            singles = []
            while rest:
                singles.append(self.indirect(rest[:INDIRECTS]))
                rest = rest[INDIRECTS:]
            if len(singles) > INDIRECTS:
                sys.exit('file too large')
            ino[6][8] = self.indirect(singles)

    def indirect(self, zones):
        z = self.alloc_zone()
        struct.pack_into('<%dI' % len(zones), self.img, z * BLOCK, *zones)
        return z

    def finish(self):
        struct.pack_into('<HHhhHhIhhI', self.img, BLOCK, self.ninodes, 0,
                         self.imap, self.zmap, self.first, 0,
                         (NR_DZONES + INDIRECTS + INDIRECTS ** 2) * BLOCK,
                         V2_MAGIC, 0, self.blocks)
        self.setbits(2, list(range(self.next_inode)))
        self.setbits(2 + self.imap,
                     list(range(self.next_zone - self.first + 1)))
        for n, (mode, nl, uid, gid, size, t, zones) in self.inodes.items():
            struct.pack_into('<HHhHIIII10I', self.img,
                             self.inode_off * BLOCK + (n - 1) * 64,
                             mode, nl, uid, gid, size, t, t, t, *zones)
        return self.img

    def setbits(self, block, bits):
        base = block * BLOCK
        for b in bits:
            self.img[base + b // 8] |= 1 << (b % 8)


def mkfs(image, blocks, inodes, top, t0, empty=()):
    meta = read_meta(top)
    w = Writer(blocks, inodes)
    links = {}

    def info(rel, st):
        # What the tree's .meta says, unless the file has changed type.
        if rel in meta and stat.S_IFMT(meta[rel][0]) == stat.S_IFMT(
                st.st_mode):
            return meta[rel]
        return st.st_mode & 0o177777, 0, 0, t0, 0

    def crel_ok(rel):
        return os.path.dirname(rel) not in empty

    def make_dir(rel, parent):
        path = os.path.join(top, rel)
        mode, uid, gid, t, _ = info(rel, os.stat(path)) if rel else (
            stat.S_IFDIR | 0o755, 0, 0, t0, 0)
        mode = stat.S_IFDIR | (mode & 0o7777)
        n = w.alloc_inode(mode, uid, gid, t)
        entries = [('.', n), ('..', parent or n)]
        w.inodes[n][1] += 1
        w.inodes[parent or n][1] += 1
        names = sorted(e for e in os.listdir(path)
                       if e != '.meta' and crel_ok(os.path.join(rel, e)))
        nodes = sorted(p for p in meta if os.path.dirname(p) == rel and
                       rel not in empty and
                       stat.S_IFMT(meta[p][0]) in (stat.S_IFCHR,
                                                   stat.S_IFBLK))
        for name in names + [os.path.basename(p) for p in nodes
                             if os.path.basename(p) not in names]:
            if len(name.encode('latin-1')) > DIRSIZ:
                sys.exit('%s: name longer than %d' % (
                    os.path.join(rel, name), DIRSIZ))
            crel = os.path.join(rel, name)
            cpath = os.path.join(top, crel)
            if crel in meta and stat.S_IFMT(meta[crel][0]) in (
                    stat.S_IFCHR, stat.S_IFBLK):
                mode, uid, gid, t, dev = meta[crel]
                c = w.alloc_inode(mode, uid, gid, t)
                w.inodes[c][6][0] = dev
                w.inodes[c][1] += 1
            elif os.path.isdir(cpath) and not os.path.islink(cpath):
                c = make_dir(crel, n)
                w.inodes[c][1] += 1
            elif os.path.isfile(cpath):
                st = os.stat(cpath)
                key = (st.st_dev, st.st_ino)
                if key in links:
                    c = links[key]
                else:
                    mode, uid, gid, t, _ = info(crel, st)
                    mode = stat.S_IFREG | (mode & 0o7777)
                    c = w.alloc_inode(mode, uid, gid, t)
                    with open(cpath, 'rb') as f:
                        w.write_data(c, f.read())
                    links[key] = c
                w.inodes[c][1] += 1
            else:
                continue
            entries.append((name, c))
        data = b''.join(struct.pack('<H14s', c, nm.encode('latin-1'))
                        for nm, c in entries)
        w.write_data(n, data)
        return n

    make_dir('', 0)
    with open(image, 'wb') as f:
        f.write(w.finish())


# The hard disk

def chs(lba):
    c, r = divmod(lba, HEADS * SPT)
    h, s = divmod(r, SPT)
    if c > 1023:
        c, h, s = 1023, HEADS - 1, SPT - 1
    return bytes([h, (s + 1) | (c >> 2 & 0xC0), c & 0xFF])


def disk(image, parts, params):
    img = bytearray(HD32_SECTORS * 512)
    table = b''
    starts = [int(p.split(':')[0]) for p in parts] + [HD32_SECTORS]
    for i, p in enumerate(parts):
        f = p.split(':')
        start, fs = int(f[0]), f[1]
        boot = len(f) > 2 and f[2] == 'boot'
        size = starts[i + 1] - start
        data = open(fs, 'rb').read()
        if len(data) > size * 512:
            sys.exit('%s: larger than its partition' % fs)
        img[start * 512:start * 512 + len(data)] = data
        if boot and params is not None:
            text = params.replace('\\n', '\n').encode()
            img[(start + 1) * 512:(start + 2) * 512] = (
                text + b'\n' * (512 - len(text)))
        table += (bytes([0x80 if boot else 0]) + chs(start) + b'\x81' +
                  chs(start + size - 1) + struct.pack('<II', start, size))
    img[446:446 + len(table)] = table
    img[510:512] = b'\x55\xaa'
    with open(image, 'wb') as f:
        f.write(img)


def main():
    a = sys.argv[1:]
    if not a:
        sys.exit(__doc__.strip())
    cmd = a.pop(0)
    if cmd == 'extract' and len(a) == 2:
        os.makedirs(a[1], exist_ok=True)
        Reader(open(a[0], 'rb').read()).extract(a[1])
    elif cmd == 'taz' and len(a) == 2:
        os.makedirs(a[1], exist_ok=True)
        unpack_taz(a[0], a[1])
    elif cmd == 'mkfs' and len(a) >= 4:
        t0, empty = 0, []
        while '--time' in a or '--empty' in a:
            i = a.index('--time') if '--time' in a else a.index('--empty')
            if a[i] == '--time':
                t0 = int(a[i + 1])
            else:
                empty.append(a[i + 1])
            del a[i:i + 2]
        mkfs(a[0], int(a[1]), int(a[2]), a[3], t0, empty)
    elif cmd == 'disk' and len(a) >= 2:
        params = None
        if '--params' in a:
            i = a.index('--params')
            params = a[i + 1]
            del a[i:i + 2]
        disk(a[0], a[1:], params)
    else:
        sys.exit(__doc__.strip())


if __name__ == '__main__':
    main()
