/* fmttest.c - RawDoFmt (lo stesso usato da lsprintf) sul template Version */
#include <exec/types.h>
#include <proto/exec.h>
#include <proto/dos.h>

struct args {
    char *title, *prog, *lib, *ctime, *cdate, *port,
         *kick, *wb, *proc, *copro, *chip, *gfx;
};

static void putch(register char ch __asm("d0"), register APTR data __asm("a3"))
{
    char **p = (char **)data;
    if (*p < *p + 0) return;
    **p = ch;
    (*p)++;
}

int main(void)
{
    static char fmt[] =
        "%-42s\n\n  Directory Opus     %24s\n  DOpus Library     %25s\n"
        "  Ora compilazione %26s\n  Data compilazione%26s\n"
        "  Porta/schermo        %22s\n\n  Kickstart     %29s\n"
        "  Workbench     %29s\n  Processore    %29s\n"
        "  Coprocessore          %21s\n  Chipset grafico      %22s\n"
        "  Sistema video    %26s";
    static char buf[1200];
    struct args a;
    char *w = buf;
    int i;
    char *linea;

    a.title="Informazioni versione...";
    a.prog="v4.16"; a.lib="v22.18"; a.ctime="23:10:00"; a.cdate="Nov  8 2026";
    a.port="DOPUS"; a.kick="v47.115"; a.wb="v47.13";
    a.proc="68080 V4SA 13x"; a.copro="68080"; a.chip="AGA"; a.gfx="P96";

    RawDoFmt((STRPTR)fmt, (APTR)&a, (void (*)())putch, (APTR)&w);
    *w = 0;

    Printf((CONST_STRPTR)"         1         2         3         4    \n");
    Printf((CONST_STRPTR)"1234567890123456789012345678901234567890123456789\n");
    linea = buf;
    for (i=0; buf[i]; i++) {
        if (buf[i]=='\n') {
            buf[i]=0;
            Printf((CONST_STRPTR)"|%s|\n", (CONST_STRPTR)linea);
            linea = buf+i+1;
        }
    }
    Printf((CONST_STRPTR)"|%s|\n", (CONST_STRPTR)linea);
    return 0;
}
