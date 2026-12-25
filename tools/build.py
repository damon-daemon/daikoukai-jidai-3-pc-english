"""Build build/KOEIDSND.DLL: font.h, events.h, patches.h, then hook/build.sh"""
import os, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import events, fontgen, patchgen, paths

fontgen.main()
events.header()
patchgen.main()
subprocess.run([os.path.join(paths.HOOK, 'build.sh')], check=True)
