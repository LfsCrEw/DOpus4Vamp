/* ArneSonda.c - PORT 1.1.1 (29/11/26): sonda per lo streaming su Arne
 *
 * Domanda: un canale Arne in modo RIPETI accende il suo bit in INTREQ2R
 * ($DFF21E) quando prende in carico PTR/LEN (come Paula con INTREQ) ANCHE
 * con INTENA2 spento? Se si', DOpus puo' suonare i WAV a doppio buffer
 * senza installare un interrupt (i vettori di Arne non sono documentati).
 *
 * Prova: due blocchi da 1/4 di secondo, A = 440 Hz e B = 660 Hz. A ogni bit
 * visto si scrive il blocco successivo e si cancella il bit. Se funziona si
 * sente "tu-ti-tu-ti" regolare per 3 secondi e i tempi misurati sono ~250 ms.
 * Se non funziona si sente solo A ripetuto (440 Hz fisso).
 *
 * Uso: ArneSonda [canale 4..15] (senza: ENV:DOpusAudioCh, altrimenti 15)
 * Legge e scrive SOLO i registri del proprio canale (bit n-4). Non tocca
 * INTENA2. Alla fine ferma il canale e libera la memoria.
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <devices/timer.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/timer.h>
#include <stdio.h>
#include <stdlib.h>

static const char ver[] __attribute__((used)) = "$VER: ArneSonda 1.0 (29.11.2026)";

#define R16(a)   (*(volatile UWORD *)(a))
#define R32(a)   (*(volatile ULONG *)(a))
#define DMACON   0x00DFF096UL
#define DMACON2  0x00DFF296UL
#define DMACON2R 0x00DFF202UL
#define INTENA2R 0x00DFF21CUL
#define INTREQ2R 0x00DFF21EUL
#define INTREQ2  0x00DFF29CUL
#define CIAAPRA  0x00BFE001UL

#define RATE     22050UL
#define NBLK     5512UL          /* 1/4 s, numero pari */
#define MAXEV    64

struct Device *TimerBase;

static void attimo(void) { int k; for (k = 0; k < 50; k++) (void)*(volatile UBYTE *)CIAAPRA; }

static void onda(UBYTE *b, ULONG n, ULONG hz)
{
    ULONG i;
    for (i = 0; i < n; i++) {
        ULONG q = (i * hz * 4UL / RATE) % 4UL, p = (i * hz * 400UL / RATE) % 100UL;
        long s = (q == 0) ? (long)p : (q == 1) ? 100 - (long)p : (q == 2) ? -(long)p : (long)p - 100;
        b[i] = (UBYTE)(BYTE)(s * 80 / 100);
    }
}

int main(int argc, char **argv)
{
    struct timerequest tr;
    struct EClockVal e0, e;
    ULONG efreq, ev_ms[MAXEV], fine_ms;
    UBYTE *a = NULL, *b = NULL;
    int ch = 15, nev = 0, prossimo = 1, i, toccato = 0;
    UWORD bit, ie, iq0, dm0;
    volatile UBYTE *reg;
    char env[8];

    if (argc > 1) ch = atoi(argv[1]);
    else if (GetVar((CONST_STRPTR)"DOpusAudioCh", (STRPTR)env, sizeof(env), 0) > 0) ch = atoi(env);
    if (ch < 4 || ch > 15) ch = 15;
    if (((R16(0x00DFF3FCUL) >> 8) & 0xFF) == 0) { printf("Niente Vampire (card 0): esco.\n"); return 5; }

    if (OpenDevice((CONST_STRPTR)TIMERNAME, UNIT_ECLOCK, (struct IORequest *)&tr, 0)) {
        printf("timer.device non si apre\n"); return 10;
    }
    TimerBase = tr.tr_node.io_Device;
    a = AllocMem(NBLK, MEMF_PUBLIC | MEMF_CLEAR);
    b = AllocMem(NBLK, MEMF_PUBLIC | MEMF_CLEAR);
    if (!a || !b) { printf("memoria\n"); goto fine; }
    onda(a, NBLK, 440); onda(b, NBLK, 660);
    CacheClearE(a, NBLK, CACRF_ClearD); CacheClearE(b, NBLK, CACRF_ClearD);

    bit = (UWORD)(1U << (ch - 4));
    reg = (volatile UBYTE *)(0x00DFF400UL + (ULONG)ch * 0x10UL);
    ie = R16(INTENA2R); iq0 = R16(INTREQ2R); dm0 = R16(DMACON2R);
    printf("ArneSonda, canale %d (bit $%04x)\n", ch, bit);
    printf("prima: INTENA2R $%04x  INTREQ2R $%04x  DMACON2R $%04x\n", ie, iq0, dm0);
    if (dm0 & bit) printf("ATTENZIONE: il canale %d sta gia' suonando (altro programma?)\n", ch);
    if (ie & bit)  printf("ATTENZIONE: INTENA2 ha gia' il nostro bit acceso (qualcuno ha un interrupt)\n");

    R16(DMACON2) = bit; attimo();                /* fermo */
    R16(INTREQ2) = bit;                          /* bit cancellato */
    R32((ULONG)reg + 0x0) = (ULONG)a;
    R32((ULONG)reg + 0x4) = NBLK / 2;
    R16((ULONG)reg + 0x8) = 0x6060;
    R16((ULONG)reg + 0xA) = 0;                   /* 8 bit mono, RIPETI */
    R16((ULONG)reg + 0xC) = (UWORD)((3546895UL + RATE / 2) / RATE);

    efreq = ReadEClock(&e0);
    R16(DMACON2) = (UWORD)(0x8000U | bit);
    R16(DMACON)  = 0x8200;

    /* 3 secondi di attesa attiva: il bit si guarda di continuo */
    for (;;) {
        ULONG ms;
        ReadEClock(&e);
        ms = (ULONG)((((unsigned long long)e.ev_hi << 32 | e.ev_lo) -
                      ((unsigned long long)e0.ev_hi << 32 | e0.ev_lo)) * 1000ULL / efreq);
        if (ms > 3000) { fine_ms = ms; break; }
        if (R16(INTREQ2R) & bit) {
            if (nev < MAXEV) ev_ms[nev] = ms;
            nev++;
            /* il blocco appena preso suona; in coda il prossimo */
            R32((ULONG)reg + 0x0) = (ULONG)(prossimo ? b : a);
            R32((ULONG)reg + 0x4) = NBLK / 2;
            prossimo ^= 1;
            R16(INTREQ2) = bit;
        }
        if (!(R16(DMACON2R) & bit)) toccato = 1;  /* qualcuno l'ha spento */
    }

    R16(DMACON2) = bit; attimo();
    R16(INTREQ2) = bit;

    printf("dopo:  INTENA2R $%04x  INTREQ2R $%04x  DMACON2R $%04x\n",
           R16(INTENA2R), R16(INTREQ2R), R16(DMACON2R));
    printf("bit visti in %lu ms: %d (attesi ~13: uno all'avvio e uno ogni 250 ms)\n", fine_ms, nev);
    for (i = 0; i < nev && i < MAXEV; i++)
        printf("  %2d: %5lu ms%s", i, ev_ms[i], (i % 4 == 3) ? "\n" : "");
    printf("\n");
    if (nev > 1) {
        ULONG d = (ev_ms[(nev < MAXEV ? nev : MAXEV) - 1] - ev_ms[0]) / (ULONG)((nev < MAXEV ? nev : MAXEV) - 1);
        printf("intervallo medio: %lu ms\n", d);
    }
    if (toccato) printf("ATTENZIONE: durante la prova il canale si e' spento da solo o l'ha spento altri\n");
    if (nev == 0) printf("ESITO: il bit non si accende senza INTENA2 -> serve un interrupt o un'altra via\n");
    else if (nev >= 10 && nev <= 16) printf("ESITO: sembra funzionare. Hai sentito tu-ti-tu-ti regolare?\n");
    else printf("ESITO: numero di bit strano, da capire\n");

fine:
    if (a) FreeMem(a, NBLK);
    if (b) FreeMem(b, NBLK);
    CloseDevice((struct IORequest *)&tr);
    return 0;
}
