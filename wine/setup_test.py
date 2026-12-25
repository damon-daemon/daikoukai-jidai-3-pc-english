"""Fill dump/test/game from orig/ and add the CD music (tracks split from cd/image). Rerun any time; saves are kept."""
import os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
G = os.path.join(ROOT, 'dump', 'test', 'game')
for f in os.listdir(os.path.join(ROOT, 'orig')):
    d = open(os.path.join(ROOT, 'orig', f), 'rb').read()
    if f == 'KOEICDA.DLL':
        assert d.count(b'WINMM.dll') == 1
        d = d.replace(b'WINMM.dll', b'CDSMM.dll')
    open(os.path.join(G, f), 'wb').write(d)
m = os.path.join(G, 'MUSIC'); os.makedirs(m, exist_ok=True)
img = os.path.join(ROOT, 'cd', 'image', 'DaikIII.img')
lba = lambda t: sum(int(x) * k for x, k in zip(t.split(':'), (4500, 75, 1)))
cue = open(os.path.join(ROOT, 'cd', 'image', 'DaikIII.cue')).read()
st = {int(n): lba(t) for n, t in re.findall(r'TRACK (\d+) AUDIO\s+INDEX 0 \S+\s+INDEX 1 (\S+)', cue)}
end = os.path.getsize(img) // 2352
with open(img, 'rb') as f:
    for n in sorted(st):
        a, b = st[n] - 150, st.get(n + 1, end + 150) - 150          # 2 s pregap in front, as cdsmm.c expects
        p = os.path.join(m, 'TRACK%02d.BIN' % n)
        if not os.path.exists(p) or os.path.getsize(p) != (b - a) * 2352:
            f.seek(a * 2352); open(p, 'wb').write(f.read((b - a) * 2352))
print(len(st), 'tracks')
