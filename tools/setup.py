"""Make orig/ (the game's files, unpacked) from the disc and check them against tools/files.tsv.

usage: setup.py DISC [--write]      DISC = the disc's root or its CDS95 folder (default: cd/files); --write: make files.tsv from this copy
Files named *.xx_ are SZDD (MS COMPRESS). An .iso is unpacked with tools/isox.py first."""
import hashlib, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import paths

TSV = os.path.join(paths.ROOT, 'tools', 'files.tsv')
LAST = {'EX_': 'E', 'DL_': 'L', 'CD_': 'S'}


def szdd(d):
    assert d[:8] == b'SZDD\x88\xf0\x27\x33' and d[8] == 0x41
    size = int.from_bytes(d[10:14], 'little')
    win, pos, out, i = bytearray(b' ' * 4096), 4096 - 16, bytearray(), 14
    while i < len(d) and len(out) < size:
        flags = d[i]; i += 1
        for b in range(8):
            if i >= len(d) or len(out) >= size:
                break
            if flags >> b & 1:
                run = (d[i],); i += 1
                for c in run:
                    out.append(c); win[pos] = c; pos = (pos + 1) & 4095
            else:
                p, n = d[i] | (d[i + 1] & 0xf0) << 4, (d[i + 1] & 15) + 3; i += 2
                for k in range(n):
                    c = win[(p + k) & 4095]
                    out.append(c); win[pos] = c; pos = (pos + 1) & 4095
    assert len(out) >= size, (len(out), size)
    return bytes(out[:size])


def main():
    args = [a for a in sys.argv[1:] if a != '--write']
    src = args[0] if args else os.path.join(paths.CD, 'files')
    src = next((os.path.join(src, f) for f in os.listdir(src) if f.upper() == 'CDS95' and os.path.isdir(os.path.join(src, f))), src)
    os.makedirs(paths.ORIG, exist_ok=True)
    rows = []
    for f in os.listdir(src):
        name = f.upper(); d = open(os.path.join(src, f), 'rb').read()
        if d[:4] == b'SZDD':
            d = szdd(d); name = name[:-1] + LAST[name[-3:]]
        open(os.path.join(paths.ORIG, name), 'wb').write(d)
        rows.append('%s\t%d\t%s' % (name, len(d), hashlib.sha1(d).hexdigest()))
    rows.sort()
    if '--write' in sys.argv:
        open(TSV, 'w').write('\n'.join(rows) + '\n')
    bad = sorted(set(open(TSV).read().split('\n')[:-1]) ^ set(rows))
    print('\n'.join(bad))
    print('%d files, %s' % (len(rows), 'NOT the known release (1.2)' if bad else 'all match the known release (1.2)'))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
