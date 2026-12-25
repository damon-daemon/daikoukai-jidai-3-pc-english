/* English menus and dialogs. The EXE asks USER32 for its resources by name; the templates of build/rsrc.h (tools/rsrc.py, made
   from the EXE's own with the English in them) are given to the ...Indirect... functions instead. Unknown names go to the
   original function. */
#include <windows.h>
#include "hook.h"
typedef BYTE u8;
#include "rsrc.h"                            /* MENUS[], DIALOGS[]: name (or number), template */
#define FIND(table, name) find(&table[0].name, sizeof table / sizeof *table, name)

static const void *find(const char *const *e, int n, const char *name)
{
    for (; n--; e += 2) {                    /* {name, template} pairs */
        const char *a = *e, *b = name;
        if ((DWORD)a < 0x10000 || (DWORD)b < 0x10000) { if (a == b) return e[1]; continue; }
        while (*a && *a == (*b >= 'a' && *b <= 'z' ? *b - 32 : *b)) a++, b++;
        if (!*a && !*b) return e[1];
    }
    note("menu or dialog without English", (DWORD)name, 0);
    return NULL;
}
static INT_PTR WINAPI dialog_box(HINSTANCE inst, const char *name, HWND wnd, DLGPROC proc, LPARAM arg)
{
    const void *t = FIND(DIALOGS, name);
    return t ? DialogBoxIndirectParamA(inst, t, wnd, proc, arg) : DialogBoxParamA(inst, name, wnd, proc, arg);
}
static HWND WINAPI create_dialog(HINSTANCE inst, const char *name, HWND wnd, DLGPROC proc, LPARAM arg)
{
    const void *t = FIND(DIALOGS, name);
    return t ? CreateDialogIndirectParamA(inst, t, wnd, proc, arg) : CreateDialogParamA(inst, name, wnd, proc, arg);
}
static HMENU WINAPI load_menu(HINSTANCE inst, const char *name)
{
    const void *t = FIND(MENUS, name);
    return t ? LoadMenuIndirectA(t) : LoadMenuA(inst, name);
}
void rsrc_init(void)
{
    import(0x614588, "user32.dll", "DialogBoxParamA", dialog_box);
    import(0x61455c, "user32.dll", "CreateDialogParamA", create_dialog);
    import(0x61452c, "user32.dll", "LoadMenuA", load_menu);
}
