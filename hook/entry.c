/* Text entry window (names): one page of half-width letters instead of kana / kanji / full-width letters, and typing on the keyboard.

   The game's window (constructor + loop 0x493c40, called at 0x47c855) shows 19 x 12 cells of 16 px and writes the cell's two bytes
   into its buffer. We leave the drawing to it: the page's rows are "A B C ", so a cell is the letter and a blank (tl/exestr.txt,
   554184 .. 554234). Clicks, right clicks and keys are handled here; OK / Cancel stay the game's. */
#include <windows.h>
#include "hook.h"
struct entry {
    BYTE a[0x54]; int left, top; BYTE b[0x98 - 0x5c]; int done, result, scroll;
    WORD cell[12][19];                       /* +a4: first byte << 8 | second byte */
    int page, d, e, kanji, max, len; char *buf; int cur;                                /* +26c .. +288; max and cur in bytes */
};
struct event { int type, code, time, x, y; };      /* type 1 click, 2 right click, 3 key (code = character) */
typedef char check[sizeof(struct entry) == 0x28c ? 1 : -1];
#define REDRAW 7
#define SPACE_ROW 8

void __attribute__((thiscall)) entry_old(struct entry *, struct event *);
static void finish(struct entry *w, int result) { w->result = result; w->done = 1; }
static void insert(struct entry *w, int c)
{
    int i;
    if (w->len >= w->max || w->cur > w->len) return;
    for (i = w->len++; i > w->cur; i--) w->buf[i] = w->buf[i - 1];
    w->buf[w->cur++] = c; w->buf[w->len] = 0;
}
static void delete(struct entry *w)
{
    int i;
    if (w->cur <= 0) return;
    for (i = --w->cur; i < w->len; i++) w->buf[i] = w->buf[i + 1];
    w->len--;
}
/* no % \ / " and the like: names go through printf, scripts and lists */
static int allowed(int c)
{
    const char *p = " -'.,&!?";
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) return 1;
    while (*p && *p != c) p++;
    return *p && c;
}
static void __attribute__((thiscall)) entry_event(struct entry *w, struct event *e)
{
    int x, y;
    if (e->type == 3) {
        x = e->code & 0xffff;
        if (x == 13) finish(w, 0);
        else if (x == 27) finish(w, 1);
        else if (x == 8) delete(w), finish(w, REDRAW);
        else if (x == 0x4b00 || x == 0x4d00) {                       /* cursor left / right */
            w->cur += x == 0x4d00 ? w->cur < w->len : -(w->cur > 0); finish(w, REDRAW);
        } else if (allowed(x)) insert(w, x), finish(w, REDRAW);
        return;
    }
    if (e->type == 2) return;                                        /* was: choose a page */
    if (e->type != 1 || e->code == 0 || e->code == 1) { entry_old(w, e); return; }
    if (e->code == 8) { delete(w); finish(w, REDRAW); return; }
    x = e->x - w->left - 16; y = e->y - w->top - 16;
    if (x < 0 || y < 0) { entry_old(w, e); return; }
    if (y < 16) {                                                    /* the text: put the cursor there */
        if (x < 44 * 8) { w->cur = x / 8 < w->len ? x / 8 : w->len; finish(w, REDRAW); return; }
    } else if (y >= 32 && y < 32 + 12 * 16 && x < 19 * 16) {
        y = (y - 32) / 16; x = w->cell[y][x / 16];
        if (x) { insert(w, y == SPACE_ROW ? ' ' : x >> 8); ((void (__cdecl *)(int))0x4949c0)(0); finish(w, REDRAW); }     /* 4949c0: until the button is up */
        return;
    }
    entry_old(w, e);
}
static int __attribute__((thiscall)) entry_key(struct entry *w, struct event *e) { return 1; }     /* yes, we take keys */
__asm__(".globl _entry_old\n_entry_old:\n    subl $0x20, %esp\n    pushl %ebx\n    pushl %esi\n    pushl $0x493725\n    ret\n");

void entry_init(void)
{
    branch(0x493720, 5, 0x8abb9dc3, 0xe9, entry_event);
    branch(0x493c30, 5, 0xd3a12da8, 0xe9, entry_key);
    poke(0x4941e0, 10, 0x221cb9f1, "\xc7\x86\x6c\x02\x00\x00\x04\x00\x00\x00");       /* first page: letters */
    poke(0x493d90, 5, 0x92eb26d7, "\x83\xc4\x04\x90\x90");           /* no buttons for the other pages: add esp, 4 for the call */
    poke(0x493dd1, 5, 0x80683c61, "\x83\xc4\x04\x90\x90");
    poke(0x493e14, 5, 0x7938ccc4, "\x83\xc4\x04\x90\x90");
    poke(0x493e57, 5, 0x8030dd5b, "\x83\xc4\x04\x90\x90");
}
