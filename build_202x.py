#!/usr/bin/env python3
"""Shooting Love 202X disc builder.

Builds a Dreamcast GDI with Exzeal (Shooting Love 2007, NAOMI) and Trizeal (Dreamcast) behind one boot menu,
from YOUR OWN files. Nothing from either game ships with this kit.

  python3 build_202x.py            (finds the files next to it)
  python3 build_202x.py --sl2007 sl2007.zip --bios naomi.zip --trizeal "Trizeal.cdi" --out "Shooting Love 202X"

  --sl2007   MAME-style sl2007.zip (fpr-24413.ic8 .. fpr-24416.ic11), or a zip that contains it
  --bios     naomi.zip (any NAOMI BIOS set with epr-21576*.ic27), or a zip that contains it
  --trizeal  Trizeal (Japan) Dreamcast disc: .cdi, a .gdi's track03.bin, or a zip holding one
Needs only Python 3.8+. Writes about 640 MB."""
import argparse, io, os, struct, sys, tempfile, zipfile, zlib

SEC = 2048; BASE = 45000
EXZ_LBA, EXZ_SECS = 46854, 100352
PROG_LBA, PROG_SECS = EXZ_LBA + EXZ_SECS, 768
BIOS_LBA, BIOS_SECS = PROG_LBA + PROG_SECS, 14
TRI_LBA, TRI_SECS, TRI_BYTES = BIOS_LBA + BIOS_SECS, 524, 1072300
FILLER_END = 260870
CHIPS = [('fpr-24413.ic8', 0x30f0dcda), ('fpr-24414.ic9', 0x5475556e), ('fpr-24415.ic10', 0x133c742c), ('fpr-24416.ic11', 0x562fb88e)]
HERE = os.path.dirname(os.path.abspath(__file__))

def die(m): sys.exit('error: ' + m)

def open_member(path, want):
    """Find a member by name (case-insensitive) in a zip, or in a zip inside it."""
    z = zipfile.ZipFile(path)
    names = {n.lower().split('/')[-1]: n for n in z.namelist()}
    for w in want:
        if w.lower() in names: return z, names[w.lower()]
    for n in z.namelist():
        if n.lower().endswith('.zip'):
            try:
                inner = zipfile.ZipFile(io.BytesIO(z.read(n)))
            except zipfile.BadZipFile: continue
            inames = {m.lower().split('/')[-1]: m for m in inner.namelist()}
            for w in want:
                if w.lower() in inames: return inner, inames[w.lower()]
    return None, None

class Cart:
    """The 256 MB Shooting Love 2007 cart, read on demand from the four chips (stored decrypted in the set)."""
    def __init__(self, path):
        self.parts = []
        for name, crc in CHIPS:
            z, m = open_member(path, [name])
            if not z: die('%s not found in %s' % (name, path))
            if z.getinfo(m).CRC != crc: print('warning: %s has CRC %08x, expected %08x' % (name, z.getinfo(m).CRC, crc))
            self.parts.append((z, m))
        z, m = self.parts[0]
        with z.open(m) as f:
            if f.read(5) != b'NAOMI': die('sl2007 chip 1 does not start with a NAOMI header (encrypted dump?)')
    def read(self, off, n):
        out = bytearray()
        while n:
            i, o = divmod(off, 0x4000000); k = min(n, 0x4000000 - o)
            z, m = self.parts[i]
            with z.open(m) as f:
                f.seek(o); out += f.read(k)
            off += k; n -= k
        return bytes(out)

class Trizeal:
    """Trizeal's GD data track (LBA 45000 on) as 2048-byte sectors, from a .cdi or a track03.bin."""
    def __init__(self, path):
        self.f = open(path, 'rb'); f = self.f
        CH, pos, found = 64 << 20, 0, None
        while found is None:
            f.seek(pos); buf = f.read(CH + 16)
            if not buf: die('no ISO9660 volume found in ' + path)
            i = buf.find(b'\x01CD001\x01')
            if i >= 0: found = pos + i
            pos += CH
        for ss, hdr in ((2352, 24), (2336, 8), (2352, 16), (2048, 0)):
            base = found - hdr - 16 * ss
            if base < 0: continue
            f.seek(base + 17 * ss + hdr + 1)
            if f.read(5) == b'CD001': break
        else: die('cannot work out the sector size of ' + path)
        self.base, self.ss, self.hdr = base, ss, hdr
    def read(self, lba, n=1):
        out = bytearray()
        for i in range(n):
            self.f.seek(self.base + (lba - BASE + i) * self.ss + self.hdr); out += self.f.read(SEC)
        return bytes(out)

def main():
    ap = argparse.ArgumentParser(description='Shooting Love 202X disc builder')
    ap.add_argument('--sl2007'); ap.add_argument('--bios'); ap.add_argument('--trizeal')
    ap.add_argument('--out', default='Shooting Love 202X')
    a = ap.parse_args()
    # anything not given is looked for next to this script and in the current folder
    here = [os.getcwd(), HERE, os.path.dirname(HERE)]
    def find(test):
        for d in here:
            for n in sorted(os.listdir(d)):
                p = os.path.join(d, n)
                if os.path.isfile(p) and test(n.lower(), p): return p
        return None
    def zip_has(p, names):
        try: return open_member(p, names)[0] is not None
        except (zipfile.BadZipFile, OSError): return False
    if not a.sl2007: a.sl2007 = find(lambda n, p: n.endswith('.zip') and zip_has(p, [CHIPS[0][0]]))
    if not a.bios: a.bios = find(lambda n, p: n.endswith('.zip') and 'naomi' in n and zip_has(p, ['epr-21576h.ic27', 'epr-21576g.ic27', 'epr-21576e.ic27', 'epr-21576d.ic27', 'epr-21576.ic27']))
    if not a.trizeal: a.trizeal = find(lambda n, p: 'trizeal' in n and n.endswith(('.cdi', '.zip', '.bin', '.iso')))
    for what, v in (('Shooting Love 2007 (sl2007.zip)', a.sl2007), ('NAOMI BIOS (naomi.zip)', a.bios), ('Trizeal disc image', a.trizeal)):
        if not v: die('could not find the %s - put it next to build_202x.py or pass it on the command line' % what)
        print('%-32s %s' % (what, v))
    loader = open(os.path.join(HERE, '1ST_READ.BIN'), 'rb').read()
    cart = Cart(a.sl2007)
    z, m = open_member(a.bios, ['epr-21576h.ic27', 'epr-21576g.ic27', 'epr-21576e.ic27', 'epr-21576d.ic27', 'epr-21576.ic27'])
    if not z: die('no NAOMI BIOS (epr-21576*.ic27) in ' + a.bios)
    bios = z.read(m)[0x60000:0x67000]
    tmp = None
    if zipfile.is_zipfile(a.trizeal):                       # a zipped disc image: unpack it next to the output
        z = zipfile.ZipFile(a.trizeal)
        cand = [n for n in z.namelist() if n.lower().endswith(('.cdi', '.bin', '.iso'))]
        if not cand: die('no .cdi/.bin/.iso inside ' + a.trizeal)
        name = max(cand, key=lambda n: z.getinfo(n).file_size)
        os.makedirs(a.out, exist_ok=True)
        tmp = os.path.join(tempfile.gettempdir(), 'sl202x_trizeal' + os.path.splitext(name)[1])
        print('unpacking', name)
        with z.open(name) as src, open(tmp, 'wb') as dst:
            while True:
                b = src.read(1 << 20)
                if not b: break
                dst.write(b)
    tri = Trizeal(tmp or a.trizeal)
    # Trizeal's directory: 1ST_READ.BIN and the 000.DAT filler must be where this build expects them
    pvd = tri.read(BASE + 16)
    rl, rs = struct.unpack_from('<I', pvd, 158)[0], struct.unpack_from('<I', pvd, 166)[0]
    root = bytearray(tri.read(rl, (rs + SEC - 1) // SEC)); ents = {}; o = 0
    while o < rs:
        n = root[o]
        if n == 0: o = (o // SEC + 1) * SEC; continue
        nm = bytes(root[o + 33:o + 33 + root[o + 32]]).split(b';')[0]
        ents[nm] = (o, struct.unpack_from('<I', root, o + 2)[0], struct.unpack_from('<I', root, o + 10)[0]); o += n
    if ents.get(b'000.DAT', (0, 0, 0))[1:] != (EXZ_LBA, (FILLER_END - EXZ_LBA) * SEC) or \
       ents.get(b'1ST_READ.BIN', (0, 0, 0))[1:] != (45021, TRI_BYTES):
        die('this does not look like the Trizeal (Japan) disc this build is made for')
    last = max(l + (s + SEC - 1) // SEC for _, l, s in ents.values())
    ro = ents[b'1ST_READ.BIN'][0]
    struct.pack_into('<I', root, ro + 10, len(loader)); struct.pack_into('>I', root, ro + 14, len(loader))

    os.makedirs(a.out, exist_ok=True)
    out = open(os.path.join(a.out, 'track03.bin'), 'wb')
    ip = bytearray(cart.read(0x1000000, 16 * SEC)); ip[0x80:0x100] = b'SHOOTING LOVE 202X'.ljust(128)
    special = {}
    def region(lba, data):
        for i in range(0, len(data), SEC): special[lba + i // SEC] = data[i:i + SEC].ljust(SEC, b'\0')
    region(BASE, bytes(ip))
    region(rl, bytes(root))
    region(45021, loader.ljust(TRI_SECS * SEC, b'\0'))
    region(BIOS_LBA, bios.ljust(BIOS_SECS * SEC, b'\0'))
    region(TRI_LBA, tri.read(45021, TRI_SECS)[:TRI_BYTES].ljust(TRI_SECS * SEC, b'\0'))
    lba = BASE; step = 512
    while lba < last:
        if EXZ_LBA <= lba < EXZ_LBA + EXZ_SECS:            # Exzeal's cart volume
            n = min(step, EXZ_LBA + EXZ_SECS - lba)
            out.write(cart.read(0x1000000 + (lba - EXZ_LBA) * SEC, n * SEC)); lba += n
        elif PROG_LBA <= lba < PROG_LBA + PROG_SECS:       # its program
            out.write(cart.read((lba - PROG_LBA) * SEC, PROG_SECS * SEC)); lba += PROG_SECS
        elif lba in special:
            out.write(special[lba]); lba += 1
        else:
            n = 1
            while n < step and lba + n < last and lba + n not in special and not (EXZ_LBA <= lba + n < PROG_LBA + PROG_SECS): n += 1
            out.write(tri.read(lba, n)); lba += n
        if lba % 20000 < step: print('\r  %3d%%' % ((lba - BASE) * 100 // (last - BASE)), end='', flush=True)
    out.close(); print('\r  100%')
    open(os.path.join(a.out, 'track01.bin'), 'wb').write(b'\0' * 300 * SEC)
    open(os.path.join(a.out, 'track02.raw'), 'wb').write(b'\0' * 300 * 2352)
    open(os.path.join(a.out, 'disc.gdi'), 'w').write('3\n1 0 4 2048 track01.bin 0\n2 450 0 2352 track02.raw 0\n3 45000 4 2048 track03.bin 0\n')
    if tmp:
        tri.f.close()
        try: os.remove(tmp)
        except OSError: print('note: could not remove the temporary copy', tmp)
    print('done:', os.path.join(a.out, 'disc.gdi'))

if __name__ == '__main__':
    main()
