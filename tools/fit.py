"""fit.py [-v]: do the English texts fit the fields of the text widget (hook/text.c field_text)? Same line breaking as the hook.
Tables = arrays of string pointers in the EXE. -v prints the longest five of each as well."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import exestr, pixfont
ADV = {c: a for c, (_, a) in pixfont.glyphs().items()}
# name, first pointer, stride, end of table (None = up to the first word that is no string), width, height, line pitch
FIELDS = [('encyclopedia', 0x5277b0, 4, 0x5277b0 + 273 * 4, 224, 192, 16), ('encyclopedia title', 0x4c0c98, 0x5c, None, 224, 32, 16),
          ('book of finds', 0x5635b0, 4, None, 224, 208, 20), ('finds, page', 0x5635b0, 4, None, 288, 176, 20),
          ('finds, title', 0x510c20, 0x50, None, 224, 32, 20), ('item without price', 0x535ce8, 4, None, 384, 112, 20),
          ('item with picture', 0x535ce8, 4, None, 256, 112, 20)]


def width(s):
    return sum(ADV.get(c, 8 if ord(c) < 256 else 16) for c in s)


def lines(s, w):
    n, x = 1, 0
    for j, para in enumerate(s.split('\n')):
        if j:
            n, x = n + 1, 0
        for i, word in enumerate(para.split(' ')):
            ww = width(word)
            sp = ADV.get(' ', 8) if i else 0
            if x and x + sp + ww > w:
                n, x, sp = n + 1, 0, 0
            for c in word if ww > w else [word]:
                cw = width(c)
                if x + sp + cw > w and x:
                    n, x, sp = n + 1, 0, 0
                x, sp = x + sp + cw, 0
    return n


def main():
    e = exestr.Exe()
    tl = exestr.load_tl()
    jp = exestr.japanese()
    en = exestr.resolve(jp, tl)
    for name, first, stride, end, w, h, pitch in FIELDS:
        room, rows, none, va = -(-h // pitch), [], 0, first
        while end is None or va < end:
            p = int.from_bytes(e.pe.get_data(va - exestr.BASE, 4), 'little')
            if p not in jp and not end:
                break
            t = en.get(p)
            none += not t
            if t:
                rows.append((lines(t.replace('\\n', '\n'), w), p, t))
            va += stride
        over = [r for r in rows if r[0] > room]
        print(f'{name}: {len(rows)} English, {none} without; room {room} lines, longest {max(r[0] for r in rows) if rows else 0}, too long {len(over)}')
        for r in over if '-v' not in sys.argv else sorted(rows)[-5:]:
            print('   %d lines %06x %s' % r)


if __name__ == '__main__':
    main()
