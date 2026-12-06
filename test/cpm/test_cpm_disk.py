#!/usr/bin/env python3
"""Pins the CP/M disk layout that samples/i8080/cpm80bios.asm,
samples/i8086/cpm86bios.asm, samples/z8002/cpm8000bios.asm, the
CP/M-8000 cold boots, scripts/cpm-disk.py and debugger/sector_disk.cpp
share.

    python3 -m unittest discover -s test/cpm
"""
import importlib.util
import os
import re
import tempfile
import unittest

PROJ = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
SAMPLES = os.path.join(PROJ, 'samples', 'i8080')
SAMPLES86 = os.path.join(PROJ, 'samples', 'i8086')
SAMPLES8000 = os.path.join(PROJ, 'samples', 'z8002')

spec = importlib.util.spec_from_file_location(
    'cpm_disk', os.path.join(PROJ, 'scripts', 'cpm-disk.py'))
cpm_disk = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cpm_disk)
spec = importlib.util.spec_from_file_location(
    'xout_link', os.path.join(PROJ, 'debugger', 'z8000', 'tools', 'xout-link.py'))
xout_link = importlib.util.module_from_spec(spec)
spec.loader.exec_module(xout_link)

# The 8" single-density tables of DRI's skeletal CBIOS.ASM (CP/M 2.2
# Alteration Guide): trans, and dpblk's SPT BSH BLM EXM DSM DRM AL0 AL1
# CKS OFF.
DRI_TRANS = [1, 7, 13, 19, 25, 5, 11, 17, 23, 3, 9, 15, 21,
             2, 8, 14, 20, 26, 6, 12, 18, 24, 4, 10, 16, 22]
DRI_DPB = bytes([26, 0, 3, 7, 0, 242, 0, 63, 0, 0xC0, 0x00, 16, 0, 2, 0])
# hd8's, which every CP/M shares: SPT 256, BSH 6, BLM 63, EXM 3, DSM 1015,
# DRM 1023, AL0 F0H, AL1 0, CKS 0, OFF 2.
HD8_DPB = bytes([0, 1, 6, 63, 3, 0xF7, 0x03, 0xFF, 0x03, 0xF0, 0x00, 0, 0, 2, 0])


def labels(lst):
    found = {}
    with open(lst) as f:
        lines = f.readlines()
    # The address, or an EQU's value after '=', before byte or word
    # columns and the label.
    for line in lines:
        m = re.match(r'(?:\(\d+\))?\s*([0-9A-F]{1,8}) :\s+(?:=([0-9A-F]+)\s+)?'
                     r'(?:[0-9A-F]{2,4} )*\s*(\w+):', line)
        if m:
            found[m.group(3)] = int(m.group(2) or m.group(1), 16)
    return found


def memory(*hexes):
    mem = bytearray(b'\xe5' * 0x10000)
    for path in hexes:
        cpm_disk.read_hex(path, mem)
    return mem


class BiosTables(unittest.TestCase):
    # The BIOS on 8-bit ports and the one on the Z180's 16-bit ports.
    BUILDS = [SAMPLES, os.path.join(PROJ, 'samples', 'z180')]

    def builds(self):
        for d in self.BUILDS:
            with self.subTest(build=os.path.relpath(d, PROJ)):
                yield (memory(os.path.join(d, 'cpm80bios.hex')),
                       labels(os.path.join(d, 'cpm80bios.lst')), d)

    def test_skew(self):
        for mem, at, _ in self.builds():
            self.assertEqual(list(mem[at['xlt']:at['xlt'] + 26]), DRI_TRANS)
        self.assertEqual(cpm_disk.SKEW, DRI_TRANS)

    def test_dpb(self):
        for mem, at, _ in self.builds():
            self.assertEqual(bytes(mem[at['dpb']:at['dpb'] + 15]), DRI_DPB)
        self.assertEqual((cpm_disk.SPT, cpm_disk.DSM, cpm_disk.DRM,
                          cpm_disk.OFF, cpm_disk.BLOCK),
                         (26, 242, 63, 2, 1024))

    def test_hd8_dpb(self):
        for mem, at, _ in self.builds():
            self.assertEqual(bytes(mem[at['dpb_hd8']:at['dpb_hd8'] + 15]), HD8_DPB)
        f = cpm_disk.HD8
        self.assertEqual((f.spt, f.block, f.exm, f.dsm, f.drm, f.dir_blocks, f.off),
                         (256, 8192, 3, 1015, 1023, 4, 2))
        # The data tracks hold exactly DSM+1 blocks.
        self.assertEqual((f.tracks - f.off) * f.spt * 128 // f.block, f.dsm + 1)

    def test_bios_fits_its_sectors(self):
        # cpm80.inc: the BIOS ends track 1, after the boot sector and the
        # 44 sectors of CCP and BDOS; its scratch areas sit above it, up to
        # the top of memory, with an hd8-sized allocation map a drive.
        for _, at, d in self.builds():
            self.assertLessEqual(at['alv'] + 4 * 127, 0x10000)
            self.assertGreaterEqual(at['alv'] - at['dirbuf'], 128 + 4 * 16)
            top = 0
            with open(os.path.join(d, 'cpm80bios.hex')) as f:
                for line in f:
                    rec = bytes.fromhex(line.strip()[1:])
                    if rec[3] == 0:
                        top = max(top, ((rec[1] << 8) | rec[2]) + rec[0])
            self.assertLessEqual(top, at['dirbuf'])
            self.assertLessEqual(top, 0xFA00 + 7 * 128)


class Bios8000Tables(unittest.TestCase):
    # Big-endian words; a DPB is CP/M-68K's layout, then the physical
    # sector shift and mask.
    def setUp(self):
        self.mem = memory(os.path.join(SAMPLES8000, 'cpm8000bios.hex'))
        self.at = labels(os.path.join(SAMPLES8000, 'cpm8000bios.lst'))

    def word(self, at):
        return self.mem[at] << 8 | self.mem[at + 1]

    def test_skew(self):
        xlt = self.at['xlt']
        self.assertEqual(list(self.mem[xlt:xlt + 26]), DRI_TRANS)

    def test_dpb(self):
        dpb = self.at['dpb']
        self.assertEqual(bytes(self.mem[dpb:dpb + 16]), bytes(
            [0, 26, 3, 7, 0, 0, 0, 242, 0, 63, 0xC0, 0, 0, 16, 0, 2]))

    def test_hd8_dpb(self):
        dpb = self.at['dpb_hd8']
        self.assertEqual(bytes(self.mem[dpb:dpb + 16]), bytes(
            [1, 0, 6, 63, 3, 0, 0x03, 0xF7, 0x03, 0xFF, 0xF0, 0, 0, 0, 0, 2]))

    def test_alv_fits_hd8(self):
        # A 16-byte DPH with 16-bit pointers, ALV last.
        alv = [self.word(self.at['dph0'] + 16 * d + 14) for d in range(4)]
        self.assertEqual(alv[0], self.at['alv'])
        self.assertTrue(all(b - a >= 1015 // 8 + 1 for a, b in zip(alv, alv[1:])))
        self.assertLessEqual(self.at['bss_end'], self.at['SYSSTK'] - 1024)

    def test_reset_vector(self):
        # The debugger serves the FCW at 0002H; the PC at 0004H starts the BIOS.
        self.assertEqual(self.word(4), self.at['start'])

    def test_layout(self):
        # The TPA ends at the BIOS, whose PSA is on a 256-byte boundary;
        # the kernel the link lays out follows the system stack, and ends
        # below the program's stack and base page at FD00H.
        self.assertEqual(self.at['PSA'] & 0xFF, 0)
        self.assertEqual(self.word(self.at['mrt'] + 8), self.at['BIOS_ORG'])
        self.assertLessEqual(self.at['bss_end'], self.at['SYSSTK'] - 1024)
        with open(os.path.join(SAMPLES8000, 'cpm8000sys.inc')) as f:
            end = int(re.search(r'ending at ([0-9A-F]+)H', f.read()).group(1), 16)
        self.assertLessEqual(end, 0xFD00 - 1024)


class Bios86Tables(unittest.TestCase):
    # read_hex() skips the extended address record, so the memory is the
    # system segment.
    def setUp(self):
        self.mem = memory(os.path.join(SAMPLES86, 'cpm86bios.hex'))
        self.at = labels(os.path.join(SAMPLES86, 'cpm86bios.lst'))

    def test_skew(self):
        xlt = self.at['xlt']
        self.assertEqual(list(self.mem[xlt:xlt + 26]), DRI_TRANS)

    def test_dpb(self):
        dpb = self.at['dpb']
        self.assertEqual(bytes(self.mem[dpb:dpb + 15]), DRI_DPB)

    def test_hd8_dpb(self):
        dpb = self.at['dpb_hd8']
        self.assertEqual(bytes(self.mem[dpb:dpb + 15]), HD8_DPB)

    def test_alv_fits_hd8(self):
        # One bit a block: hd8's DSM 1015 takes 127 bytes a drive.
        alv = [self.mem[self.at['dph0'] + 16 * d + 14] |
               self.mem[self.at['dph0'] + 16 * d + 15] << 8 for d in range(4)]
        self.assertEqual(alv[0], self.at['alv'])
        self.assertTrue(all(b - a >= 1015 // 8 + 1 for a, b in zip(alv, alv[1:])))

    def test_jump_table(self):
        # CP/M-86 System Guide: 21 3-byte jumps at 2500H, INIT to SETIOB.
        names = ['init', 'wboot', 'const', 'conin', 'conout', 'list',
                 'punch', 'reader', 'home', 'seldsk', 'settrk', 'setsec',
                 'setdma', 'read', 'write', 'listst', 'sectran', 'setdmab',
                 'getsegb', 'getiob', 'setiob']
        for i, name in enumerate(names):
            at = 0x2500 + 3 * i
            self.assertEqual(self.mem[at], 0xE9, name)
            target = (at + 3 + (self.mem[at + 1] | self.mem[at + 2] << 8)) & 0xFFFF
            self.assertEqual(target, self.at[name], name)

    def test_cold_boot_above_bios(self):
        # cpm86.asm, with the reset vector, sits above the BIOS's
        # scratch in the system segment: F000:FFF0 is FFFF0H, JMPF
        # F000:boot.
        boot = labels(os.path.join(SAMPLES86, 'cpm86.lst'))
        mem = memory(os.path.join(SAMPLES86, 'cpm86.hex'))
        self.assertGreater(boot['buffer'] - 32, self.at['stack'])
        self.assertEqual(bytes(mem[0xFFF0:0xFFF5]),
                         bytes([0xEA, boot['boot'] & 0xFF, boot['boot'] >> 8,
                                0x00, 0xF0]))
        self.assertEqual(self.mem[0xFFF0], 0xE5)
        for name in ('cpm86.hex', 'cpm86bios.hex'):
            with open(os.path.join(SAMPLES86, name)) as f:
                self.assertEqual(f.readline().strip(), ':02000004000FEB')
        self.assertEqual(cpm_disk.CCP86_SEG, 0xF000)

    def test_cpm86(self):
        with tempfile.TemporaryDirectory() as tmp:
            sys_ = os.path.join(tmp, 'CPM.SYS')
            code = bytearray(range(256)) * 0x26
            code[0x0A] = 8  # an autoload command
            with open(sys_, 'wb') as f:
                f.write(bytes([1, 0x60, 0x02]).ljust(128, b'\0') + code)
            bios = os.path.join(tmp, 'bios.hex')
            with open(bios, 'w') as f:
                f.write(':02000004000FEB\n')
                f.write(cpm_disk.ihex(0, 0x2500, b'\xE9\x12\x34'))
                f.write(cpm_disk.ihex(0, 0x2510, b'\x55'))
                f.write(cpm_disk.ihex(1, 0, b''))
            out = os.path.join(tmp, 'OUT.SYS')
            cpm_disk.cpm86(sys_, bios, out)
            with open(out, 'rb') as f:
                cmd = f.read()
        # GENCMD's 8080 model: one code group, its length in paragraphs
        # as minimum, at F000H.
        self.assertEqual(cmd[:9], bytes([1, 0x52, 0x02, 0x00, 0xF0,
                                         0x52, 0x02, 0, 0]))
        self.assertEqual(len(cmd), 128 + 0x252 * 16)
        system = cmd[128:]
        self.assertEqual(system[0x0A], 0)
        self.assertEqual(system[0x24FF], code[0x24FF])
        self.assertEqual(system[0x2500:0x2503], b'\xE9\x12\x34')
        self.assertEqual(system[0x2510], 0x55)
        self.assertEqual(system[0x2511:], bytes(15))


def srec_memory(path):
    mem = {}
    with open(path) as f:
        for line in f.read().split():
            n = int(line[2:4], 16)
            record = bytes.fromhex(line[2:4 + 2 * n])
            assert line.startswith('S2') and sum(record) & 0xFF == 0xFF
            addr = int(line[4:10], 16)
            for i, byte in enumerate(record[4:-1]):
                mem[addr + i] = byte
    return mem


class Cpm68kSystem(unittest.TestCase):
    def test_command_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            sys_ = os.path.join(tmp, 'CPM.SYS')
            body = bytes(range(1, 256)) * 2
            header = (b'\x60\x1a' + (400).to_bytes(4, 'big')
                      + (110).to_bytes(4, 'big') + (36).to_bytes(4, 'big')
                      + bytes(8) + (0x15000).to_bytes(4, 'big') + b'\xff\xff')
            with open(sys_, 'wb') as f:
                f.write(header + body[:510])
            out = os.path.join(tmp, 'cpm.s19')
            cpm_disk.cpm68k(sys_, out)
            mem = srec_memory(out)
        self.assertEqual(min(mem), 0x15000)
        self.assertEqual(mem[0x15000], 1)
        self.assertEqual(mem[0x15000 + 509], body[509])
        self.assertEqual(mem[0x15000 + 510], 0)        # BSS
        self.assertEqual(max(mem), 0x15000 + 510 + 36 - 1)

    def test_still_relocatable(self):
        with tempfile.TemporaryDirectory() as tmp:
            sys_ = os.path.join(tmp, 'CPM.REL')
            with open(sys_, 'wb') as f:
                f.write(b'\x60\x1a' + bytes(26))
            with self.assertRaises(SystemExit):
                cpm_disk.cpm68k(sys_, os.path.join(tmp, 'cpm.s19'))

    def test_cpm15000_sr(self):
        with tempfile.TemporaryDirectory() as tmp:
            sr = os.path.join(tmp, 'CPM15000.SR')
            with open(sr, 'wb') as f:
                f.write(b'S2080150004EF90001\r\nS9030000FC\r\n'
                        b'\x1a\x1aS2240150')
            out = os.path.join(tmp, 'cpm.s19')
            cpm_disk.cpm68k(sr, out)
            mem = srec_memory(out)
        self.assertEqual([mem[0x15000 + i] for i in range(4)],
                         [0x4E, 0xF9, 0x00, 0x01])
        self.assertEqual(mem[cpm_disk.CPM15000_BSS[0]], 0)
        self.assertEqual(max(mem), cpm_disk.CPM15000_BSS[1] - 1)


class Cpm8000Boot(unittest.TestCase):
    # samples/z8002/cpm8000load.inc, which the Z8002's and the Z8001's
    # cold boots include, reads CPM.SYS as cpm-disk.py writes it.
    CPUS = {'z8002': 'cpm8002', 'z8001': 'cpm8001'}

    def boot(self, cpu):
        folder = os.path.join(PROJ, 'samples', cpu)
        stem = self.CPUS[cpu]
        return (memory(os.path.join(folder, stem + '.hex')),
                labels(os.path.join(folder, stem + '.lst')),
                labels(os.path.join(folder, 'cpm8000bios.lst')))

    def test_hd8(self):
        # The BIOS's hd8 DPB: BSH 6, 64 records a block, and OFF 2.
        for cpu in self.CPUS:
            mem, at, bios = self.boot(cpu)
            dpb = memory(os.path.join(PROJ, 'samples', cpu, 'cpm8000bios.hex'))
            off = bios['dpb_hd8']
            self.assertEqual(1 << dpb[off + 2], at['BLOCK_RECORDS'])
            self.assertEqual(dpb[off + 15], at['HD8_OFF'])

    def test_z8002_entry(self):
        # The reset vector starts the cold boot, which enters the BIOS's.
        mem, at, bios = self.boot('z8002')
        self.assertEqual(mem[4] << 8 | mem[5], at['boot'])
        self.assertEqual(at['COLD'], bios['start'])
        self.assertLess(at['recbuf'] + 128, at['SYS_BASE'])

    def test_z8001_entry(self):
        # Nonsegmented in segment 0, above the system, whose PSA's reset
        # entry it takes.
        mem, at, bios = self.boot('z8001')
        self.assertEqual(mem[2] << 8 | mem[3], 0x4000)
        self.assertEqual(mem[6] << 8 | mem[7], at['boot'])
        self.assertEqual(at['SYS_BASE'], bios['PSA'])
        self.assertLessEqual(at['SYS_END'], at['boot'])

    def test_systems_fit(self):
        for cpu in self.CPUS:
            _, at, _ = self.boot(cpu)
            with open(os.path.join(PROJ, 'samples', cpu, 'cpm8000sys.inc')) as f:
                end = int(re.search(r'ending at ([0-9A-F]+)H', f.read()).group(1), 16)
            self.assertLessEqual(end + 127, at['SYS_END'])
            self.assertLessEqual(at['MAX_RECORDS'] * 128 - 20,
                                 at['SYS_END'] - at['SYS_BASE'])

    def test_read_as_the_boot_does(self):
        # The largest CPM.SYS the Z8001's cold boot takes, found by name in
        # one directory entry and read by its 16-bit block numbers, from
        # track 2 + block/4, sector (block%4)*64.
        _, at, _ = self.boot('z8001')
        image = {a: a * 7 & 0xFF for a in range(1, 0xEF00 - 0x6C)}
        with tempfile.TemporaryDirectory() as tmp:
            sysfile = os.path.join(tmp, 'cpm.sys')
            xout_link.write_xout(sysfile, image, 0)
            out = os.path.join(tmp, 'a.dsk')
            cpm_disk.make(out, [], [sysfile], cpm_disk.HD8)
            with open(out, 'rb') as f:
                disk = f.read()
        f = cpm_disk.HD8
        entry = next(disk[at_ + i:at_ + i + 32]
                     for at_ in range(f.offset(2, 0), f.offset(3, 0), 128)
                     for i in range(0, 128, 32)
                     if disk[at_ + i:at_ + i + 12] == b'\0CPM     SYS')
        self.assertEqual(entry[14], 0)
        records = (entry[12] & 3) * 128 + entry[15]
        self.assertEqual(records, at['MAX_RECORDS'])
        data = bytearray()
        for k in range(8):
            block = entry[16 + 2 * k] | entry[17 + 2 * k] << 8
            for r in range(at['BLOCK_RECORDS']):
                if len(data) < records * 128:
                    at_ = f.offset(at['HD8_OFF'] + (block >> 2), (block & 3) * 64 + r)
                    data += disk[at_:at_ + 128]
        self.assertEqual(data[:4], bytes([0xEE, 0x03, 0, 1]))
        length = data[18] << 8 | data[19]
        self.assertEqual(length, max(image) + 1)
        self.assertEqual(data[20], 0)
        self.assertTrue(all(data[20 + a] == b for a, b in image.items()))


class ImageLayout(unittest.TestCase):
    def test_sector_offset(self):
        # debugger/sector_disk.cpp: (track * 26 + sector - 1) * 128
        self.assertEqual(cpm_disk.offset(0, 1), 0)
        self.assertEqual(cpm_disk.offset(1, 1), 26 * 128)
        self.assertEqual(cpm_disk.offset(76, 26), 256256 - 128)
        self.assertEqual(cpm_disk.SIZE, 77 * 26 * 128)

    def test_data_records_skewed(self):
        # Logical record 1 of track 2 is physical sector 7.
        self.assertEqual(cpm_disk.record_offset(0), cpm_disk.offset(2, 1))
        self.assertEqual(cpm_disk.record_offset(1), cpm_disk.offset(2, 7))
        self.assertEqual(cpm_disk.record_offset(26), cpm_disk.offset(3, 1))

    def test_system_tracks(self):
        with tempfile.TemporaryDirectory() as tmp:
            hexfile = os.path.join(tmp, 'sys.hex')
            with open(hexfile, 'w') as f:
                for addr, byte in ((0xE400, 0x11), (0xFA00, 0x22),
                                   (0xFD7F, 0x33)):
                    s = [1, addr >> 8, addr & 0xFF, 0, byte]
                    s.append(-sum(s) & 0xFF)
                    f.write(':' + bytes(s).hex().upper() + '\n')
                f.write(':00000001FF\n')
            out = os.path.join(tmp, 'a.dsk')
            cpm_disk.make(out, [hexfile], [])
            with open(out, 'rb') as f:
                image = f.read()
        # CCP from track 0 sector 2, the BIOS from track 1 sector 20, up
        # to the end of track 1: what cpm80.asm and wboot read.
        self.assertEqual(image[cpm_disk.offset(0, 2)], 0x11)
        self.assertEqual(image[cpm_disk.offset(1, 20)], 0x22)
        self.assertEqual(image[cpm_disk.offset(1, 26) + 127], 0x33)
        self.assertEqual(image[cpm_disk.offset(0, 1)], 0xE5)

    def test_sys_keeps_uncovered_bytes(self):
        image = bytearray(b'\xe5' * cpm_disk.SIZE)
        with tempfile.TemporaryDirectory() as tmp:
            first, second = (os.path.join(tmp, n) for n in ('1.hex', '2.hex'))
            for path, addr, byte in ((first, 0xE400, 0x11), (first, 0xFA00, 0x22),
                                     (second, 0xFA00, 0x33)):
                rec = [1, addr >> 8, addr & 0xFF, 0, byte]
                with open(path, 'a') as f:
                    f.write(':' + bytes(rec + [-sum(rec) & 0xFF]).hex() + '\n')
            cpm_disk.put_system(image, [first])
            cpm_disk.put_system(image, [second], cpm_disk.get_system(image))
        self.assertEqual(image[cpm_disk.offset(0, 2)], 0x11)  # CCP kept
        self.assertEqual(image[cpm_disk.offset(1, 20)], 0x33)  # BIOS new

    def test_format_by_size(self):
        self.assertIs(cpm_disk.format_of(0), cpm_disk.IBM3740)
        self.assertIs(cpm_disk.format_of(256256), cpm_disk.IBM3740)
        self.assertIs(cpm_disk.format_of(8 * 1024 * 1024), cpm_disk.HD8)
        for size in (256257, 8 * 1024 * 1024 - 1, 8 * 1024 * 1024 + 1):
            with self.assertRaises(SystemExit):
                cpm_disk.format_of(size)

    def test_hd8_layout(self):
        f = cpm_disk.HD8
        # Sectors from 0, no skew: record n of track 2 is LSN 512 + n.
        self.assertEqual(f.offset(0, 0), 0)
        self.assertEqual(f.offset(255, 255), 8 * 1024 * 1024 - 128)
        self.assertEqual(f.record_offset(0), 512 * 128)
        self.assertEqual(f.record_offset(257), (512 + 257) * 128)
        # The system at ibm-3740's numbers: sector 1 of track 1 is LSN 257.
        offsets = dict(cpm_disk.system_offsets(f))
        self.assertEqual(offsets[0], 2 * 128)
        self.assertEqual(offsets[25], 257 * 128)

    def test_hd8_files_round_trip(self):
        with tempfile.TemporaryDirectory() as tmp:
            big = os.path.join(tmp, 'BIG.DAT')
            data = bytes(range(256)) * 600  # 150K: three 64K entries
            with open(big, 'wb') as f:
                f.write(data)
            out = os.path.join(tmp, 'h.dsk')
            cpm_disk.make(out, [], [big], cpm_disk.HD8)
            self.assertEqual(os.path.getsize(out), 8 * 1024 * 1024)
            image = cpm_disk.load(out)
        entries = cpm_disk.files(image)[(0, 'BIG.DAT')]
        # 1200 records: 512 an entry; extents 3, 7 and the 10th (9).
        self.assertEqual([e[12] for e in entries], [3, 7, 9])
        self.assertEqual([e[15] for e in entries], [128, 128, 48])
        self.assertEqual(cpm_disk.entry_blocks(entries[0], cpm_disk.HD8)[0], 4)
        self.assertEqual(cpm_disk.contents(image, entries), data)

    def test_files_round_trip(self):
        with tempfile.TemporaryDirectory() as tmp:
            big = os.path.join(tmp, 'BIG.DAT')
            data = bytes(range(256)) * 80  # 20K: two extents
            with open(big, 'wb') as f:
                f.write(data)
            out = os.path.join(tmp, 'a.dsk')
            cpm_disk.make(out, [], [big])
            image = cpm_disk.load(out)
        found = cpm_disk.files(image)
        entries = found[(0, 'BIG.DAT')]
        self.assertEqual([e[12] for e in entries], [0, 1])  # EX
        self.assertEqual([e[15] for e in entries], [128, 32])  # RC
        self.assertEqual(entries[0][16], 2)  # first block past the directory
        self.assertEqual(cpm_disk.contents(image, entries), data)

    def test_put_and_era(self):
        with tempfile.TemporaryDirectory() as tmp:
            paths = []
            for name, size in (('KEEP.COM', 3000), ('MOVE.BAS', 700)):
                paths.append(os.path.join(tmp, name))
                with open(paths[-1], 'wb') as f:
                    f.write(bytes([len(name)]) * size)
            out = os.path.join(tmp, 'b.dsk')
            open(out, 'wb').close()  # an empty image is a blank disk
            cpm_disk.put(out, paths)
            cpm_disk.era(out, ['MOVE.BAS'])
            cpm_disk.put(out, [paths[0]])  # replaces, not duplicates
            image = cpm_disk.load(out)
        found = cpm_disk.files(image)
        self.assertEqual(list(found), [(0, 'KEEP.COM')])
        self.assertEqual(cpm_disk.contents(image, found[(0, 'KEEP.COM')])[:3000],
                         bytes([8]) * 3000)


if __name__ == '__main__':
    unittest.main()
