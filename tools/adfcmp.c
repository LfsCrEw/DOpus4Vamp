/* adfcmp.c - confronto di due immagini ADF, traccia per traccia
 *
 *   RAM:adfcmp <file1> <file2>
 *
 * Legge i due file in blocchi da 11264 byte (un cilindro: 2x11x512) e dice
 * per ogni blocco se e' uguale o meno, e al primo byte diverso i valori.
 * Serve come testimone indipendente dal "check" di DOpus.
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <proto/exec.h>
#include <proto/dos.h>

#define CIL  11264L

/* prende il prossimo argomento: salta spazi, gestisce le virgolette,
   e si ferma a fine riga (GetArgStr() mette un newline in coda!) */
static int next_arg(char **p, char *out, long max)
{
    char *q = *p;
    long n = 0;

    while (*q == ' ' || *q == '\t') q++;
    if (!*q || *q == '\n' || *q == '\r') { *p = q; *out = 0; return(0); }
    if (*q == '"') {
        q++;
        while (*q && *q != '"' && *q != '\n' && n < max - 1) out[n++] = *q++;
        if (*q == '"') q++;
    }
    else {
        while (*q && *q != ' ' && *q != '\t' && *q != '\n' && *q != '\r' && n < max - 1)
            out[n++] = *q++;
    }
    out[n] = 0;
    *p = q;
    return(1);
}

int main(void)
{
    char cmd[300], *p, arg1[200], arg2[200], *a, *b;
    BPTR f1, f2;
    APTR b1, b2;
    long n1, n2, track, tot = 0, difftr = 0;
    ULONG totdiff = 0;

    p = (char *)GetArgStr();
    if (!p) p = (char *)"";
    { long i = 0; while (*p && i < (long)sizeof(cmd) - 1) cmd[i++] = *p++; cmd[i] = 0; }
    p = cmd;
    if (!next_arg(&p, arg1, sizeof(arg1)) || !next_arg(&p, arg2, sizeof(arg2))) {
        Printf((CONST_STRPTR)"uso: adfcmp <file1> <file2>\n");
        return 5;
    }
    a = arg1; b = arg2;
    Printf((CONST_STRPTR)"[%s] contro [%s]\n", (CONST_STRPTR)a, (CONST_STRPTR)b);

    if (!(f1 = Open((CONST_STRPTR)a, MODE_OLDFILE))) { Printf((CONST_STRPTR)"non apro %s\n", (CONST_STRPTR)a); return 5; }
    if (!(f2 = Open((CONST_STRPTR)b, MODE_OLDFILE))) { Printf((CONST_STRPTR)"non apro %s\n", (CONST_STRPTR)b); Close(f1); return 5; }
    if (!(b1 = AllocMem(CIL, MEMF_PUBLIC)) || !(b2 = AllocMem(CIL, MEMF_PUBLIC))) return 5;

    for (track = 0; ; track++) {
        long i, first = -1;

        n1 = Read(f1, b1, CIL);
        n2 = Read(f2, b2, CIL);
        if (n1 <= 0 && n2 <= 0) break;

        if (n1 != n2) {
            Printf((CONST_STRPTR)"traccia %ld: lunghezze diverse (%ld / %ld)\n",
                   track, n1, n2);
            difftr++;
            tot += (n1 > n2) ? n1 : n2;
            continue;
        }
        for (i = 0; i < n1; i++)
            if (((UBYTE *)b1)[i] != ((UBYTE *)b2)[i]) {
                if (first < 0) first = i;
                totdiff++;
            }
        if (first >= 0) {
            Printf((CONST_STRPTR)"traccia %ld: DIVERSO dal byte %ld (A=%02lx B=%02lx)\n",
                   track, first,
                   (unsigned long)((UBYTE *)b1)[first], (unsigned long)((UBYTE *)b2)[first]);
            difftr++;
        }
        tot += n1;
    }

    Printf((CONST_STRPTR)"--- %ld byte confrontati, %ld tracce diverse, %ld byte diversi in totale\n",
           tot, difftr, (long)totdiff);
    FreeMem(b1, CIL);
    FreeMem(b2, CIL);
    Close(f1);
    Close(f2);
    return (difftr ? 10 : 0);
}
