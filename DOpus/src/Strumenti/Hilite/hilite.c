/*

Hilite - syntax colouring for source text, as ANSI escape sequences (for Directory Opus' ANSI viewer, or any ANSI-capable pager).

    Hilite FROM/A [TO] [LANG]       TO default: STDOUT;  LANG = C, ASM, SCRIPT, PYTHON, MD, HTML, JS (default: guessed from the extension / first line)

Colours: comments green, strings yellow, keywords cyan, numbers magenta, preprocessor / directives blue, labels and headings bold.
Line oriented with a little state (block comments, HTML comments, code fences).  The language is chosen from the file name extension
(.c .h .cpp -> C; .js -> JS; .asm .s .i .a .mac -> ASM; .py -> PYTHON; .md -> MD; .html .htm .xml -> HTML; .rexx .sh .script .bat, no extension, or a first line
starting with #! or ; -> SCRIPT).  Not a parser: good enough to read source comfortably.

*/

#include <dos/dos.h>
#include <dos/rdargs.h>
#include <proto/dos.h>
#include <stdio.h>
#include <stdlib.h>
#include "hilitecore.h"

/* PORT 1.1.1 (30/11/26): da DOpus 4.20 (GPL), compilato per DOpus4 Vampire */
static const char ver_hilite[] __attribute__((used)) = "$VER: Hilite 1.1.2 (20.12.2026) DOpus4 Vampire";

/*
 * Read a text file and write it with ANSI colour escape sequences (to the console or a file), for the viewer's
 * AnsiRead mode.
 */
int main(void)
{
    static const char tmpl[] = "FROM/A,TO,LANG/K";
    LONG args[3] = { 0, 0, 0 };
    struct RDArgs *rda;
    BPTR fh;
    long size, n;
    char *buf, *res = NULL;
    FILE *f = stdout;
    int lang = 0;

    if (!(rda = ReadArgs((STRPTR)tmpl, args, NULL))) {
        puts("usage: Hilite FROM/A [TO] [LANG C|ASM|SCRIPT|REXX|PYTHON|MD|HTML|JS]");
        return 10;
    }
    if (!(fh = Open((STRPTR)args[0], MODE_OLDFILE))) {
        printf("Hilite: cannot open %s\n", (char *)args[0]);
        return 10;
    }
    Seek(fh, 0, OFFSET_END);
    size = Seek(fh, 0, OFFSET_BEGINNING);
    if (!(buf = (char *)AllocVec(size + 2, MEMF_ANY))) {
        Close(fh);
        puts("Hilite: out of memory");
        return 10;
    }
    if (Read(fh, buf, size) != size) {
        Close(fh);
        FreeVec(buf);
        puts("Hilite: read error");
        return 10;
    }
    Close(fh);
    buf[size] = 0;
    if (args[2]) {
        const char *l = (const char *)args[2];
        lang = !stricmp(l, "C")        ? L_C
               : !stricmp(l, "ASM")    ? L_ASM
               : !stricmp(l, "SCRIPT") ? L_SCRIPT
               : !stricmp(l, "REXX")   ? L_REXX
               : !stricmp(l, "PYTHON") ? L_PY
               : !stricmp(l, "MD")     ? L_MD
               : !stricmp(l, "HTML")   ? L_HTML
               : !stricmp(l, "JS")     ? L_JS
                                       : 0;
    }
    if (!lang) lang = hilite_guess((char *)args[0], buf, 0);
    if (args[1] && !(f = fopen((char *)args[1], "w"))) {
        printf("Hilite: cannot create %s\n", (char *)args[1]);
        FreeVec(buf);
        return 10;
    }
    if ((n = hilite_run(buf, size, lang, &res)) < 0) {
        puts("Hilite: out of memory");
        return 10;
    }
    if (n) fwrite(res, 1, n, f);
    if (f != stdout) fclose(f);
    if (res) FreeVec(res);
    FreeVec(buf);
    FreeArgs(rda);
    return 0;
}
