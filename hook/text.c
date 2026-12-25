/* Event text and message boxes.

   Event scripts (*.CDS): the interpreter 0x417000 gives messages (opcode 0) and questions (0x0b) to 0x41b1d0(flags, text, &out), hints
   (0x20) and a few rarer texts to 0x41b0a0(text, buf); both return the byte behind the text. We hand them the English found by the hash of the Japanese
   text and return the end of the Japanese one (choice menus, 0x10 and 0x18: every answer by itself, at 0x4268a0), so the script files stay as they are. build/events.h: tools/events.py.

   Message box: constructor 0x431480(this, text, ..), 640x480 screen, at most 60 half-width cells a line; it breaks only between
   two-byte characters. We break lines at words before it and give it the real width. Letters inside these boxes are proportional
   (build/font.h), everywhere else 8 px wide as in the original, so that lists keep their columns. */
#include <windows.h>
#include "hook.h"
typedef BYTE u8;
#include "font.h"                            /* FONT[256][16], HAVE[256], ADV[256] */
struct event { DWORD hash; const char *en; };
#include "events.h"                          /* EVENTS[], NEVENTS, sorted by hash */
#define CELLS 60

static int lead(BYTE c) { return (c >= 0x81 && c <= 0x9f) || (c >= 0xe0 && c <= 0xfc); }
static int len(const char *s) { int n = 0; while (s[n]) n++; return n; }

static int latin(const char *p)
{
    for (; *p; p += lead(*p) && p[1] ? 2 : 1) if ((*p | 32) >= 'a' && (*p | 32) <= 'z') return 1;
    return 0;
}

static const char *english(const char *jp)
{
    DWORD h = fnv((const BYTE *)jp, len(jp)); int a = 0, b = NEVENTS - 1, m;
    while (a <= b) {
        m = (a + b) / 2;
        if (EVENTS[m].hash == h) return EVENTS[m].en;
        if (EVENTS[m].hash < h) a = m + 1; else b = m - 1;
    }
    note("event text without English", h, (DWORD)jp);
    return jp;
}
static const char *__cdecl event_text(DWORD flags, const char *jp, int *out)
{
    ((const char *(__cdecl *)(DWORD, const char *, int *))0x41b1d0)(flags, english(jp), out);
    return jp + len(jp) + 1;
}
static const char *__cdecl event_hint(const char *jp, char *buf)
{
    ((const char *(__cdecl *)(const char *, char *))0x41b0a0)(english(jp), buf);
    return jp + len(jp) + 1;
}

static int __cdecl event_menu(const char **item, int a, int b, int c, int d)       /* answers, split at "／" by the interpreter */
{
    int i;
    for (i = 0; item[i]; i++) item[i] = english(item[i]);
    return ((int (__cdecl *)(const char **, int, int, int, int))0x4268a0)(item, a, b, c, d);
}

/* ---- proportional letters inside message boxes ---- */
int prop;                                    /* > 0 while a box draws its text */
static int bold(void) { return *(DWORD *)0x565124 == 1; }
static int adv(BYTE c) { return HAVE[c] ? ADV[c] : 8; }
static void __cdecl glyph(int ch, BYTE *buf)
{
    int y;
    if (prop && HAVE[ch & 255]) for (y = 0; y < 16; y++) buf[y] = FONT[ch & 255][y] >> bold();   /* bold: row |= row << 1 */
    else ((void (__cdecl *)(int, BYTE *))0x4b4520)(ch, buf);
}
int __cdecl advance(int ch) { return prop && HAVE[ch & 255] ? ADV[ch & 255] + bold() : 8; }

static int px(const char *s, int n)          /* width of n bytes, colour codes (ESC C / B / M and digits) not counted */
{
    int i, w = 0;
    for (i = 0; i < n; i++)
        if (s[i] == 27) i += s[i + 1] == 'M' ? 4 : 2;
        else if (lead(s[i]) && i + 1 < n) w += 16, i++;
        else if ((BYTE)s[i] >= ' ') w += adv(s[i]) + (HAVE[(BYTE)s[i]] ? bold() : 0);
    return w;
}
static int ours, widest;                     /* the box now under construction: broken by us?, its longest line in px */
const char *__cdecl box_text(const char *s)
{
    static char out[2040], in[2040]; int o = 0, x = 0, n, sp, w, i, k; const char *p; BYTE lim[2];
    ours = latin(s);
    lim[0] = ours ? 0x7f : 0x3c; lim[1] = ours ? 0x7f : 0x3a;        /* the game's own line limits (bytes) */
    *(BYTE *)0x431545 = lim[0]; *(BYTE *)0x431595 = lim[1];
    if (!ours) return s;
    for (i = 0, p = s; *p && i < (int)sizeof in - 3;)                /* "Rocco：Hey": a speaker without portrait -> ": " */
        if (*p == '\x81' && p[1] == '\x46') in[i++] = ':', in[i++] = ' ', p += 2;
        else { if (lead(*p) && p[1]) in[i++] = *p++; in[i++] = *p++; }
    in[i] = 0; s = in;
    for (widest = 0; *s && o < (int)sizeof out - 8;) {
        for (sp = 0; *s == ' '; s++) sp++;
        if (*s == '\n') { out[o++] = *s++; x = 0; continue; }
        for (n = 0; s[n] && s[n] != ' ' && s[n] != '\n';) n += lead(s[n]) && s[n + 1] ? 2 : 1;
        if (!n) break;
        w = px(s, n);
        if (x && x + sp * adv(' ') + w > CELLS * 8) out[o++] = '\n', x = 0;
        else for (; sp && o < (int)sizeof out - 8; sp--) out[o++] = ' ', x += adv(' ');
        for (i = 0; i < n && o < (int)sizeof out - 8; i += k) {      /* a word wider than the box breaks anywhere */
            int c;
            k = s[i] == 27 ? (s[i + 1] == 'M' ? 5 : 3) : lead(s[i]) && i + 1 < n ? 2 : 1;
            if (i + k > n) k = n - i;
            c = px(s + i, k);
            if (x && x + c > CELLS * 8) out[o++] = '\n', x = 0;
            for (c = 0; c < k; c++) out[o++] = s[i + c];
            x += px(s + i, k);
            if (x > widest) widest = x;
        }
        s += n;
    }
    out[o] = 0;
    return out;
}
int __cdecl box_cells(int bytes) { int c = (widest + 7) / 8; return !ours ? bytes : c < 30 ? 30 : c; }
static int __cdecl box_len(const char *s) { return (px(s, len(s)) + 7) / 8; }      /* strlen for centring a single line */

/* ---- text widget 0x427020 (encyclopedia pages, items, books, chronicle) ----
   The original breaks between any two bytes. Ours: at words, proportional letters; same struct, same return value (where the text
   stopped). Text without a Latin letter goes to the original. */
struct field { int left, top, w, h, rule, dx, dy, cw, ch, x, y, right, bottom; };
const char *__attribute__((thiscall)) field_old(struct field *, const char *);
static void __attribute__((thiscall)) (*const putch)(void *, int) = (void *)0x4b7edd;
static void newline(struct field *f) { f->x = f->left; f->y += f->ch + f->dy; }
static const char *__attribute__((thiscall)) field_text(struct field *f, const char *s)
{
    const char *start = s; int n, k, i, w, sp;
    if (!s || !latin(s) || f->cw != 8 || f->w < 8 || f->h < f->ch) return field_old(f, s);
    ((void (__cdecl *)(void))0x440b90)();                             /* hide / show the mouse pointer */
    prop++;
    while (*s) {
        if (*s == '\n') { newline(f); s++; continue; }
        for (sp = 0; s[sp] == ' '; ) sp++;
        for (n = sp; s[n] && s[n] != ' ' && s[n] != '\n'; ) {          /* a two-byte character is a word by itself */
            if (lead(s[n]) && s[n + 1]) { if (n == sp) n += 2; break; }
            n++;
        }
        w = px(s, n);
        if (f->x > f->left && f->x + w > f->right && n > sp) { newline(f); s += sp; n -= sp; }
        if (f->y < f->top || f->y >= f->bottom) break;      /* the last line may hang over, as in the original */
        for (i = 0; i < n; i += k) {
            k = s[i] == 27 ? (s[i + 1] == 'M' ? 5 : 3) : lead(s[i]) && i + 1 < n ? 2 : 1;
            if (i + k > n) k = n - i;
            w = px(s + i, k);
            if (f->x > f->left && f->x + w > f->right) {
                newline(f);
                if (f->y >= f->bottom) break;
            }
            *(int *)0x565128 = *(int *)0x612d80 = f->x; *(int *)0x612d84 = f->y;
            for (sp = 0; sp < k; sp++) putch((void *)0x612da0, (BYTE)s[i + sp]);
            f->x += w + (w ? f->dx : 0);
        }
        s += i;
        if (i < n) break;
    }
    prop--;
    ((void (__cdecl *)(void))0x440bb0)();
    if (*s) note("text does not fit its field: hash, width << 16 | height", fnv((const BYTE *)start, len(start)), f->w << 16 | f->h);
    return s;
}
__asm__(".globl _field_old\n_field_old:\n    subl $4, %esp\n    pushl %ebx\n    pushl %esi\n    pushl %edi\n    pushl $0x427026\n    ret\n");

void box_new(void); void box_size(void); void box_draw(void); void step(void);
__asm__(
    /* start of 0x431480 (this in ecx, text = first argument); goes on behind its first instruction */
    ".globl _box_new\n_box_new:\n"
    "    pushl %ecx\n    pushl 8(%esp)\n    call _box_text\n    addl $4, %esp\n    popl %ecx\n    movl %eax, 4(%esp)\n"
    "    movl %fs:0, %eax\n    pushl $0x431486\n    ret\n"
    /* 0x43168c: ebp-0x20 = longest line in bytes -> cells; then what stood there */
    ".globl _box_size\n_box_size:\n"
    "    pushl -0x20(%ebp)\n    call _box_cells\n    addl $4, %esp\n    movl %eax, -0x20(%ebp)\n"
    "    movl -0x10(%ebp), %ecx\n    movl -0x1c(%ebp), %eax\n    ret\n"
    /* instead of puts 0x4b8050(this in ecx, text, count) */
    ".globl _box_draw\n_box_draw:\n"
    "    incl _prop\n    pushl 8(%esp)\n    pushl 8(%esp)\n    movl $0x4b8050, %eax\n    call *%eax\n    decl _prop\n    ret $8\n"
    /* 0x4b8014 in putc: x += width of the character at ebp+8 */
    ".globl _step\n_step:\n"
    "    pushl 8(%ebp)\n    call _advance\n    addl $4, %esp\n    addl %eax, 0x612d80\n    ret\n");

/* printf 0x4b80bd(window, format, ..) with proportional letters (four arguments at most) */
static void __cdecl prop_print(void *t, const char *f, int a, int b, int c, int d)
{
    prop++;
    ((void (__cdecl *)(void *, const char *, int, int, int, int))0x4b80bd)(t, f, a, b, c, d);
    prop--;
}

/* trade window, first column "%18s" ("Port: Goods" in the game's static buffer): a longer one gets a shorter port name, "Constan.: Olive Oil" */
static char *__attribute__((thiscall)) row_item(void *goods, int port)
{
    char *s = ((char *__attribute__((thiscall)) (*)(void *, int))0x49d8e0)(goods, port);
    int n = 0, c = -1, k, i;
    for (; s[n]; n++) if (c < 0 && s[n] == ':') c = n;
    if (n <= 18 || c < 0) return s;
    k = 18 - (n - c) - 1;                                     /* letters of the port that stay */
    if (k < 2) k = 2;
    if (s[k - 1] == ' ') k--;
    s[k] = '.';
    for (i = 0; c + i <= n; i++) s[k + 1 + i] = s[c + i];
    return s;
}

/* duel: the black boxes under the picture hold 8 letters; the menu keeps the full names (table 0x5564b0) */
static const char *const duel_moves[6] = {"High Atk", "Mid Atk", "Low Atk", "High Fin", "Mid Fin", "Low Fin"};

void text_init(void)
{
    DWORD old, moves = (DWORD)duel_moves;
    poke(0x4a28af, 4, fnv((const BYTE *)"\xb0\x64\x55\x00", 4), &moves);
    poke(0x4a3509, 4, fnv((const BYTE *)"\xb0\x64\x55\x00", 4), &moves);
    VirtualProtect((void *)0x431545, 0x51, PAGE_EXECUTE_READWRITE, &old);          /* box_text() changes two limits there */
    branch(0x417326, 5, 0x2fd51b18, 0xe8, event_text);
    branch(0x417997, 5, 0xd806c36b, 0xe8, event_text);
    branch(0x417dad, 5, 0x97e90abb, 0xe8, event_menu);
    branch(0x417ff4, 5, 0x6aa9aae8, 0xe8, event_menu);
    branch(0x4187b3, 5, 0xb06cbe77, 0xe8, event_hint);
    branch(0x418667, 5, 0x443f5eb1, 0xe8, event_hint);
    branch(0x4186cb, 5, 0x8ff046e4, 0xe8, event_hint);
    branch(0x418e2d, 5, 0x5eeb0053, 0xe8, event_hint);
    branch(0x431480, 6, 0x3b7449f6, 0xe9, box_new);
    branch(0x43168c, 6, 0xe4fd437d, 0xe8, box_size);
    branch(0x431ca3, 5, 0x30429471, 0xe8, box_len);
    branch(0x431cd8, 5, 0x8f6453dd, 0xe8, box_draw);
    branch(0x431d09, 5, 0x7d38e76c, 0xe8, box_draw);
    branch(0x49fc77, 5, 0xaba98267, 0xe8, box_draw);                                  /* encyclopedia: "Found by" */
    /* create a character: "First", "Last", "Age", "Born", "Blood", zodiac sign */
    branch(0x438c20, 5, 0x3eab6c9f, 0xe8, box_draw);
    branch(0x438c51, 5, 0xc00a7b23, 0xe8, box_draw);
    branch(0x438c82, 5, 0x77a5424c, 0xe8, box_draw);
    branch(0x438cb3, 5, 0xe042dd35, 0xe8, box_draw);
    branch(0x438d4a, 5, 0x9a3c0f64, 0xe8, box_draw);
    branch(0x438db3, 5, 0x79a74eb8, 0xe8, prop_print);
    poke(0x551578, 8, 0xbc3fe6ae, "%s (%s)");                                       /* hint title: "Mask of Agamemnon (Treasures)" */
    branch(0x41e655, 5, 0xe15f1084, 0xe8, row_item);
    branch(0x427020, 6, 0x18b2dab0, 0xe9, field_text);
    branch(0x4b7e8d, 5, 0x06c92995, 0xe8, glyph);
    branch(0x4b8014, 7, 0xaa8de315, 0xe8, step);
}
