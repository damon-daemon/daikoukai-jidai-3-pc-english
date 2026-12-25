/* wvsprintfA / wsprintfA treat a precision of 0 as "none", so "%.0s" (tl/exestr.txt: take the argument, print nothing) would print it.
   Here it is taken out of the format together with its argument. All arguments of the game's formats are 4 bytes wide;
   a percent sign is never the second byte of a Japanese letter.
   Also: a number and its word agree ("1 year", "2 years"); "(s)" follows the last number. */
#include <windows.h>
#include <stdarg.h>
#include "hook.h"
/* length of a counted word in the plural at p (" years"), without its s; 0 = none */
static int plural(const char *p)
{
    static const char *const w[] = {" gold coins", " years", " months", " days", " ships", " barrels", " bonus points"};
    int i, n;
    for (i = 0; i < 7; i++) {
        for (n = 0; w[i][n] && w[i][n] == p[n]; n++) ;
        if (!w[i][n] && !((p[n] | 32) >= 'a' && (p[n] | 32) <= 'z')) return n - 1;
    }
    return 0;
}
static int WINAPI format_v(char *out, const char *f, va_list args)
{
    char g[1100]; DWORD v[24], *a = (DWORD *)args; const char *p, *q; int n = 0, k = 0, hit = 0, num = 0, i;
    for (p = f; *p; p++) if (p[0] == '%' && p[1] == '.' && p[2] == '0' && p[3] == 's') hit = 1;
        else if ((p[0] == 'd' && plural(p + 1)) || (p[0] == '(' && p[1] == 's' && p[2] == ')')) hit = 1;
    if (!hit) return wvsprintfA(out, f, args);
    for (p = f; *p; ) {
        if (n > 1060 || k > 22) return wvsprintfA(out, f, args);
        if (p[0] == '(' && p[1] == 's' && p[2] == ')') { p += 3; if (num != 1) g[n++] = 's'; continue; }
        if (*p != '%') { g[n++] = *p++; continue; }
        if (p[1] == '%') { g[n++] = *p++; g[n++] = *p++; continue; }
        if (p[1] == '.' && p[2] == '0' && p[3] == 's') { p += 4; a++; continue; }
        for (q = p + 1; *q && !((*q | 32) >= 'a' && (*q | 32) <= 'z' && *q != 'l' && *q != 'h'); q++) if (*q == '*') v[k++] = *a++;
        if (!*q || q - p > 30) return wvsprintfA(out, f, args);
        while (p <= q) g[n++] = *p++;
        if (*q == 'd') {
            num = *a;
            if (num == 1 && (i = plural(p))) { while (i--) g[n++] = *p++; p++; }
        }
        v[k++] = *a++;
    }
    g[n] = 0;
    return wvsprintfA(out, g, (va_list)v);
}
static int WINAPIV format(char *out, const char *f, ...)
{
    va_list a; int r;
    va_start(a, f); r = format_v(out, f, a); va_end(a);
    return r;
}
void format_init(void)
{
    import(0x614514, "user32.dll", "wvsprintfA", format_v);
    import(0x61450c, "user32.dll", "wsprintfA", format);
}
