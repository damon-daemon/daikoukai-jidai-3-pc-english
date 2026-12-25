void note(const char *s, DWORD a, DWORD b);                                  /* main.c */
extern int ok, bad;
DWORD fnv(const BYTE *p, DWORD n);
void put(DWORD va, const void *b, DWORD len);
void poke(DWORD va, DWORD len, DWORD check, const void *b);
void branch(DWORD va, DWORD len, DWORD check, BYTE op, void *to);
void text_init(void);                                                        /* text.c */
void exe_patches(void);                                                      /* exepatch.c */
void import(DWORD slot, const char *dll, const char *name, void *to);          /* main.c */
void rsrc_init(void);                                                        /* rsrc.c */
void entry_init(void);                                                       /* entry.c */
extern char dir[];                                                           /* game folder (main.c) */
void help_init(void);                                                        /* help.c */
void format_init(void);                                                      /* format.c */
