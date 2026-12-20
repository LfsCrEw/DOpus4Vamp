/* archive_stub.c - supporto archivi disattivato (archive.c richiede l'API
   completa di xadmaster.library, che non abbiamo nella toolchain). */
#include "dopus.h"

int readarchive(struct DirectoryWindow *dir, int win) { return 0; }
void freearchive(struct DirectoryWindow *dir) { }
BOOL unarcfiledir(const struct DirectoryWindow *dir, const char *path,
                  char *namebuf, const char *file) { return FALSE; }
