/* Program strings of CDS95.EXE. build/patches.h (tools/patchgen.py) defines
     STRINGS[]      strings moved out of the EXE (too long for their slot)
     PATCHES[]   { va, len, kind, check, data }, NPATCHES entries
   P_BYTES: write data[len] at va, if the FNV-1a hash of the len bytes there is check.
   P_BLOB:  write the address STRINGS + *(DWORD *)data at va (a reference to a moved string), if the address there is check. */
#include <windows.h>
#include "hook.h"
typedef BYTE u8; typedef WORD u16; typedef DWORD u32;
enum { P_BYTES, P_BLOB };
struct patch { u32 va; u16 len; u8 kind; u32 check; const u8 *data; };
#include "patches.h"
void exe_patches(void)
{
    DWORD i, a;
    for (i = 0; i < NPATCHES; i++) {
        const struct patch *p = &PATCHES[i];
        if (p->kind == P_BYTES) { poke(p->va, p->len, p->check, p->data); continue; }
        if (*(DWORD *)p->va != p->check) { bad++; note("reference does not fit", p->va, *(DWORD *)p->va); continue; }
        a = (DWORD)STRINGS + *(const DWORD *)p->data; put(p->va, &a, 4); ok++;
    }
}
