/* WinHelp: CDS95.HLP -> english\CDS95.HLP. The original stays untouched.
   The English help holds Koei's pictures, so the patch only has the differences (CDS95EN.PAK, format: tools/pak.py). When the help is opened:
   english\NAME is used if its size and CRC-32 are the expected ones; else it is made from the original in the game folder (checked too).
   If anything is missing or the folder is not writable, the Japanese help opens. */
#include <windows.h>
#include "hook.h"
static DWORD crc(const BYTE *p, DWORD n)
{
    DWORD c = 0xffffffffu, i, k, v; static DWORD t[256];
    if (!t[1]) for (i = 0; i < 256; i++) { for (v = i, k = 0; k < 8; k++) v = v & 1 ? 0xedb88320u ^ (v >> 1) : v >> 1; t[i] = v; }
    while (n--) c = t[(c ^ *p++) & 0xff] ^ (c >> 8);
    return ~c;
}
static DWORD rd32(const BYTE *p) { return p[0] | p[1] << 8 | p[2] << 16 | (DWORD)p[3] << 24; }
static void drop(BYTE *m) { if (m) VirtualFree(m, 0, MEM_RELEASE); }
static BYTE *load(const char *p, DWORD *size, DWORD room)                    /* whole file into new memory (at least room bytes), or NULL */
{
    HANDLE h = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); BYTE *m; DWORD got;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    *size = GetFileSize(h, NULL);
    m = VirtualAlloc(NULL, (*size > room ? *size : room) + 1, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (m && (!ReadFile(h, m, *size, &got, NULL) || got != *size)) { drop(m); m = NULL; }
    CloseHandle(h);
    return m;
}
static BOOL save(const char *p, const BYTE *m, DWORD n)
{
    char tmp[MAX_PATH + 40]; DWORD w; BOOL done; HANDLE h;
    wsprintfA(tmp, "%s.tmp", p);
    h = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return FALSE;
    done = WriteFile(h, m, n, &w, NULL) && w == n;
    CloseHandle(h);
    if (done) { DeleteFileA(p); done = MoveFileA(tmp, p); }                  /* MoveFileEx does not work on Windows 95 */
    if (!done) DeleteFileA(tmp);
    return done;
}
static DWORD num(const BYTE **p, const BYTE *end)
{
    DWORD v = 0; int s;
    for (s = 0; *p < end && s < 35; s += 7) { BYTE b = *(*p)++; v |= (DWORD)(b & 0x7f) << s; if (!(b & 0x80)) return v; }
    return 0xffffffffu;
}
/* WinHelp's packing of pictures; FALSE unless it gives exactly n bytes */
static BOOL unlz(const BYTE *p, const BYTE *end, BYTE *out, DWORD max, DWORD *n)
{
    DWORD o = 0, k, l, d; int b; BYTE f;
    while (p < end) for (f = *p++, b = 0; b < 8 && p < end; b++, f >>= 1) {
        if (!(f & 1)) { if (o >= max) return FALSE; out[o++] = *p++; continue; }
        if (p + 1 >= end) { p = end; break; }
        k = p[0] | p[1] << 8; p += 2; d = (k & 0xfff) + 1; l = (k >> 12) + 3;
        if (d > o || l > max - o) return FALSE;
        while (l--) { out[o] = out[o - d]; o++; }
    }
    *n = o; return TRUE;
}
static BOOL unrle(const BYTE *p, const BYTE *end, BYTE *out, DWORD n)
{
    DWORD o = 0, l; BYTE c;
    while (p < end) {
        l = (c = *p++) & 0x7f;
        if (l > n - o || (c & 0x80 ? l > (DWORD)(end - p) : p >= end)) return FALSE;
        if (c & 0x80) while (l--) out[o++] = *p++;
        else { while (l--) out[o++] = *p; p++; }
    }
    return o == n;
}
static BOOL unpack(const BYTE *p, DWORD len, DWORD kind, BYTE *out, DWORD n)
{
    BYTE *m; DWORD k, max = 2 * n + 64; BOOL good;
    if (kind == 2) return unlz(p, p + len, out, n, &k) && k == n;
    if (kind == 1) return unrle(p, p + len, out, n);
    if (kind != 3 || !(m = VirtualAlloc(NULL, max, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE))) return FALSE;
    good = unlz(p, p + len, m, max, &k) && unrle(m, m + k, out, n);
    drop(m); return good;
}
/* old = osz bytes of the original with room for total (the unpacked pictures go behind it) */
static BOOL apply(BYTE *old, DWORD osz, DWORD total, const BYTE *p, const BYTE *end, BYTE *out, DWORD nsz)
{
    DWORD o = 0, last = 0, n, z, src, i; BYTE t;
    while (p < end) {
        if ((t = *p++) == 2) return o == nsz;
        n = num(&p, end);
        if (t == 3) {
            DWORD len = num(&p, end), kind = num(&p, end), size = num(&p, end);
            if (n > osz || len > osz - n || size > total - osz || size > 0x1000000 || !unpack(old + n, len, kind, old + osz, size)) return FALSE;
            osz += size; continue;
        }
        if (t > 3 || n > nsz - o) return FALSE;
        if (t == 0) {
            if (n > (DWORD)(end - p)) return FALSE;
            for (i = 0; i < n; i++) out[o++] = *p++;
        } else {
            z = num(&p, end); src = z & 1 ? last - (z >> 1) - 1 : last + (z >> 1);
            if (src > osz || n > osz - src) return FALSE;
            for (i = 0; i < n; i++) out[o++] = old[src + i];
            last = src + n;
        }
    }
    return FALSE;
}
/* one entry of the pack: TRUE if english\NAME is there and right */
static BOOL prepare(const BYTE *e, const BYTE *pak, DWORD size)
{
    char name[16], en[MAX_PATH + 32], ja[MAX_PATH + 32]; BYTE *m, *out; BOOL good = FALSE; DWORD n, i, total; const BYTE *p;
    DWORD osz = rd32(e + 16), ocrc = rd32(e + 20), nsz = rd32(e + 24), ncrc = rd32(e + 28), off = rd32(e + 32), len = rd32(e + 36);
    for (i = 0; i < 15; i++) name[i] = e[i];
    name[15] = 0;
    wsprintfA(en, "%s\\english\\%s", dir, name); wsprintfA(ja, "%s\\%s", dir, name);
    if ((m = load(en, &n, 0))) { good = n == nsz && crc(m, n) == ncrc; drop(m); if (good) return TRUE; }
    if (off > size || len > size - off) { note("help: bad pack entry", off, len); return FALSE; }
    p = pak + off; total = num(&p, p + len);
    if (total < osz || total > 0x8000000 || !(m = load(ja, &n, total))) { note("help: original missing", 0, 0); return FALSE; }
    if (n != osz || crc(m, n) != ocrc) note("help: another original (size, crc)", n, crc(m, n));
    else if ((out = VirtualAlloc(NULL, nsz + 1, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE))) {
        if (!apply(m, osz, total, p, pak + off + len, out, nsz) || crc(out, nsz) != ncrc) note("help: the pack does not fit", nsz, 0);
        else if (!save(en, out, nsz)) note("help: cannot write to the folder english", GetLastError(), 0);
        else good = TRUE;
        drop(out);
    }
    drop(m);
    return good;
}
static BOOL ready(void)
{
    static BOOL done; char p[MAX_PATH + 32]; BYTE *pak; DWORD size, n, k; BOOL good;
    if (done) return TRUE;
    wsprintfA(p, "%s\\CDS95EN.PAK", dir);
    if (!(pak = load(p, &size, 0))) { note("help: no CDS95EN.PAK", 0, 0); return FALSE; }
    good = size >= 12 && rd32(pak) == 0x4e453343u /* "C3EN" */ && rd32(pak + 4) == 2 && (n = rd32(pak + 8)) && n < 16 && 12 + 40 * n <= size;
    if (good) {
        wsprintfA(p, "%s\\english", dir); CreateDirectoryA(p, NULL);
        for (k = 0; k < n; k++) good &= prepare(pak + 12 + 40 * k, pak, size);
    } else note("help: bad CDS95EN.PAK", size, 0);
    drop(pak);
    return done = good;
}
static BOOL WINAPI help(HWND w, const char *file, UINT cmd, DWORD data)
{
    static char en[MAX_PATH + 32];
    note(file ? file : "help", cmd, data);
    /* HELP_QUIT comes at every end of the game: nothing to prepare for it */
    if (file && cmd != HELP_QUIT && ready()) { wsprintfA(en, "%s\\english\\CDS95.HLP", dir); file = en; }
    return WinHelpA(w, file, cmd, data);
}
void help_init(void) { import(0x61458c, "user32.dll", "WinHelpA", help); }
