/* dmacwatch.c - PORT ADDITION: chi accende l'audio?
 * Campiona DMACONR ($DFF002) e INTREQR ($DFF01E) ogni 100 ms per N secondi e
 * scrive su file SOLO quando cambia qualcosa. Serve a vedere quali canali audio
 * usa un programma che suona (es. PLAY di DOpus).
 *   RAM:dmacwatch <file> <secondi>
 */
#include <exec/types.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DMACONR ((volatile UWORD *)0x00DFF002)
#define INTREQR ((volatile UWORD *)0x00DFF01E)

int main(int argc, char **argv)
{
    BPTR f;
    ULONG secs = 20, i, last = 0xFFFFFFFF;
    char *path = (char *)"RAM:dmacwatch.txt";
    char tb[120];

    (void)argc; (void)argv;
    {
        /* gli argomenti con questo crt0 non sono affidabili: si legge la riga */
        STRPTR al = (STRPTR)GetArgStr();
        if (al && al[0]) {
            static char buf[128];
            char *sp;
            strncpy(buf, (char *)al, sizeof(buf)-1); buf[sizeof(buf)-1]=0;
            sp = strchr(buf, ' ');
            if (sp) { *sp=0; path = buf; secs = (ULONG)atoi(sp+1); }
            else path = buf;
        }
    }

    if (!(f = Open((CONST_STRPTR)path, MODE_NEWFILE))) return 20;
    sprintf(tb, "== dmacwatch %ld s\n", (long)secs);
    Write(f, tb, strlen(tb));

    for (i = 0; i < secs * 10; i++) {
        UWORD dm = *DMACONR, ir = *INTREQR;
        ULONG now = ((ULONG)dm << 16) | ir;
        if (now != last) {
            sprintf(tb, "dmacon=%04lx (ch %ld%ld%ld%ld) intreq=%04lx\n",
                    (long)dm, (long)(dm & 1), (long)((dm >> 1) & 1),
                    (long)((dm >> 2) & 1), (long)((dm >> 3) & 1), (long)ir);
            Write(f, tb, strlen(tb));
            last = now;
        }
        Delay(5);            /* 100 ms */
    }
    Close(f);
    return 0;
}
