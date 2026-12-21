#!/usr/bin/env python3
"""Build NetBSD 2.0 for the BionicNS32016 and its two disks.

    debugger/ns32016/tools/netbsd20-build.py [--fpu] DIR PORT ROOT SWAP
        [FILE.c...] [--guest FILE...]

Unpacks the sources netbsd20-fetch.py put into DIR/dl/, applies the
port in PORT (samples/ns32016/netbsd20) to NetBSD's pc532, builds the
cross compiler, the kernel and the programs under DIR, and writes ROOT,
the disk NetBSD boots from, and SWAP, the empty one it pages to. Each
FILE.c is compiled into /root on the disk; a FILE after --guest is copied
to guest's home. With --fpu the programs use an NS32081; without it their
floating point is NetBSD's software one.

A step is done again only when its inputs changed. The logs are in
DIR/log/. It takes a C compiler, patch and nothing else from the host.
"""
import concurrent.futures
import hashlib
import os
import re
import shutil
import subprocess
import sys
import time

ROOT_MB = 64
SWAP_MB = 32
JOBS = os.cpu_count() or 1

# Files another machine's port has, changed by libc.diff for this one.
SOFTFLOAT = 'lib/libc/arch/%s/softfloat/'
COPIES = {
    SOFTFLOAT % 'ns32k' + 'milieu.h': SOFTFLOAT % 'arm' + 'milieu.h',
    SOFTFLOAT % 'ns32k' + 'softfloat.h': SOFTFLOAT % 'arm' + 'softfloat.h',
    SOFTFLOAT % 'ns32k' + 'ns32k-gcc.h':
        SOFTFLOAT % 'powerpc' + 'powerpc-gcc.h',
}

# The cross tools, each list after the one before it.
TOOLS = [
    'host-mkdep', 'compat', 'binstall', 'mktemp',
    'cap_mkdb crunchgen ctags gencat hexdump lint lint2 lorder m4 '
    'makewhatis mkdep mtree rpcgen tsort uudecode yacc',
    'lex', 'binutils', 'gcc',
    'dbsym mdsetimage asn1_compile cat cksum compile_et config db file '
    'installboot lint1 makefs menuc mkcsmapper mkesdb mklocale mknod msgc '
    'pax pwd_mkdb stat sunlabel zic',
]

# The host compiler for sources of 2004.
HOST_CC = """#!/bin/sh
exec %s -std=gnu89 -fcommon -w -fpermissive -DARG_MAX=131072 \\
    -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 "$@"
"""

PROGRAMS = """bin sbin libexec usr.bin usr.sbin games gnu/usr.bin/grep
gnu/usr.bin/bc gnu/usr.bin/dc gnu/usr.bin/diffutils""".split()

# The C compiler for the disk, each after those it needs.
COMPILER = """gnu/lib/libiberty gnu/lib/libbfd gnu/lib/libopcodes
gnu/usr.bin/binutils gnu/usr.bin/gcc3/host-libiberty
gnu/usr.bin/gcc3/libiberty gnu/usr.bin/gcc3/backend gnu/usr.bin/gcc3/frontend
gnu/usr.bin/gcc3/libcpp gnu/usr.bin/gcc3/cc1 gnu/usr.bin/gcc3/cpp
gnu/usr.bin/gcc3/gcc""".split()


class Build:
    def __init__(self, top, port, fpu):
        self.top = os.path.abspath(top)
        self.port = os.path.abspath(port)
        self.fpu = fpu
        self.src = os.path.join(self.top, 'usr/src')
        self.tools = os.path.join(self.top, 'tools')
        self.dest = os.path.join(self.top, 'dest')
        self.kernel = 'BIONIC'
        # Nothing of the caller's reaches NetBSD's makefiles.
        self.env = {
            'PATH': os.environ['PATH'],
            'HOME': self.top,
            'LC_ALL': 'C',
            'HOST_CC': os.path.join(self.top, 'bin/hostcc'),
            'HOST_CFLAGS': '-O',
            'HOST_SH': shutil.which('bash') or '/bin/sh',
            'KERNEL_FROM': 'retro-bionic:samples/ns32016/netbsd20/' +
                           self.kernel,
            'MKBFD': 'no', 'MKGDB': 'no', 'MKINFO': 'no', 'MKLINT': 'no',
            'MKMAN': 'no',
            'SOURCE_TOP': self.top,
        }
        self.start = time.time()

    def say(self, text):
        print(f'[{time.time() - self.start:5.0f} s] {text}', flush=True)

    def path(self, *names):
        return os.path.join(self.top, *names)

    def run(self, name, args, cwd=None, **env):
        """Runs a step with its output in DIR/log/NAME.log."""
        log = self.path('log', name + '.log')
        os.makedirs(os.path.dirname(log), exist_ok=True)
        with open(log, 'w') as out:
            rc = subprocess.run(args, cwd=cwd or self.src, stdout=out,
                                stderr=subprocess.STDOUT,
                                stdin=subprocess.DEVNULL,
                                env={**self.env, **env}).returncode
        if rc == 0:
            return
        with open(log, errors='replace') as f:
            lines = [l for l in f if re.search(
                r'rror[: ]|undefined ref|multiple def|[Nn]ot found|Stop', l)]
        sys.exit(f'{name} failed, see {log}\n' + ''.join(lines[:8]))

    def stamp(self, step, *inputs):
        """The stamp file of a step, and whether its inputs changed."""
        digest = hashlib.sha256()
        for name in inputs:
            files = [name]
            if os.path.isdir(name):
                files = sorted(os.path.join(p, f) for p, _, fs in os.walk(name)
                               for f in fs)
            for file in files:
                digest.update(os.path.relpath(file, self.port).encode())
                with open(file, 'rb') as f:
                    digest.update(f.read())
        path = self.path('.' + step)
        try:
            with open(path) as f:
                return path, digest.hexdigest(), f.read() != digest.hexdigest()
        except FileNotFoundError:
            return path, digest.hexdigest(), True

    def step(self, step, inputs, function):
        path, digest, changed = self.stamp(step, *inputs)
        if not changed:
            return False
        if os.path.exists(path):
            os.unlink(path)
        function()
        with open(path, 'w') as f:
            f.write(digest)
        return True

    def clean(self, *names):
        for name in names:
            path = self.path(name)
            if os.path.isdir(path):
                shutil.rmtree(path)
            elif os.path.exists(path):
                os.unlink(path)

    def unpack(self):
        self.say('unpack the sources and apply the port')
        self.clean('usr/src', 'obj.kernel', 'obj.user', 'dest', '.kernel',
                   '.user')
        for name in ('src', 'gnusrc', 'sharesrc', 'syssrc'):
            self.run('unpack-' + name,
                     ['tar', 'xzf', self.path('dl', name + '.tgz')], self.top)
        for dst, src in COPIES.items():
            dst = os.path.join(self.src, dst)
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            shutil.copy(os.path.join(self.src, src), dst)
        for name in ('tools', 'libc', 'sys'):
            self.run('patch-' + name,
                     ['patch', '-p0', '-i',
                      os.path.join(self.port, name + '.diff')])
        shutil.copytree(os.path.join(self.port, 'files'), self.src,
                        dirs_exist_ok=True)

    def wrapper(self, name, obj, dest, **env):
        """NetBSD's make for one object directory."""
        path = self.path('bin', name)
        self.run('wrapper-' + name,
                 [self.env['HOST_SH'], './build.sh', '-U', '-u', '-m', 'pc532',
                  '-T', self.tools, '-O', self.path(obj), '-D', dest,
                  '-w', path, 'makewrapper'], **env)
        return path

    def build_tools(self):
        self.say('build the cross compiler and the other tools')
        self.clean('tools', 'obj.tools', 'bin')
        for d in ('bin', 'tools/lib/gcc-lib/ns32k--netbsd/3.3.3/include',
                  'tools/info', *(f'tools/man/man{n}' for n in range(1, 8))):
            os.makedirs(self.path(d), exist_ok=True)
        cc = shutil.which('gcc') or shutil.which('cc')
        if cc is None:
            sys.exit('no C compiler on this host')
        with open(self.env['HOST_CC'], 'w') as f:
            f.write(HOST_CC % cc)
        os.chmod(self.env['HOST_CC'], 0o755)
        make = self.wrapper('make-tools', 'obj.tools', self.path('dest.tools'))

        def one(tool, jobs):
            cwd = os.path.join(self.src, 'tools', tool)
            for target in ('dependall', 'install'):
                self.run(f'tool-{tool}-{target}', [make, f'-j{jobs}', target],
                         cwd)

        for names in TOOLS:
            names = names.split()
            each = max(1, JOBS // len(names))
            with concurrent.futures.ThreadPoolExecutor(JOBS) as pool:
                list(pool.map(lambda tool: one(tool, each), names))

    def build_kernel(self):
        self.say(f'build the kernel {self.kernel}')
        self.run('kernel',
                 [self.env['HOST_SH'], './build.sh', '-U', '-u', '-m', 'pc532',
                  '-T', self.tools, '-O', self.path('obj.kernel'),
                  '-D', self.path('dest.kernel'),
                  '-w', self.path('bin/make-kernel'), f'-j{JOBS}',
                  'kernel=' + self.kernel])

    def cpu_env(self):
        flags = '-m32032 -msoft-float'
        if self.fpu:
            return {'CPUFLAGS': flags + ' -m32081'}
        return {'CPUFLAGS': flags, 'MKSOFTFLOAT': 'yes'}

    def build_programs(self):
        self.say('build the libraries and the programs')
        self.clean('dest', 'obj.user')
        env = self.cpu_env()
        make = self.wrapper('make-user', 'obj.user', self.dest, **env)
        jobs = f'-j{JOBS}'
        for target in 'obj do-distrib-dirs includes do-lib-csu'.split():
            self.run('user-' + target, [make, jobs, target], MKGCC='no', **env)
        libgcc = os.path.join(self.src, 'gnu/lib/libgcc3')
        for target in ('obj', 'dependall', 'install'):
            self.run('user-libgcc-' + target, [make, jobs, target], libgcc,
                     **env)
        for target in 'do-lib-libc do-lib-libdes do-lib'.split():
            self.run('user-' + target, [make, jobs, target], MKGCC='no', **env)
        # -k: what does not build is missed by netbsd20-root.py, if needed.
        for d in PROGRAMS:
            for args in (['obj'], ['-k', jobs, 'dependall'], ['-k', 'install']):
                try:
                    self.run(f'user-{d.replace("/", "-")}-{args[-1]}',
                             [make, *args], os.path.join(self.src, d),
                             MKGCC='no', **env)
                except SystemExit as e:
                    print(e, file=sys.stderr)
        self.say('build the C compiler for the disk')
        if self.fpu:
            env['CPUFLAGS'] += ' -DNATIVE_32081'
        for d in COMPILER:
            for args in (['obj'], [jobs, 'dependall'], ['install']):
                self.run(f'user-{d.replace("/", "-")}-{args[-1]}',
                         [make, 'NBCOMPATLIB=', *args],
                         os.path.join(self.src, d), MKBFD='yes', MKNLS='no',
                         **env)

    def compile(self, source, out):
        """Compiles a program for the disk."""
        lib = os.path.join(self.dest, 'usr/lib')
        self.run('cc-' + os.path.basename(out),
                 [os.path.join(self.tools, 'bin/ns32k--netbsd-gcc'),
                  *self.cpu_env()['CPUFLAGS'].split(), '-O2', '-fno-builtin',
                  '-nostdinc', '-isystem',
                  os.path.join(self.dest, 'usr/include'), '-nostdlib',
                  '-static', f'-B{lib}/', f'-L{lib}', '-o', out,
                  os.path.join(lib, 'crt0.o'), source, '-lm', '-lc', '-lgcc',
                  '-lc'])
        self.run('strip-' + os.path.basename(out),
                 [os.path.join(self.tools, 'bin/ns32k--netbsd-strip'), out])

    def install_kernel(self, out):
        """The kernel with the paths among its symbols cut to file names."""
        with open(self.path('obj.kernel/sys/arch/pc532/compile', self.kernel,
                            'netbsd'), 'rb') as f:
            data = f.read()
        # In place, NULs after the shorter name: objcopy breaks an a.out.
        path = re.compile(re.escape(self.top.encode()) + rb'[^\0]*\0')
        data = path.sub(lambda m: (m[0].rsplit(b'/', 1)[1]).ljust(
            len(m[0]), b'\0'), data)
        with open(out, 'wb') as f:
            f.write(data)
        os.chmod(out, 0o755)


def main(argv):
    fpu = argv[:1] == ['--fpu']
    argv = argv[fpu:]
    if len(argv) < 4:
        sys.exit(__doc__)
    top, port, root, swap = argv[:4]
    programs, guest = argv[4:], []
    if '--guest' in programs:
        at = programs.index('--guest')
        programs, guest = programs[:at], programs[at + 1:]
    b = Build(top, port, fpu)
    this = os.path.abspath(__file__)
    inputs = [os.path.join(b.port, n) for n in
              ('tools.diff', 'libc.diff', 'sys.diff', 'files')]
    config = b.path('.config')
    with open(config, 'w') as f:
        f.write('fpu' if fpu else 'soft')
    b.step('source', inputs, b.unpack)
    b.step('tools', inputs[:1], b.build_tools)
    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        for done in [pool.submit(b.step, 'kernel', inputs, b.build_kernel),
                     pool.submit(b.step, 'user', inputs + [config],
                                 b.build_programs)]:
            done.result()
    b.say('make the disks')
    extra = b.path('extra')
    b.clean('extra')
    os.makedirs(os.path.join(extra, 'root'))
    b.install_kernel(os.path.join(extra, 'netbsd'))
    for source in programs:
        name = os.path.splitext(os.path.basename(source))[0]
        b.compile(os.path.abspath(source), os.path.join(extra, 'root', name))
    home = os.path.join(extra, 'home/guest')
    os.makedirs(home)
    for name in guest:
        shutil.copy(name, home)
    b.run('root', [sys.executable,
                   os.path.join(os.path.dirname(this), 'netbsd20-root.py'),
                   b.top, b.port, os.path.abspath(root), str(ROOT_MB)])
    with open(swap, 'wb') as f:
        f.truncate(SWAP_MB << 20)
    b.say(f'{root} and {swap} are ready')


if __name__ == '__main__':
    main(sys.argv[1:])
