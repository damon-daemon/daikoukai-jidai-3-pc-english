"""English labels in the pictures (|bmN) of the help file, from tl/hlp_gfx.txt. In a label's box the letters are found by brightness,
replaced by ground from the same row, and the English is drawn in their colour. Sizes stay, so links on a picture (hot spots) fit.
Left alone: the title logo (|bm118, 64) and pictures that are metafiles.

|bm: "lp", u16 1, u32 offset; type 6 = DIB, packing (bit 0 RLE, bit 1 LZ77), sizes as compressed integers, u32 offsets of pixels, hot spots.

usage: hlpgfx.py OUT_PREFIX [N ...]    changed pictures, 2x, old | new (local check)"""
import collections, os, re, struct, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import paths, pixfont  # noqa: E402

GREEN = 0, 128, 0


def number(d, p, big=True):
    if big and d[p] & 1: return struct.unpack_from('<I', d, p)[0] >> 1, p + 4
    if big or d[p] & 1: return struct.unpack_from('<H', d, p)[0] >> 1, p + 2
    return d[p] >> 1, p + 1


def unrle(d):
    o, i = bytearray(), 0
    while i < len(d):
        c = d[i]; i += 1
        if c & 0x80: o += d[i:i + (c & 0x7f)]; i += c & 0x7f
        else: o += d[i:i + 1] * c; i += 1
    return bytes(o)


def pixels(b):
    """(place, packed length, packing, unpacked length, pixels) of a |bm file"""
    import hlp
    p = 10; v = []
    for big in (1, 1, 0, 0, 1, 1, 1, 1, 1, 1): x, p = number(b, p, big); v.append(x)
    at = 8 + struct.unpack_from('<I', b, p)[0]; raw = b[at:at + v[8]]
    raw = hlp.lz77(raw) if b[9] & 2 else raw; raw = unrle(raw) if b[9] & 1 else raw
    return at, v[8], b[9], len(raw), raw


class Pic:
    """4 / 8 bpp picture; px[y][x] = palette index"""
    def __init__(self, b):
        import hlp
        self.magic = b[:4]; assert b[:4] in (b'lp\1\0', b'lP\1\0') and b[8] == 6 and struct.unpack_from('<I', b, 4)[0] == 8, b[:9]
        p = 10; v = []
        for big in (1, 1, 0, 0, 1, 1, 1, 1, 1, 1): x, p = number(b, p, big); v.append(x)
        self.v, (po, ho) = v, struct.unpack_from('<II', b, p); p += 8
        self.w, self.h, self.bpp, self.pal = v[4], v[5], v[3], b[p:8 + po]; assert self.bpp in (4, 8)
        raw = b[8 + po:8 + po + v[8]]; raw = hlp.lz77(raw) if b[9] & 2 else raw; raw = unrle(raw) if b[9] & 1 else raw
        st = (self.w * self.bpp + 31) // 32 * 4; self.hot = b[8 + ho:8 + ho + v[9]] if v[9] else b''
        rows = [raw[y * st:y * st + st] for y in range(self.h - 1, -1, -1)]
        self.px = [list(r[:self.w]) if self.bpp == 8 else [c for k in r for c in (k >> 4, k & 15)][:self.w] for r in rows]
        self.web = all(v % 51 == 0 for i in {c for r in self.px for c in r} for v in self.pal[i * 4:i * 4 + 3])        # dithered
        self.rgb = [(self.pal[i + 2], self.pal[i + 1], self.pal[i]) for i in range(0, len(self.pal) - 3, 4)]

    def pack(self):
        st = (self.w * self.bpp + 31) // 32 * 4; raw = b''
        for r in reversed(self.px):
            if self.bpp == 4: r = r + [0] * (st * 2 - self.w); r = [r[i] << 4 | r[i + 1] for i in range(0, st * 2, 2)]
            raw += bytes(r) + bytes(st - len(r))
        k = 0                       # not packed: tools/pak.py can then take every unchanged pixel from the player's own file
        v = self.v[:]; v[8] = len(raw)
        big = lambda x: struct.pack('<H', x << 1) if x < 0x8000 else struct.pack('<I', x << 1 | 1)
        o = bytes((6, k)) + big(v[0]) + big(v[1]) + bytes([v[2] << 1, v[3] << 1]) + b''.join(map(big, v[4:]))
        po = len(o) + 8 + len(self.pal)
        return self.magic + struct.pack('<I', 8) + o + struct.pack('<II', po, po + len(raw) if self.hot else 0) + self.pal + raw + self.hot

    def near(self, c): return min(range(len(self.rgb)), key=lambda i: sum((a - b) ** 2 for a, b in zip(self.rgb[i], c)))

    def erase(self, x0, y0, x1, y1):
        """-> colour of the letters that were in the box"""
        L = [(r * 3 + g * 6 + b) / 10 for r, g, b in self.rgb]; P = [(x, y) for y in range(y0, y1) for x in range(x0, x1)]
        v = sorted(L[self.px[y][x]] for x, y in P); mid = v[len(v) // 2]; far = max(mid - v[0], v[-1] - mid); s = 1 if v[-1] - mid > mid - v[0] else -1
        d = {(x, y): (L[self.px[y][x]] - mid) * s for x, y in P}
        c = collections.Counter(self.px[y][x] for x, y in P if d[x, y] >= .8 * far).most_common(1)[0][0]
        flat = collections.Counter(self.px[y][x] for x, y in P).most_common(1)[0][1] > .4 * len(P) and not self.web    # shrunken pictures: faint edges
        ink = {p for p in P if d[p] > (max(.06 * far, 5) if flat else max((.3 if self.web else .2) * far, 12))}
        ink |= {(x + i, y + j) for x, y in ink for i in (-1, 0, 1) for j in (-1, 0, 1)} & set(P); old = [r[:] for r in self.px]
        ground = min((old[y][x] for x, y in P), key=lambda i: abs(L[i] - mid))
        for x, y in ink:
            for e in [k * j for j in range(8, x1 - x0, 8) for k in (1, -1)] + [k * j for j in range(1, x1 - x0) for k in (1, -1)]:
                if x0 <= x + e < x1 and (x + e, y) not in ink: self.px[y][x] = old[y][x + e]; break
            else: self.px[y][x] = ground
        return c

    def text(self, x, y, s, c):
        g = pixfont.glyphs(); g['°'] = (bytes([0] * 3 + [0x40, 0xa0, 0x40] + [0] * 10), 4); col, pts = c, []
        for ch in s:
            if ch in '{}': col = self.near(GREEN) if ch == '{' else c; continue
            for j, r in enumerate(g[ch][0]): pts += [(x + i, y + j - pixfont.TOP, col) for i in range(8) if r >> (7 - i) & 1]
            x += g[ch][1]
        return pts


def width(s): g = pixfont.glyphs(); return sum(4 if c == '°' else g[c][1] for c in s if c not in '{}') - 1 if s else 0


def options(opt): return re.fullmatch(r'([lcr])(g)?(\d+)?(?:o(-?\d+),(-?\d+))?', opt).groups()


def clear(p, box, opt):
    """-> colour for the English"""
    x0, y0, x1, y1 = box; ox, oy = options(opt)[3:]
    assert 0 <= x0 < x1 <= p.w and 0 <= y0 < y1 <= p.h, (box, p.w, p.h)
    if ox:
        old = [r[:] for r in p.px]
        for y in range(y0, y1): p.px[y][x0:x1] = old[y + int(oy)][x0 + int(ox):x1 + int(ox)]
        return p.near((255, 255, 255))
    return p.erase(*box)


def draw(p, box, opt, s, c):
    x0, y0, x1, y1 = box; errs = []; a, grid, step, ox, oy = options(opt)
    lines = s.split('\\n'); step = int(step or 15); y = y0 + (y1 - y0 - (len(lines) - 1) * step - 9) // 2
    for t in lines:
        w = width(t)
        if grid: pts = [q for i, ch in enumerate(t[::2]) for q in p.text(x0 + 8 + i * 16, y, ch, c)]; w = 0
        else: pts = p.text({'l': x0, 'c': x0 + (x1 - x0 - w) // 2, 'r': x1 - w - 1}[a], y, t, c)
        if w > x1 - x0: errs.append('%r is %d, room %d' % (t, w, x1 - x0))
        if ox:
            for x, yy, _ in pts:
                for i in (-1, 0, 1):
                    for j in (-1, 0, 1): p.px[yy + j][x + i] = p.near((0, 0, 0))
        for x, yy, k in pts:
            if 0 <= x < p.w and 0 <= yy < p.h: p.px[yy][x] = k
        y += step
    return errs


def table():
    out = collections.defaultdict(list)
    for l in open(os.path.join(paths.TL, 'hlp_gfx.txt'), encoding='utf-8'):
        if l[0] != '#':
            n, b, t = l.rstrip('\n').split('\t'); *b, o = b.split(); out[int(n)].append((tuple(map(int, b)), o, t))
    return out


def one(a):
    n, b, labels = a; p = Pic(b); q = Pic(p.pack()); assert q.px == p.px and q.hot == p.hot and q.pal == p.pal, n
    cs = [clear(p, box, opt) for box, opt, _ in labels]
    errs = ['|bm%d %s' % (n, e) for l, c in zip(labels, cs) for e in draw(p, *l, c)]; return n, p.pack(), errs


def run(jobs):
    """in parallel where fork exists (scripts without a main guard call this), else one by one"""
    import multiprocessing as mp
    if 'fork' not in mp.get_all_start_methods(): return [one(j) for j in jobs]
    with mp.get_context('fork').Pool(min(8, os.cpu_count() or 1)) as pool: return pool.map(one, jobs, 1)


def pictures(name, files):
    """{'|bmN': new bytes} for one help file"""
    if name != 'CDS95.HLP': return {}
    R = run([(n, files['|bm%d' % n], t) for n, t in table().items()])
    errs = [e for r in R for e in r[2]]
    for e in errs: print('picture:', e)
    assert not errs, '%d picture labels too wide' % len(errs)
    return {'|bm%d' % n: b for n, b, _ in R}


if __name__ == '__main__':
    import hlp
    from PIL import Image

    def image(p):
        im = Image.new('RGB', (p.w, p.h)); im.putdata([p.rgb[c] for r in p.px for c in r]); return im.resize((p.w * 2, p.h * 2), 0)
    F = hlp.Hlp(paths.orig('CDS95.HLP')).files; T = table(); want = [int(v) for v in sys.argv[2:]] or sorted(T); sheets = []; x = y = rh = 0; W = 1900
    sheet = Image.new('RGB', (W, 1500), 'gray'); e = []
    R = run([(n, F['|bm%d' % n], T[n]) for n in want])
    for n, b, errs in R:
        e += errs; im = image(Pic(b))
        if x + im.width > W: x, y, rh = 0, y + rh + 6, 0
        if y + im.height > 1500: sheets.append(sheet); sheet = Image.new('RGB', (W, 1500), 'gray'); x = y = rh = 0
        sheet.paste(im, (x, y)); x += im.width + 6; rh = max(rh, im.height)
    sheets.append(sheet)
    for i, s in enumerate(sheets): s.save('%s%d.png' % (sys.argv[1], i))
    print('\n'.join(e)); print(len(want), 'pictures', len(sheets), 'sheets')
