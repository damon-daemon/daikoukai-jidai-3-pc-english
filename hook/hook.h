void note(const char *s, DWORD a, DWORD b);                                  /* main.c */
extern int ok, bad;
DWORD fnv(const BYTE *p, DWORD n);
void put(DWORD va, const void *b, DWORD len);
void poke(DWORD va, DWORD len, DWORD check, const void *b);
void branch(DWORD va, DWORD len, DWORD check, BYTE op, void *to);
void text_init(void);                                                        /* text.c */
void exe_patches(void);                                                      /* exepatch.c */
