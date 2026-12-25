"""Build build/KOEIDSND.DLL (font.h, events.h, patches.h, rsrc.h, then hook/build.sh) and build/CDS95EN.PAK (the help as differences to
Koei's files). --nohelp: leaves the help and the pack as they are."""
import os, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import events, fontgen, hlp, pak, patchgen, paths, rsrc

os.makedirs(paths.BUILD, exist_ok=True); os.makedirs(paths.SCRIPT, exist_ok=True)
fontgen.main()
events.header()
patchgen.main()
rsrc.main_header()
if '--nohelp' not in sys.argv:
    hlp.main()
    pak.make(os.path.join(paths.BUILD, paths.PAK_NAME), [(n, open(os.path.join(paths.BUILD, n), 'rb').read()) for n in ('CDS95.HLP', 'CDS95.CNT')])
subprocess.run([os.path.join(paths.HOOK, 'build.sh')], check=True)
