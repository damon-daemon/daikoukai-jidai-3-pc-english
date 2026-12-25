"""Project folders. cd/ = disc image + its files, orig/ = expanded clean game files, script/ = working
text (Japanese + English), build/ = output: all git-ignored. tl/ = our own English."""
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ORIG, BUILD, SCRIPT, TL, CD = (os.path.join(ROOT, d) for d in ('orig', 'build', 'script', 'tl', 'cd'))
EXE_NAME = 'CDS95.EXE'


def orig(name):
    p = os.path.join(ORIG, name.upper())
    if not os.path.exists(p):
        raise FileNotFoundError('orig/%s missing: run tools/setup.py first' % name)
    return p


HOOK = os.path.join(ROOT, 'hook')
TEST_GAME = os.path.join(ROOT, 'dump', 'test', 'game')
PAK_NAME = 'CDS95EN.PAK'
