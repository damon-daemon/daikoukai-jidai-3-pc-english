/* CDSMM.DLL: stands in for WINMM.dll in KOEICDA.DLL (setup_test.py renames that import).
 * The MCI "cdaudio" commands play the ripped CD tracks, MUSIC\TRACKnn.BIN (raw 44.1 kHz 16-bit stereo
 * with the 2 s pregap in front); everything else goes to the real winmm (see cdsmm.def). */
#include <windows.h>
#include <mmsystem.h>
#define CDID   0x4344
#define SECTOR 2352
#define PREGAP (150 * SECTOR)
#define LAST   29
#define NBUF   6
#define BUFSZ  (SECTOR * 10)                 /* 10 frames = 0.13 s */

static CRITICAL_SECTION cs;
static char dir[MAX_PATH];
static DWORD timefmt = MCI_FORMAT_MSF, cur_track = 1;
static volatile LONG stop_req, mode = MCI_MODE_STOP;
static HANDLE thread, wake;
static HWAVEOUT wo;
static struct { DWORD track, from, to; } job;   /* from/to in CD frames inside the track */
static char bufs[NBUF][BUFSZ];

static HANDLE open_track(DWORD t)
{
    char p[MAX_PATH + 32];
    wsprintfA(p, "%s\\MUSIC\\TRACK%02u.BIN", dir, t);
    return CreateFileA(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
}
static DWORD frames(DWORD t)
{
    HANDLE f; DWORD n;
    if (t < 2 || t > LAST || (f = open_track(t)) == INVALID_HANDLE_VALUE) return 0;
    n = GetFileSize(f, NULL); CloseHandle(f);
    return n > PREGAP ? (n - PREGAP) / SECTOR : 0;
}
static DWORD WINAPI player(void *arg)
{
    WAVEHDR h[NBUF]; HANDLE f; DWORD i, n, left = (job.to - job.from) * SECTOR; int eof = 0, busy;
    for (i = 0; i < NBUF; i++) {
        h[i].lpData = bufs[i]; h[i].dwBufferLength = BUFSZ; h[i].dwFlags = 0; h[i].dwLoops = 0;
        waveOutPrepareHeader(wo, &h[i], sizeof h[i]); h[i].dwFlags |= WHDR_DONE;
    }
    f = open_track(job.track);
    if (f == INVALID_HANDLE_VALUE) eof = 1;
    else SetFilePointer(f, PREGAP + job.from * SECTOR, NULL, FILE_BEGIN);
    while (!stop_req) {
        for (busy = i = 0; i < NBUF; i++) {
            if (!(h[i].dwFlags & WHDR_DONE)) { busy = 1; continue; }
            if (eof) continue;
            n = left < BUFSZ ? left : BUFSZ;
            if (!n || !ReadFile(f, bufs[i], n, &n, NULL) || !n) { eof = 1; continue; }
            left -= n; h[i].dwBufferLength = n; h[i].dwFlags &= ~WHDR_DONE;
            if (waveOutWrite(wo, &h[i], sizeof h[i])) { h[i].dwFlags |= WHDR_DONE; eof = 1; }
            else busy = 1;
        }
        if (eof && !busy) break;
        WaitForSingleObject(wake, 100);
    }
    waveOutReset(wo);
    for (i = 0; i < NBUF; i++) waveOutUnprepareHeader(wo, &h[i], sizeof h[i]);
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    mode = MCI_MODE_STOP;
    return 0;
}
static void stop(void)
{
    if (thread) {
        stop_req = 1; SetEvent(wake);
        WaitForSingleObject(thread, INFINITE); CloseHandle(thread); thread = NULL;
    }
    if (wo) { waveOutClose(wo); wo = NULL; }
    mode = MCI_MODE_STOP;
}
static DWORD msf(DWORD f) { return MCI_MAKE_MSF(f / 4500, f / 75 % 60, f % 75); }
static DWORD play(DWORD fl, const MCI_PLAY_PARMS *p)
{
    WAVEFORMATEX w; DWORD id, len;
    if (!(fl & MCI_FROM)) {                     /* no start position: resume, or replay */
        if (mode == MCI_MODE_PAUSE) { waveOutRestart(wo); mode = MCI_MODE_PLAY; return 0; }
        if (mode == MCI_MODE_PLAY) return 0;
        job.track = cur_track; job.from = 0;
    } else {
        job.track = MCI_TMSF_TRACK(p->dwFrom);
        job.from = (MCI_TMSF_MINUTE(p->dwFrom) * 60 + MCI_TMSF_SECOND(p->dwFrom)) * 75 + MCI_TMSF_FRAME(p->dwFrom);
    }
    stop();
    if (!(len = frames(job.track))) return MCIERR_OUTOFRANGE;
    job.to = len;
    if ((fl & MCI_TO) && MCI_TMSF_TRACK(p->dwTo) == job.track) {
        DWORD to = (MCI_TMSF_MINUTE(p->dwTo) * 60 + MCI_TMSF_SECOND(p->dwTo)) * 75 + MCI_TMSF_FRAME(p->dwTo);
        if (to < len) job.to = to;
    }
    if (job.from >= job.to) return MCIERR_OUTOFRANGE;
    w.wFormatTag = WAVE_FORMAT_PCM; w.nChannels = 2; w.nSamplesPerSec = 44100; w.wBitsPerSample = 16;
    w.nBlockAlign = 4; w.nAvgBytesPerSec = 176400; w.cbSize = 0;
    if (waveOutOpen(&wo, WAVE_MAPPER, &w, (DWORD_PTR)wake, 0, CALLBACK_EVENT)) { wo = NULL; return MCIERR_HARDWARE; }
    cur_track = job.track; stop_req = 0; mode = MCI_MODE_PLAY;
    if (!(thread = CreateThread(NULL, 0, player, NULL, 0, &id))) { stop(); return MCIERR_OUT_OF_MEMORY; }
    SetThreadPriority(thread, THREAD_PRIORITY_ABOVE_NORMAL);
    return 0;
}
static DWORD status(DWORD fl, MCI_STATUS_PARMS *p)
{
    DWORD t, n;
    if (!(fl & MCI_STATUS_ITEM)) return MCIERR_MISSING_PARAMETER;
    switch (p->dwItem) {
    case MCI_STATUS_MEDIA_PRESENT: case MCI_STATUS_READY: p->dwReturn = TRUE; return 0;
    case MCI_STATUS_NUMBER_OF_TRACKS: p->dwReturn = LAST; return 0;
    case MCI_STATUS_CURRENT_TRACK: p->dwReturn = cur_track; return 0;
    case MCI_STATUS_MODE: p->dwReturn = mode; return 0;
    case MCI_STATUS_TIME_FORMAT: p->dwReturn = timefmt; return 0;
    case MCI_STATUS_LENGTH:
        if (fl & MCI_TRACK) n = frames(p->dwTrack);
        else for (n = 0, t = 2; t <= LAST; t++) n += frames(t);
        p->dwReturn = msf(n); return 0;
    case MCI_STATUS_POSITION: p->dwReturn = cur_track; return 0;
    }
    return MCIERR_UNSUPPORTED_FUNCTION;
}
MCIERROR WINAPI cdSendCommandA(MCIDEVICEID id, UINT msg, DWORD_PTR fl, DWORD_PTR parm)
{
    DWORD r = 0;
    if (msg == MCI_SYSINFO && LOWORD(((MCI_SYSINFO_PARMSA *)parm)->wDeviceType) == MCI_DEVTYPE_CD_AUDIO) {
        MCI_SYSINFO_PARMSA *q = (void *)parm;
        if (fl & MCI_SYSINFO_QUANTITY) *(DWORD *)q->lpstrReturn = 1;    /* one drive ... */
        else lstrcpynA(q->lpstrReturn, "cdaudio", q->dwRetSize);        /* ... called cdaudio */
        return 0;
    }
    if (msg == MCI_OPEN && (fl & MCI_OPEN_TYPE) && (fl & MCI_OPEN_TYPE_ID) &&
        LOWORD(((MCI_OPEN_PARMSA *)parm)->lpstrDeviceType) == MCI_DEVTYPE_CD_AUDIO) {
        ((MCI_OPEN_PARMSA *)parm)->wDeviceID = CDID;
        return 0;
    }
    if (id != CDID) return mciSendCommandA(id, msg, fl, parm);
    EnterCriticalSection(&cs);
    switch (msg) {
    case MCI_PLAY:   r = play(fl, (void *)parm); break;
    case MCI_STOP: case MCI_CLOSE: stop(); break;
    case MCI_PAUSE:  if (mode == MCI_MODE_PLAY) { waveOutPause(wo); mode = MCI_MODE_PAUSE; } break;
    case MCI_RESUME: if (mode == MCI_MODE_PAUSE) { waveOutRestart(wo); mode = MCI_MODE_PLAY; } break;
    case MCI_SET:    if (fl & MCI_SET_TIME_FORMAT) timefmt = ((MCI_SET_PARMS *)parm)->dwTimeFormat; break;
    case MCI_STATUS: r = status(fl, (void *)parm); break;
    default: r = MCIERR_UNSUPPORTED_FUNCTION;
    }
    LeaveCriticalSection(&cs);
    return r;
}
/* Test only: if SPEED.TXT (a digit 1-9) lies next to the game, its GetTickCount and timeGetTime run that many times faster; read again every
 * 0.2 s, so a test script can go fast between events and slow while something is shown. */
static volatile LONG factor = 1;
static DWORD real0, virt0, look;
static void discover_all(void);
static int read_speed(void)
{
    char p[MAX_PATH + 32], b[2] = {0}, c; DWORD n = 0; HANDLE f;
    wsprintfA(p, "%s\\SPEED.TXT", dir);
    f = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    ReadFile(f, b, 2, &n, NULL); CloseHandle(f); c = b[0];
    if (b[1] == 'A') discover_all();
    return n && c >= '1' && c <= '9' ? c - '0' : 1;
}
/* Test only: SPEED.TXT "NA" (A behind the digit) = every entry of the encyclopedia is discovered (objects of 0xa8 bytes at 0x565cc8) */
static void discover_all(void)
{
    BYTE *o; const char *n = "Francisco de Erantzo"; int i;
    for (o = (BYTE *)0x565cc8; o < (BYTE *)0x570ff0; o += 0xa8) {
        o[0x16] |= 4;
        if (o[0x18 + 0x60]) continue;
        for (i = 0; i <= 20; i++) o[0x18 + 0x60 + i] = n[i];
        *(DWORD *)(o + 0x18 + 0x60 + 0x28) = 1492; *(DWORD *)(o + 0x18 + 0x60 + 0x2c) = 10;
    }
}
/* Test only: CALL.TXT next to the game (looked for with SPEED.TXT), hex numbers: a line "ADDR ECX ARG .." calls the game's function,
 * "= ADDR VALUE" pokes 4 bytes, "- ADDR VALUE" 1 byte, "? ADDR COUNT" writes COUNT bytes to DUMP.BIN (see dump/mem.py). Deleted first; results go to CALLED.TXT. */
static DWORD main_tid;
static DWORD call_any(DWORD fn, DWORD ecx, DWORD *a, int n)
{
    DWORD r;
    __asm__ volatile("pushl %%ebx; pushl %%esi; pushl %%edi; pushl %%ebp; movl %%esp, %%ebp; jmp 2f; 1: pushl (%%edx,%%edi,4); 2: decl %%edi; jns 1b;"
        "call *%%eax; movl %%ebp, %%esp; popl %%ebp; popl %%edi; popl %%esi; popl %%ebx" : "=a"(r), "+c"(ecx), "+d"(a), "+D"(n) : "a"(fn) : "memory", "cc");
    return r;
}
static void call_file(void)
{
    static int busy; char p[MAX_PATH + 32], b[1024], o[MAX_PATH + 32]; DWORD n = 0, v[16], r; HANDLE f; int i, k, kind; char *s = b;
    if (busy || GetCurrentThreadId() != main_tid) return;
    wsprintfA(p, "%s\\CALL.TXT", dir);
    f = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    ReadFile(f, b, sizeof b - 1, &n, NULL); CloseHandle(f); b[n] = 0; DeleteFileA(p); busy = 1;
    while (*s) {
        for (kind = k = 0; *s && *s != '\n'; ) {
            if (*s == '=' || *s == '-' || *s == '?') { kind = *s++; continue; }
            if (*s <= ' ') { s++; continue; }
            for (r = 0; *s > ' '; s++) r = r * 16 + (*s <= '9' ? *s - '0' : (*s | 32) - 'a' + 10);
            if (k < 16) v[k++] = r;
        }
        if (*s) s++;
        if (k < 2) continue;
        if (kind == '=' || kind == '-') VirtualProtect((void *)v[0], 4, PAGE_EXECUTE_READWRITE, &n);   /* code can be changed too */
        if (kind == '=') { *(DWORD *)v[0] = v[1]; continue; }
        if (kind == '-') { *(BYTE *)v[0] = v[1]; continue; }
        if (kind == '?') {
            wsprintfA(p, "%s\\DUMP.TMP", dir); wsprintfA(o, "%s\\DUMP.BIN", dir);
            f = CreateFileA(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); WriteFile(f, (void *)v[0], v[1], &n, NULL); CloseHandle(f);
            MoveFileA(p, o); continue;
        }
        busy = 0; r = call_any(v[0], v[1], v + 2, k - 2); busy = 1;     /* a call may run a whole battle: further CALL.TXT files work meanwhile */
        wsprintfA(p, "%s\\CALLED.TXT", dir);
        f = CreateFileA(p, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL); SetFilePointer(f, 0, NULL, FILE_END);
        i = wsprintfA(o, "%x -> %x\r\n", v[0], r); WriteFile(f, o, i, &n, NULL); CloseHandle(f);
    }
    busy = 0;
}
static DWORD WINAPI fast_tick(void)
{
    DWORD t, v; int k, c = 0;
    EnterCriticalSection(&cs);
    t = GetTickCount(); v = virt0 + (t - real0) * factor;
    if (t - look > 200) { look = t; c = 1; k = read_speed(); real0 = t; virt0 = v; factor = k ? k : 1; }
    LeaveCriticalSection(&cs);
    if (c) call_file();
    return v;
}
static void hook(DWORD rva, const char *dll, const char *name, void *to)
{
    DWORD old, *p = (DWORD *)((char *)GetModuleHandleA(NULL) + rva);
    if (*p != (DWORD)GetProcAddress(GetModuleHandleA(dll), name)) return;
    VirtualProtect(p, 4, PAGE_READWRITE, &old); *p = (DWORD)to; VirtualProtect(p, 4, old, &old);
}
static void speed_init(void)                    /* CDS95.EXE imports no Sleep: its clocks are GetTickCount and timeGetTime */
{
    if (!read_speed()) return;
    real0 = virt0 = look = GetTickCount();
    hook(0x214498, "kernel32.dll", "GetTickCount", fast_tick); hook(0x214628, "winmm.dll", "timeGetTime", fast_tick);
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, void *x)
{
    int i, n = 0;
    if (why == DLL_PROCESS_ATTACH) {
        main_tid = GetCurrentThreadId(); InitializeCriticalSection(&cs); wake = CreateEventA(NULL, FALSE, FALSE, NULL);
        GetModuleFileNameA(h, dir, MAX_PATH);
        for (i = 0; dir[i]; i++) if (dir[i] == '\\') n = i;
        dir[n] = 0; SetCurrentDirectoryA(dir); speed_init();
    }
    return TRUE;
}
