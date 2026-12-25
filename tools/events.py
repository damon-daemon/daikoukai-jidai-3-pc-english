"""Event script texts (messages, questions, hints in STORY0.CDS ...) -> English, keyed by the FNV-1a hash of the Japanese bytes.

The game's files are not changed: hook/text.c looks the text up when the interpreter shows it (build/events.h).

  tl/events/NAME.txt       HASH<TAB>English   (no Koei text in the repo)
  script/events/NAME.txt   HASH<TAB>Japanese<TAB>English   (local working copy; each text only in the first file that has it)

A text starts with "speaker：": the game finds the portrait by that name in its own tables, so the English has no speaker; the
header puts there what tl/exestr.txt has for the name (or the Japanese). %s = the player's name (％ｓ in the game).
A choice menu is one text here, its answers divided by "／" ("/" in the English); the game splits it first, so the header has a row for each answer.

  events.py export | save | apply FILE | header | stats      apply: HASH<TAB>English lines into script/ and tl/"""
import os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import exestr, ls11, patchgen, paths  # noqa: E402

FILES = ['STORY0', 'STORY1', 'DISEV', 'ECQ', 'EDG', 'EEX', 'EHT', 'PCQ', 'PDG', 'PEX', 'PHT', 'HIST_EV', 'HISTCHR']
TEXT = re.compile(rb'\x0a((?:[\x81-\x9f\xe0-\xea][\x40-\x7e\x80-\xfc]|[\x20-\x7e\xa1-\xdf])+)\x00')
TL, WORK = os.path.join(paths.TL, 'events'), os.path.join(paths.SCRIPT, 'events')


def japanese():
    """-> {file: {hash: text}}, every text once"""
    out, seen = {}, {}
    for f in FILES:
        d = out[f] = {}
        for b in ls11.unpack(open(paths.orig(f + '.CDS'), 'rb').read()):
            for m in TEXT.finditer(bytes(b)):
                try:
                    t = m[1].decode('cp932')
                except UnicodeDecodeError:
                    continue
                h = patchgen.fnv(m[1])
                if not re.search('[\u3041-\u30fe\u4e00-\u9fff]', t):
                    continue
                assert seen.setdefault(h, t) == t, 'hash collision'
                if not any(h in x for x in out.values()):
                    d[h] = t
    return out


def load(folder, col):
    out = {}
    for f in FILES:
        p = os.path.join(folder, f + '.txt')
        for ln in open(p, encoding='utf-8') if os.path.exists(p) else ():
            c = ln.rstrip('\n').split('\t')
            if ln[0] != '#' and len(c) > col and c[col]:
                out[int(c[0], 16)] = c[col]
    return out


def export():
    en = {**load(TL, 1), **load(WORK, 2)}
    os.makedirs(WORK, exist_ok=True)
    for f, d in japanese().items():
        with open(os.path.join(WORK, f + '.txt'), 'w', encoding='utf-8') as o:
            o.writelines('%08x\t%s\t%s\n' % (h, t, en.get(h, '')) for h, t in d.items())


def save():
    en = load(WORK, 2)
    os.makedirs(TL, exist_ok=True)
    for f, d in japanese().items():
        if any(h in en for h in d):
            with open(os.path.join(TL, f + '.txt'), 'w', encoding='utf-8') as o:
                o.write('# %s.CDS: hash of the Japanese text<TAB>English (tools/events.py)\n' % f)
                o.writelines('%08x\t%s\n' % (h, en[h]) for h in d if h in en)


def apply():
    known = {h for d in japanese().values() for h in d}
    export()
    new = {}
    for i, ln in enumerate(open(sys.argv[2], encoding='utf-8'), 1):
        h, sep, e = ln.rstrip('\n').partition('\t')
        if not ln.strip() or ln[0] == '#':
            continue
        if not (sep and e and int(h, 16) in known):
            sys.exit('%s:%d: unknown hash or no English: %s' % (sys.argv[2], i, ln))
        if int(h, 16) in new:
            sys.exit('%s:%d: hash twice: %s' % (sys.argv[2], i, ln))
        new[int(h, 16)] = e
    for f in FILES:
        p = os.path.join(WORK, f + '.txt')
        rows = [ln.rstrip('\n').split('\t') for ln in open(p, encoding='utf-8')]
        with open(p, 'w', encoding='utf-8') as o:
            o.writelines('%s\t%s\t%s\n' % (h, t, new.get(int(h, 16), e)) for h, t, e in rows)
    save()
    print('%d lines applied' % len(new))


def names():
    """{Japanese EXE string: its English}; a speaker must read the same everywhere"""
    jp = exestr.japanese()
    out = {}
    for va, e in exestr.resolve(jp, exestr.load_tl()).items():
        out.setdefault(jp[va], set()).add(e)
    return out


def header():
    en, nm, rows, n, bad = load(TL, 1), names(), {}, 0, []
    for d in japanese().values():
        for h, t in d.items():
            who, sep, body = t.partition('：')
            if not sep:
                who, body = '', t
            w = nm.get(who, {who})
            if len(w) > 1:
                bad.append('speaker %s has several English names: %s' % (who, w))
            w = min(w)
            if h not in en and w == who:
                continue
            n += h in en
            e = en.get(h, body)
            if h in en and '／' in t:
                a, b = t.split('／'), e.split('/')
                if len(a) != len(b):
                    bad.append('%08x: number of answers differs: %s' % (h, e))
                for x, y in zip(a, b):
                    x, y = patchgen.fnv(x.encode('cp932')), y.strip().encode('cp932')
                    if rows.setdefault(x, y) != y:
                        bad.append('answer with two English forms: %s / %s' % (rows[x].decode('cp932'), y.decode('cp932')))
                continue
            if h in en:
                if len(re.findall('％[ｓＳ]', body)) != e.count('%s'):
                    bad.append('%08x: %%s differs: %s' % (h, e))
                e = e.replace('%s', '％ｓ')
            rows[h] = (w + sep + e).encode('cp932')
    if bad:
        sys.exit('\n'.join(sorted(set(bad))))
    os.makedirs(paths.BUILD, exist_ok=True)
    with open(os.path.join(paths.BUILD, 'events.h'), 'w') as o:
        o.write('/* generated by tools/events.py */\nstatic const struct event EVENTS[] = {\n')
        for h in sorted(rows):
            o.write('{0x%08x,"%s"},\n' % (h, ''.join(chr(c) if 32 <= c < 127 and c not in b'"\\?' else '\\%03o' % c for c in rows[h])))
        o.write('{0xffffffff,""}};\n#define NEVENTS %d\n' % len(rows))
    print('events: %d English, %d with only the speaker changed' % (n, len(rows) - n))


def stats():
    en, tot = load(TL, 1), [0, 0]
    for f, d in japanese().items():
        k = sum(h in en for h in d)
        tot[0] += k; tot[1] += len(d)
        print('%-8s %4d / %4d' % (f, k, len(d)))
    print('%-8s %4d / %4d' % ('all', *tot))


if __name__ == '__main__':
    {'export': export, 'save': save, 'apply': apply, 'header': header, 'stats': stats}.get((sys.argv + [''])[1], lambda: sys.exit(__doc__))()
