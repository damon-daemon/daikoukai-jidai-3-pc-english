#!/bin/bash
# CDSMM.DLL -> dump/test/game (clang + lld, Wine's headers and import libraries)
set -e
cd "$(dirname "$0")"; OUT=../dump/test/game; L=/usr/lib/wine/i386-windows; T=$(mktemp -d)
clang --target=i686-windows-gnu -O2 -ffreestanding -fno-builtin -nostdinc -isystem $(clang -print-resource-dir)/include -isystem /usr/include/wine/msvcrt -isystem /usr/include/wine/windows -c cdsmm.c -o $T/a.o
ld.lld -m i386pe --kill-at --shared -e _DllMain@12 -o $OUT/CDSMM.DLL $T/a.o cdsmm.def $L/libwinmm.a $L/libgdi32.a $L/libuser32.a $L/libkernel32.a
rm -r "$T"
