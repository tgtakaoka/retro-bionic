#!/usr/bin/env python3
"""Build the Hatari Atari ST emulator, which builds Minix for the 68000.

    debugger/mc68000/tools/hatari-fetch.py DIR

Clones SDL2 and Hatari at pinned commits into DIR/ and builds them:
SDL2 as a static library with only its dummy video and audio drivers,
as Hatari runs without a window, then DIR/hatari/build/src/hatari
against it; cmake and a C compiler do that. Downloads EmuTOS, the free
TOS, into DIR/dl/ (kept, so later runs work offline), checks its sha256
and unpacks its ROM to DIR/etos256us.img. minix15-install.py runs Minix
for the Atari ST on them. Writes DIR/.fetched when done.

SDL2 is under the zlib license, Hatari and EmuTOS under the GPL.
"""
import hashlib
import io
import os
import subprocess
import sys
import urllib.error
import urllib.request
import zipfile

SDL_URL = 'https://github.com/libsdl-org/SDL'
SDL_COMMIT = '98d1f3a45aae568ccd6ed5fec179330f47d4d356'  # release-2.32.8
HATARI_URL = 'https://framagit.org/hatari/hatari.git'
HATARI_COMMIT = '6a8e26d69fb32d61efd398dc1ad9a77122400034'  # v2.6.1
HATARI = os.path.join('hatari', 'build', 'src', 'hatari')

EMUTOS_URL = 'https://sourceforge.net/projects/emutos/files/emutos/1.3/' \
             'emutos-256k-1.3.zip/download'
EMUTOS_ZIP = 'emutos-256k-1.3.zip'
EMUTOS_SHA256 = '86caba6fd478a6b5c621fe4fbb1a66ba048a556055fc994d51061550feb19cb6'
ROM = 'etos256us.img'
ROM_SHA256 = '4f2580c2d17e0f338c5f72086926a50d3aac0012f062ae53c6f821f9ae042c25'

# Everything SDL2 would look for on the host: Hatari needs none of it.
SDL_OFF = ['SHARED', 'TEST', 'X11', 'WAYLAND', 'KMSDRM', 'OPENGL', 'OPENGLES',
           'VULKAN', 'PULSEAUDIO', 'PIPEWIRE', 'ALSA', 'JACK', 'SNDIO',
           'LIBUDEV', 'DBUS', 'IBUS', 'HIDAPI']


def run(args, cwd):
    print(' '.join(args))
    subprocess.run(args, cwd=cwd, check=True)


# The repositories hold more than the commit; a shallow fetch takes just it.
def clone(url, commit, src):
    if os.path.exists(os.path.join(src, 'CMakeLists.txt')):
        return
    os.makedirs(src, exist_ok=True)
    run(['git', 'init', '-q'], src)
    run(['git', 'remote', 'add', 'origin', url], src)
    run(['git', 'fetch', '-q', '--depth', '1', 'origin', commit], src)
    run(['git', '-c', 'advice.detachedHead=false', 'checkout', '-q',
         'FETCH_HEAD'], src)


def build(src, args):
    run(['cmake', '-S', '.', '-B', 'build', '-DCMAKE_BUILD_TYPE=Release'] + args, src)
    run(['cmake', '--build', 'build', '-j', str(os.cpu_count() or 1)], src)


def hatari(top):
    if os.path.exists(os.path.join(top, HATARI)):
        return
    sdl = os.path.abspath(os.path.join(top, 'sdl2'))
    inst = os.path.abspath(os.path.join(top, 'sdl2-inst'))
    if not os.path.exists(os.path.join(inst, 'lib', 'libSDL2.a')):
        clone(SDL_URL, SDL_COMMIT, sdl)
        build(sdl, [f'-DCMAKE_INSTALL_PREFIX={inst}', '-DSDL_STATIC=ON'] +
              [f'-DSDL_{o}=OFF' for o in SDL_OFF])
        run(['cmake', '--install', 'build'], sdl)
    src = os.path.join(top, 'hatari')
    clone(HATARI_URL, HATARI_COMMIT, src)
    build(src, [f'-DCMAKE_PREFIX_PATH={inst}',
                f'-DSDL2_DIR={inst}/lib/cmake/SDL2', '-DENABLE_DSP_EMU=OFF'])
    if not os.path.exists(os.path.join(top, HATARI)):
        sys.exit(f'{HATARI}: not built')


def download(cache):
    path = os.path.join(cache, EMUTOS_ZIP)
    if os.path.exists(path):
        with open(path, 'rb') as f:
            data = f.read()
        if hashlib.sha256(data).hexdigest() == EMUTOS_SHA256:
            return data
    print('fetch', EMUTOS_URL)
    req = urllib.request.Request(EMUTOS_URL, headers={'User-Agent': 'hatari-fetch'})
    try:
        with urllib.request.urlopen(req) as r:
            data = r.read()
    except urllib.error.URLError as e:
        sys.exit(f'{EMUTOS_URL}: {e.reason}')
    if hashlib.sha256(data).hexdigest() != EMUTOS_SHA256:
        sys.exit(f'{EMUTOS_URL}: sha256 mismatch')
    with open(path, 'wb') as f:
        f.write(data)
    return data


def emutos(top, cache):
    path = os.path.join(top, ROM)
    if os.path.exists(path):
        with open(path, 'rb') as f:
            if hashlib.sha256(f.read()).hexdigest() == ROM_SHA256:
                return
    with zipfile.ZipFile(io.BytesIO(download(cache))) as z:
        data = z.read(f'emutos-256k-1.3/{ROM}')
    if hashlib.sha256(data).hexdigest() != ROM_SHA256:
        sys.exit(f'{ROM}: sha256 mismatch')
    with open(path, 'wb') as f:
        f.write(data)


def main(argv):
    if len(argv) != 1:
        sys.exit(__doc__)
    top = argv[0]
    cache = os.path.join(top, 'dl')
    os.makedirs(cache, exist_ok=True)
    hatari(top)
    emutos(top, cache)
    with open(os.path.join(top, '.fetched'), 'w') as f:
        f.write(f'{HATARI}\n{ROM}\n')


if __name__ == '__main__':
    main(sys.argv[1:])
