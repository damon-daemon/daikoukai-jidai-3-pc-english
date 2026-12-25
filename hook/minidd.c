/* minidd.c: the part of DirectDraw 1 that CDS95.EXE uses, on plain memory and GDI, so that the game runs in a window on a desktop of any
 * colour depth. All surfaces are 8 bit; the primary is a DIB section in client coordinates, copied to the window after every Blt or palette change.
 * Methods the game does not call point to unused(), which says so and ends the program. */
#define COBJMACROS
#include <windows.h>
#include <ddraw.h>
#undef RtlMoveMemory
#undef RtlZeroMemory
__declspec(dllimport) void WINAPI RtlMoveMemory(void *, const void *, SIZE_T);
__declspec(dllimport) void WINAPI RtlZeroMemory(void *, SIZE_T);

typedef struct { const void *v; int w, h; BYTE *px; BOOL primary, keyed; DWORD key, caps; HBITMAP bmp; } Surf;
typedef struct { const void *v; } Obj;
static HWND wnd;
static HDC mem;
static Surf *front;
static PALETTEENTRY pal[256];

static void __stdcall unused(void)
{
    char s[64]; wsprintfA(s, "DirectDraw method not in minidd.c (caller %08x)", (DWORD)(DWORD_PTR)__builtin_return_address(0));
    MessageBoxA(NULL, s, "minidd", MB_OK); ExitProcess(3);
}
static void *zalloc(DWORD n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
static ULONG WINAPI one(void *t) { return 1; }

static void show(const RECT *r)
{
    HDC dc;
    if (!front || !wnd || !(dc = GetDC(wnd))) return;
    BitBlt(dc, r->left, r->top, r->right - r->left, r->bottom - r->top, mem, r->left, r->top, SRCCOPY);
    ReleaseDC(wnd, dc);
}
static void show_all(void) { RECT r; if (front) { SetRect(&r, 0, 0, front->w, front->h); show(&r); } }

/* ---- surface ---- */
static ULONG WINAPI s_release(IDirectDrawSurface *t)
{
    Surf *s = (Surf *)t;
    if (s->primary) { front = NULL; DeleteDC(mem); mem = NULL; DeleteObject(s->bmp); } else HeapFree(GetProcessHeap(), 0, s->px);
    HeapFree(GetProcessHeap(), 0, s); return 0;
}
static HRESULT WINAPI s_blt(IDirectDrawSurface *t, RECT *dr, IDirectDrawSurface *st, RECT *sr, DWORD fl, DDBLTFX *fx)
{
    Surf *d = (Surf *)t, *s = (Surf *)st; RECT a, b; POINT o = {0, 0}; int x, y, w, h, sw, sh, k = -1; DWORD key = 0; BOOL keyed;
    if (dr) a = *dr; else SetRect(&a, 0, 0, d->w, d->h);
    if (d->primary && dr) { ClientToScreen(wnd, &o); OffsetRect(&a, -o.x, -o.y); }
    w = a.right - a.left; h = a.bottom - a.top;
    if (w <= 0 || h <= 0) return DD_OK;
    if (fl & DDBLT_COLORFILL) { k = fx->dwFillColor & 255; s = NULL; }
    else if (!s) return DDERR_INVALIDPARAMS;
    if (s) { if (sr) b = *sr; else SetRect(&b, 0, 0, s->w, s->h); }
    else b = a;
    sw = b.right - b.left; sh = b.bottom - b.top;
    if (sw <= 0 || sh <= 0) return DD_OK;
    keyed = s && (fl & (DDBLT_KEYSRC | DDBLT_KEYSRCOVERRIDE));
    if (keyed) key = (fl & DDBLT_KEYSRCOVERRIDE) ? fx->ddckSrcColorkey.dwColorSpaceLowValue : s->key;
    for (y = 0; y < h; y++) {
        int dy = a.top + y, sy = b.top + (sh == h ? y : y * sh / h); BYTE *p, *q;
        if (dy < 0 || dy >= d->h || (s && (sy < 0 || sy >= s->h))) continue;
        p = d->px + dy * d->w; q = s ? s->px + sy * s->w : NULL;
        if (s && !keyed && sw == w && a.left >= 0 && a.right <= d->w && b.left >= 0 && b.right <= s->w) { RtlMoveMemory(p + a.left, q + b.left, w); continue; }
        for (x = 0; x < w; x++) {
            int dx = a.left + x, sx = b.left + (sw == w ? x : x * sw / w); BYTE c;
            if (dx < 0 || dx >= d->w || (s && (sx < 0 || sx >= s->w))) continue;
            c = s ? q[sx] : k;
            if (!keyed || c != key) p[dx] = c;
        }
    }
    if (d->primary) show(&a);
    return DD_OK;
}
static HRESULT WINAPI s_bltstatus(IDirectDrawSurface *t, DWORD fl) { return DD_OK; }
static HRESULT WINAPI s_ok(IDirectDrawSurface *t) { return DD_OK; }
static HRESULT WINAPI s_desc(IDirectDrawSurface *t, DDSURFACEDESC *e)
{
    Surf *s = (Surf *)t;
    RtlZeroMemory(e, sizeof *e); e->dwSize = sizeof *e;
    e->dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PITCH | DDSD_PIXELFORMAT | DDSD_LPSURFACE;
    e->dwHeight = s->h; e->dwWidth = s->w; e->lPitch = s->w; e->lpSurface = s->px; e->ddsCaps.dwCaps = s->caps;
    e->ddpfPixelFormat.dwSize = sizeof e->ddpfPixelFormat; e->ddpfPixelFormat.dwFlags = DDPF_RGB | DDPF_PALETTEINDEXED8; e->ddpfPixelFormat.dwRGBBitCount = 8;
    return DD_OK;
}
static HRESULT WINAPI s_lock(IDirectDrawSurface *t, RECT *r, DDSURFACEDESC *e, DWORD fl, HANDLE h)
{
    s_desc(t, e); if (r) e->lpSurface = (BYTE *)e->lpSurface + r->top * e->lPitch + r->left;
    return DD_OK;
}
static HRESULT WINAPI s_unlock(IDirectDrawSurface *t, void *p) { if (((Surf *)t)->primary) show_all(); return DD_OK; }
static HRESULT WINAPI s_key(IDirectDrawSurface *t, DWORD fl, DDCOLORKEY *k) { if (k) ((Surf *)t)->key = k->dwColorSpaceLowValue; return DD_OK; }
static HRESULT WINAPI s_clipper(IDirectDrawSurface *t, IDirectDrawClipper *c) { return DD_OK; }
static HRESULT WINAPI s_palette(IDirectDrawSurface *t, IDirectDrawPalette *p) { return DD_OK; }

/* ---- palette, clipper ---- */
static HRESULT WINAPI p_set(IDirectDrawPalette *t, DWORD fl, DWORD first, DWORD n, PALETTEENTRY *e)
{
    RGBQUAD q[256]; DWORD i;
    for (i = 0; i < n && first + i < 256; i++) pal[first + i] = e[i];
    for (i = 0; i < 256; i++) { q[i].rgbRed = pal[i].peRed; q[i].rgbGreen = pal[i].peGreen; q[i].rgbBlue = pal[i].peBlue; q[i].rgbReserved = 0; }
    if (front) { SetDIBColorTable(mem, 0, 256, q); show_all(); }
    return DD_OK;
}
static HRESULT WINAPI c_hwnd(IDirectDrawClipper *t, DWORD fl, HWND h) { wnd = h; return DD_OK; }

/* ---- DirectDraw ---- */
static IDirectDrawSurfaceVtbl sv; static IDirectDrawPaletteVtbl pv; static IDirectDrawClipperVtbl cv; static IDirectDrawVtbl dv;
static Obj o_pal = {&pv}, o_clip = {&cv}, o_dd = {&dv};
static HRESULT WINAPI d_clipper(IDirectDraw *t, DWORD fl, IDirectDrawClipper **o, IUnknown *u) { *o = (void *)&o_clip; return DD_OK; }
static HRESULT WINAPI d_palette(IDirectDraw *t, DWORD fl, PALETTEENTRY *e, IDirectDrawPalette **o, IUnknown *u)
{
    *o = (void *)&o_pal; return p_set(*o, 0, 0, 256, e);
}
static HRESULT WINAPI d_surface(IDirectDraw *t, DDSURFACEDESC *e, IDirectDrawSurface **o, IUnknown *u)
{
    Surf *s = zalloc(sizeof *s);
    s->v = &sv; s->caps = e->ddsCaps.dwCaps; s->primary = !!(s->caps & DDSCAPS_PRIMARYSURFACE);
    if (e->dwFlags & DDSD_CKSRCBLT) s->key = e->ddckCKSrcBlt.dwColorSpaceLowValue;
    if (s->primary) {
        BITMAPINFO *b = zalloc(sizeof(BITMAPINFOHEADER) + 1024); HDC dc = GetDC(NULL);
        s->w = (GetSystemMetrics(SM_CXSCREEN) + 3) & ~3; s->h = GetSystemMetrics(SM_CYSCREEN);
        b->bmiHeader.biSize = sizeof b->bmiHeader; b->bmiHeader.biWidth = s->w; b->bmiHeader.biHeight = -s->h; b->bmiHeader.biPlanes = 1; b->bmiHeader.biBitCount = 8;
        s->bmp = CreateDIBSection(dc, b, DIB_RGB_COLORS, (void **)&s->px, NULL, 0);
        mem = CreateCompatibleDC(dc); SelectObject(mem, s->bmp); ReleaseDC(NULL, dc); HeapFree(GetProcessHeap(), 0, b); front = s;
    } else {
        s->w = e->dwWidth; s->h = e->dwHeight; s->px = zalloc(s->w * s->h + 16);
    }
    *o = (void *)s; return DD_OK;
}
static HRESULT WINAPI d_caps(IDirectDraw *t, DDCAPS *a, DDCAPS *b) { return DD_OK; }       /* the sizes are set by the caller, the rest stays 0 = no hardware */
static HRESULT WINAPI d_coop(IDirectDraw *t, HWND h, DWORD fl)
{
    if (h) wnd = h;
    if (h && (fl & DDSCL_EXCLUSIVE) && (!IsWindowVisible(h) || GetActiveWindow() != h)) { ShowWindow(h, SW_SHOW); SetForegroundWindow(h); }  /* the game wants its WM_ACTIVATE before the palette */
    return DD_OK;
}
HRESULT WINAPI mini_create(GUID *g, IDirectDraw **o, IUnknown *u)
{
    void **p; int i;
#define FILL(t) for (p = (void **)&t, i = 0; i < sizeof t / 4; i++) p[i] = unused
    FILL(sv); FILL(pv); FILL(cv); FILL(dv);
    sv.AddRef = (void *)one; sv.Release = s_release; sv.Blt = s_blt; sv.GetBltStatus = s_bltstatus; sv.IsLost = s_ok; sv.Restore = s_ok; sv.Lock = s_lock;
    sv.Unlock = s_unlock; sv.GetSurfaceDesc = s_desc; sv.SetColorKey = s_key; sv.SetClipper = s_clipper; sv.SetPalette = s_palette;
    pv.AddRef = pv.Release = (void *)one; cv.AddRef = cv.Release = (void *)one; dv.AddRef = dv.Release = (void *)one;
    pv.SetEntries = p_set; cv.SetHWnd = c_hwnd;
    dv.CreateClipper = d_clipper; dv.CreatePalette = d_palette; dv.CreateSurface = d_surface; dv.GetCaps = d_caps; dv.SetCooperativeLevel = d_coop;
    *o = (void *)&o_dd; return DD_OK;
}
