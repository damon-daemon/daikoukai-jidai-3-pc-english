#!/bin/bash
# Build our KOEIDSND.DLL -> ../build/KOEIDSND.DLL. Inputs in ../build: font.h, events.h, patches.h (tools/build.py makes them, then calls this).
# clang + lld with Wine's headers and import libraries; -march=pentium and version 4.0 for Windows 95.
set -e
cd "$(dirname "$0")"; B=../build; L=/usr/lib/wine/i386-windows; OBJ=""
for f in main exepatch text format rsrc entry help minidd; do
    clang --target=i686-windows-gnu -march=pentium -O2 -Wall -Wno-pointer-sign -ffreestanding -fno-builtin -nostdinc -isystem $(clang -print-resource-dir)/include \
        -isystem /usr/include/wine/msvcrt -isystem /usr/include/wine/windows -I$B -c $f.c -o $B/$f.o
    OBJ="$OBJ $B/$f.o"
done
ld.lld -m i386pe --kill-at --shared -e _DllMain@12 --major-os-version 4 --minor-os-version 0 --major-subsystem-version 4 --minor-subsystem-version 0 \
    -o $B/KOEIDSND.DLL $OBJ exports.def $L/libgdi32.a $L/libuser32.a $L/libkernel32.a
echo built build/KOEIDSND.DLL
