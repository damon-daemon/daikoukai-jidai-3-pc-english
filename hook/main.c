/* Our KOEIDSND.DLL for Daikoukai Jidai III: Costa del Sol (Koei 1996, Windows 95, Ver 1.2): runtime patches of CDS95.EXE.

   The game's sound effects are in KOEIDSND.DLL. Ours takes that name, the player's original is renamed to KOEIDSNJ.DLL and all
   exports are forwarded to it (exports.def). No file of the game is changed. The loader runs DllMain before the EXE's first
   instruction: EXE strings (exepatch.c), event text and message boxes (text.c), and what the game needs on a modern Windows:
   its own DirectDraw in a window (minidd.c) and a palette device. */
#include <windows.h>
#include "hook.h"
#define GAME_STAMP 0x375636f5u                /* PE timestamp of CDS95.EXE 1.2 */
char dir[MAX_PATH];                            /* game folder */
static HANDLE lf = INVALID_HANDLE_VALUE;

/* TEXTLOG.TXT next to the game, written only if it exists (tools/install.py --log) */
void note(const char *s, DWORD a, DWORD b)
{
    char t[256]; DWORD w;
    if (lf != INVALID_HANDLE_VALUE) WriteFile(lf, t, wsprintfA(t, "%.200s %lx %lx\r\n", s, a, b), &w, NULL);
}
/* poke: len bytes at va, if the FNV-1a hash of what is there matches (another EXE build is left alone) */
int ok, bad;
DWORD fnv(const BYTE *p, DWORD n)
{
    DWORD h = 0x811c9dc5u;
    while (n--) h = (h ^ *p++) * 16777619u;
    return h;
}
void put(DWORD va, const void *b, DWORD len)
{
    DWORD old, k;
    VirtualProtect((void *)va, len, PAGE_EXECUTE_READWRITE, &old);
    for (k = 0; k < len; k++) ((BYTE *)va)[k] = ((const BYTE *)b)[k];
    VirtualProtect((void *)va, len, old, &old);
}
void poke(DWORD va, DWORD len, DWORD check, const void *b)
{
    if (fnv((BYTE *)va, len) != check) { bad++; note("patch does not fit: va, hash", va, fnv((BYTE *)va, len)); return; }
    put(va, b, len); ok++;
}
/* call / jmp to our function, nops behind it */
void branch(DWORD va, DWORD len, DWORD check, BYTE op, void *to)
{
    BYTE b[16]; DWORD k;
    for (k = 0; k < 16; k++) b[k] = 0x90;
    b[0] = op; *(DWORD *)(b + 1) = (DWORD)to - (va + 5);
    poke(va, len, check, b);
}
void import(DWORD slot, const char *dll, const char *name, void *to)
{
    if (*(DWORD *)slot == (DWORD)GetProcAddress(GetModuleHandleA(dll), name)) put(slot, &to, 4), ok++;
    else bad++, note(name, slot, *(DWORD *)slot);
}
/* The game refuses to start without a 256-colour palette device; minidd.c does its DirectDraw, so just say that there is one. */
HRESULT WINAPI mini_create(void *, void **, void *);
static int WINAPI caps(HDC dc, int i)
{
    int r = GetDeviceCaps(dc, i);
    return i == RASTERCAPS ? r | RC_PALETTE : i == SIZEPALETTE ? 256 : i == NUMRESERVED ? 20 : r;
}
static UINT WINAPI syspal(HDC dc, UINT first, UINT n, PALETTEENTRY *e)
{
    UINT i, k; HGDIOBJ h = GetStockObject(DEFAULT_PALETTE);
    for (i = 0; e && i < n; i++) {
        k = first + i; k = k < 10 ? k : k >= 246 ? k - 236 : 0;
        GetPaletteEntries(h, k, 1, &e[i]);
    }
    return n;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, void *x)
{
    BYTE *exe = (BYTE *)GetModuleHandleA(NULL); int i, n = 0; char p[MAX_PATH + 16];
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    GetModuleFileNameA(h, dir, MAX_PATH);
    for (i = 0; dir[i]; i++) if (dir[i] == '\\') n = i;
    dir[n] = 0;
    wsprintfA(p, "%s\\TEXTLOG.TXT", dir);
    lf = CreateFileA(p, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (lf != INVALID_HANDLE_VALUE) SetFilePointer(lf, 0, NULL, FILE_END);
    if (exe != (BYTE *)0x400000 || *(DWORD *)(exe + *(DWORD *)(exe + 0x3c) + 8) != GAME_STAMP) {
        note("not the known CDS95.EXE", (DWORD)exe, 0); return TRUE;
    }
    SetCurrentDirectoryA(dir);               /* the game opens its files as "C:NAME.CDS" */
    import(0x6143d0, "ddraw.dll", "DirectDrawCreate", mini_create);
    import(0x6143e8, "gdi32.dll", "GetDeviceCaps", caps);
    import(0x6143d8, "gdi32.dll", "GetSystemPaletteEntries", syspal);
    /* Game bug: the pressed-button shift (0x428260) fills w + 1 bytes, one of them before the buffer = heap header: two "inc eax" -> nop */
    poke(0x4282be, 1, fnv((const BYTE *)"\x40", 1), "\x90"); poke(0x4282cd, 1, fnv((const BYTE *)"\x40", 1), "\x90");
    text_init(); rsrc_init(); entry_init(); help_init(); format_init();
    note("system / text patches ok, bad", ok, bad);
    ok = bad = 0; exe_patches(); note("EXE string patches ok, bad", ok, bad);
    return TRUE;
}
