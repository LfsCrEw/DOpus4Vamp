/* sagatone.c - PORT ADDITION: il tono SAGA senza MUI, senza finestre.
 * Separa IL CODICE dall'AMBIENTE: stessa routine (vampaudio.asm), stessi dati,
 * ma lanciato da shell. Se qui e' pulito e nel centro crepita, il difetto e'
 * l'ambiente (schermo/MUI), non la sequenza dei registri.
 *   RAM:sagatone [frequenza] [msecondi]
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

extern void aud_play_saga(void *buf, ULONG pairs, UWORD vol, UWORD per);
extern void aud_stop_saga(void);

#define RATE 44100

int main(void)
{
    WORD *buf;
    ULONG n, i, pairs;
    long ph = 0, inc;
    int freq = 1000, ms = 1000;

    {
        char *a = (char *)GetArgStr();
        if (a && a[0]) {
            static char tmp[64];
            char *sp;
            strncpy(tmp, a, 63); tmp[63] = 0;
            sp = strchr(tmp, ' ');
            if (sp) { *sp = 0; ms = atoi(sp + 1); }
            freq = atoi(tmp);
            if (freq < 50) freq = 1000;
            if (ms < 50) ms = 1000;
        }
    }

    n = (ULONG)((long)RATE * ms / 1000);
    if (!(buf = (WORD *)AllocMem(n * 2, MEMF_CHIP | MEMF_CLEAR))) {
        Printf((CONST_STRPTR)"niente memoria\n");
        return 20;
    }

    inc = ((long)freq * 65536L) / RATE;
    for (i = 0; i < n; i++) {
        long t, v, s16;
        ph = (ph + inc) & 0xFFFF;
        t = ph; if (t >= 32768) t = 65535 - t;
        v = t - 16384;
        s16 = v * 70 / 100;
        if (i < n / 20)            s16 = s16 * (long)i / (long)(n / 20);
        else if (i > n - n / 20)   s16 = s16 * (long)(n - i) / (long)(n / 20);
        buf[i] = (WORD)s16;
    }

    /* IL PEZZO CHE MANCAVA: il 68080 ha la cache dati, il DMA legge dalla RAM.
       Senza flush il DMA legge dati vecchi -> crepitio. */
    CacheClearE(buf, n * 2, CACRF_ClearD);

    pairs = (n * 2) / 4;
    Printf((CONST_STRPTR)"%ld Hz, %ld ms, %ld campioni, buf %08lx, coppie %ld\n",
           (long)freq, (long)ms, (long)n, (long)(ULONG)buf, (long)pairs);

    aud_play_saga(buf, pairs, 0x4040, 80);
    Delay((ms / 20) + 6);
    aud_stop_saga();

    FreeMem(buf, n * 2);
    Printf((CONST_STRPTR)"fine\n");
    return 0;
}
