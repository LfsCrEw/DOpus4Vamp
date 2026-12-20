/* do_vamp_img.c - PORT ADDITION: decodifica IFF/ILBM e misura
 *
 * Serve a due cose:
 *  1. dare un NUMERO alla pagina Immagine (ms per decodificare, MPixel/s);
 *  2. preparare il confronto con la strada AMMX (RGB565 e' il formato che
 *     usa lo schermo SAGA, quindi il risultato e' gia' quello definitivo).
 *
 * Supporta: ILBM, BMHD, CMAP, BODY; compressione 0 (none) e 1 (ByteRun1).
 * 1..8 piani -> indice di palette -> RGB565;  24 piani -> RGB diretto.
 * HAM/EHB non sono supportati (vanno dichiarati, non indovinati).
 *
 * Tutta aritmetica intera. Nessuna dipendenza dalla FPU.
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <devices/timer.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/timer.h>        /* ReadEClock: senza questo la chiamata e' implicita */
#include <stdio.h>
#include <string.h>
#include "do_vamp_img.h"
#include "chunky.h"   /* piani -> chunky: lo stesso codice del visore a finestra */
#include "trace.h"
#include "vloc.h"     /* PORT: testi localizzati (dopus4_vamp.catalog) */

#define RGB565(r,g,b)  ((UWORD)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

/* PORT (12/11/26): srcsize tiene la dimensione vera di srcbuf, cosi'
   img_fine() libera con la misura giusta (prima FreeMem(srcbuf, 1)). */
static UBYTE *srcbuf = NULL;
static ULONG  srcsize = 0;
static UWORD *dst = NULL;
static ULONG  dstsize = 0;

char img_esito[220];
char conv_esito[160];

void img_init(void)
{
    img_esito[0] = 0;
}

void img_fine(void)
{
    if (srcbuf) { FreeMem(srcbuf, srcsize); srcbuf = NULL; srcsize = 0; }
    if (dst)    { FreeMem(dst, dstsize); dst = NULL; dstsize = 0; }
}

/* Microsecondi dall'E-clock.
 *
 * DIFFETTO CORRETTO (10/11): la conversione era `ev_lo * 1000000UL / f` e la
 * moltiplicazione a 32 bit andava in overflow appena sopra ~4,2 s di tick
 * (f = 709 kHz -> 1 tick = 1,41 us): le differenze uscivano piu' piccole del
 * vero (misurato: una conversione da 3,6 ms dentro un totale dichiarato di
 * 2,0 ms) oppure negative (4294965233 us = -2063). Il prodotto si fa ora a
 * 64 bit e si riporta a 32 bit solo il risultato: le sottrazioni restano
 * corrette anche sul giro del contatore. */
static ULONG now_us(void)
{
    struct EClockVal e;
    ULONG f;

    if (!TimerBase) return 0;
    f = ReadEClock(&e);
    if (!f) return 0;
    return (ULONG)(((unsigned long long)e.ev_lo * 1000000ULL) / (unsigned long long)f);
}

static ULONG be32(UBYTE *p) { return ((ULONG)p[0]<<24)|((ULONG)p[1]<<16)|((ULONG)p[2]<<8)|p[3]; }
static UWORD be16(UBYTE *p) { return (UWORD)(((UWORD)p[0]<<8)|p[1]); }

/* legge tutto il file in srcbuf; ritorna la dimensione, 0 se fallisce */
static ULONG leggi_file(const char *path)
{
    BPTR f;
    ULONG size;
    struct FileInfoBlock *fib;

    if (!(f = Open((CONST_STRPTR)path, MODE_OLDFILE))) return 0;
    if ((fib = AllocDosObject(DOS_FIB, NULL))) {
        if (ExamineFH(f, fib)) size = (ULONG)fib->fib_Size; else size = 0;
        FreeDosObject(DOS_FIB, fib);
    }
    else {
        Seek(f, 0, OFFSET_END);
        size = (ULONG)Seek(f, 0, OFFSET_BEGINNING);
    }
    if (!size) { Close(f); return 0; }

    if (!(srcbuf = AllocMem(size, MEMF_PUBLIC))) { Close(f); return 0; }
    if (Read(f, srcbuf, size) != (LONG)size) { Close(f); FreeMem(srcbuf, size); srcbuf = NULL; return 0; }
    Close(f);
    srcsize = size;
    return size;
}

/* indice piani -> RGB565 tramite CMAP (o scala di grigi se manca la palette) */
static UWORD da_palette(UBYTE *cmap, int ncol, ULONG idx)
{
    if (cmap && idx < (ULONG)ncol)
        return RGB565(cmap[idx*3], cmap[idx*3+1], cmap[idx*3+2]);
    /* senza palette: grigio proporzionale al numero di colori */
    return RGB565((UBYTE)idx, (UBYTE)idx, (UBYTE)idx);
}

const char *img_prova(const char *path)
{
    ULONG t0, t1, size, i, j;
    UBYTE *p, *end, *body = NULL, *cmap = NULL, *bmhd = NULL;
    ULONG bodysize = 0;
    WORD w, h;
    UBYTE nplanes, comp, masking;
    int ncol = 0;
    extern struct Device *TimerBase;

    /* PORT (12/11/26): l'immagine della prova precedente si libera qui;
       prima ogni prova perdeva il dst della volta prima. */
    if (dst) { FreeMem(dst, dstsize); dst = NULL; dstsize = 0; }

    if (!path || !path[0]) { snprintf(img_esito, sizeof(img_esito), "%s", S(VS_I_NOFILE)); return img_esito; }
    if (!(size = leggi_file(path))) {
        snprintf(img_esito, sizeof(img_esito), S(VS_I_NOREAD), path);
        return img_esito;
    }

    t0 = now_us();

    /* --- chunk IFF --- */
    p = srcbuf; end = srcbuf + size;
    /* PORT (12/11/26): PBM (chunky di DPaint) prima era accettato e poi
       decodificato come se fosse a piani: usciva spazzatura. Ora si rifiuta. */
    if (size < 12 || memcmp(p, "FORM", 4) || memcmp(p+8, "ILBM", 4)) {
        snprintf(img_esito, sizeof(img_esito), "%s", S(VS_I_NOTILBM));
        FreeMem(srcbuf, size); srcbuf = NULL;
        return img_esito;
    }
    p += 12;
    while (p + 8 <= end) {
        ULONG len = be32(p+4);
        UBYTE *data = p + 8;

        /* PORT (12/11/26): un chunk che dichiara piu' byte di quelli rimasti
           nel file faceva leggere oltre srcbuf; un BMHD corto anche. */
        if (len > (ULONG)(end - data)) break;
        if (!memcmp(p, "BMHD", 4)) { if (len >= 20) bmhd = data; }
        else if (!memcmp(p, "CMAP", 4)) { cmap = data; ncol = (int)(len / 3); }
        else if (!memcmp(p, "BODY", 4)) { body = data; bodysize = len; }
        p = data + len + (len & 1);          /* i chunk sono pari */
    }

    if (!bmhd || !body) {
        snprintf(img_esito, sizeof(img_esito), "%s", S(VS_I_NOBODY));
        FreeMem(srcbuf, size); srcbuf = NULL;
        return img_esito;
    }

    /* BMHD: +0 w, +2 h, +4 x, +6 y, +8 nPlanes, +9 masking,
             +10 compression, +11 pad1, +12 transparent, +14 xAspect...
       (i primi tentativi leggevano a +12: nPlanes risultava 0) */
    w = (WORD)be16(bmhd+0);  h = (WORD)be16(bmhd+2);
    nplanes = bmhd[8];       masking = bmhd[9];   comp = bmhd[10];
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096) {
        snprintf(img_esito, sizeof(img_esito), S(VS_I_BADSIZE), (long)w, (long)h);
        FreeMem(srcbuf, size); srcbuf = NULL;
        return img_esito;
    }

    dstsize = (ULONG)w * (ULONG)h * 2;
    if (!(dst = AllocMem(dstsize, MEMF_PUBLIC | MEMF_CLEAR))) {
        snprintf(img_esito, sizeof(img_esito), S(VS_I_NOMEM), (long)w, (long)h);
        FreeMem(srcbuf, size); srcbuf = NULL;
        return img_esito;
    }

    /* --- decodifica (per righe, come vuole l'ILBM), poi RGB565 --- */
    {
        ULONG rowbytes = ((ULONG)w + 15) & ~15UL;   /* multiplo di 16 bit */
        ULONG plane_size = rowbytes * (ULONG)h;
        ULONG need = plane_size * nplanes;
        UBYTE *planar;

        if (!(planar = AllocMem(need, MEMF_PUBLIC | MEMF_CLEAR))) {
            snprintf(img_esito, sizeof(img_esito), "%s", S(VS_I_NOMEMPL));
            FreeMem(srcbuf, size); srcbuf = NULL;
            return img_esito;
        }

        /* DIFFETTO CORRETTO (10/11): il BODY di un ILBM e' per RIGHE, e per
           ogni riga ci sono TUTTI i piani:
               riga 0 piano 0..n-1, riga 1 piano 0..n-1, ...
           Prima si copiava/decodificava il BODY in linea retta dentro i piani
           (cioe' "tutto il piano 0, poi il piano 1"): funziona solo per le
           immagini a UN piano, per tutte le altre l'immagine esce a pezze.
           Le immagini di prova di ieri erano scritte con lo stesso errore,
           quindi sembrava tutto a posto. */
        /* PORT (12/11/26): con masking == 1 (mskHasMask) dopo i piani di
           ogni riga c'e' un piano maschera in piu' nel BODY: va saltato,
           altrimenti dalla seconda riga in poi i piani escono sfasati. */
        if (comp == 0) {
            ULONG y, pl, np = (ULONG)nplanes + (masking == 1 ? 1 : 0);
            UBYTE *s2 = body;

            for (y = 0; y < (ULONG)h; y++) {
                for (pl = 0; pl < np; pl++) {
                    if (s2 + rowbytes > body + bodysize) break;   /* BODY corto */
                    if (pl < (ULONG)nplanes)
                        CopyMem(s2, planar + pl * plane_size + y * rowbytes, rowbytes);
                    s2 += rowbytes;
                }
            }
        }
        else if (comp == 1) {
            /* ByteRun1: ogni riga di ogni piano e' compressa per conto suo */
            UBYTE *s2 = body, *se = body + bodysize;
            ULONG y, pl, np = (ULONG)nplanes + (masking == 1 ? 1 : 0);
            UBYTE maschera[512];        /* riga maschera: decodificata e buttata */

            for (y = 0; y < (ULONG)h && s2 < se; y++) {
                for (pl = 0; pl < np && s2 < se; pl++) {
                    UBYTE *d  = (pl < (ULONG)nplanes) ? planar + pl * plane_size + y * rowbytes
                                                      : maschera;   /* rowbytes <= 512 (w <= 4096) */
                    UBYTE *de = d + rowbytes;

                    while (d < de && s2 < se) {
                        signed char n = (signed char)*s2++;
                        if (n >= 0) {
                            ULONG k = (ULONG)n + 1;
                            while (k-- && d < de && s2 < se) *d++ = *s2++;
                        }
                        else if (n != -128) {
                            ULONG k = (ULONG)(-n) + 1;
                            UBYTE v = (s2 < se) ? *s2++ : 0;
                            while (k-- && d < de) *d++ = v;
                        }
                    }
                }
            }
        }
        else {
            snprintf(img_esito, sizeof(img_esito), S(VS_I_COMP), (long)comp);
            FreeMem(planar, need); FreeMem(srcbuf, size); srcbuf = NULL;
            return img_esito;
        }

        /* --- da planare a RGB565 --- */
        if (nplanes == 24) {                       /* RGB a 24 piani */
            for (j = 0; j < (ULONG)h; j++) {
                for (i = 0; i < (ULONG)w; i++) {
                    ULONG r = 0, g = 0, b = 0, pl;
                    for (pl = 0; pl < 8; pl++)
                        if (planar[pl*plane_size + j*rowbytes + (i>>3)] & (0x80 >> (i&7))) r |= 1UL << pl;
                    for (pl = 8; pl < 16; pl++)
                        if (planar[pl*plane_size + j*rowbytes + (i>>3)] & (0x80 >> (i&7))) g |= 1UL << (pl-8);
                    for (pl = 16; pl < 24; pl++)
                        if (planar[pl*plane_size + j*rowbytes + (i>>3)] & (0x80 >> (i&7))) b |= 1UL << (pl-16);
                    dst[j*(ULONG)w + i] = RGB565(r, g, b);
                }
            }
        }
        else {                                     /* indicizzato 1..8 piani */
            UBYTE *idx1, *idx2, *pl[8];
            UWORD pal565[256];
            ULONG tA0, tA1, tB0, tB1, k, np;
            int identici = 0;

            np = (ULONG)w * (ULONG)h;
            /* tabella di palette: prima si chiamava da_palette() per OGNI
               pixel (3 moltiplicazioni + chiamata); ora e' una lettura */
            for (k = 0; k < 256; k++) pal565[k] = da_palette(cmap, ncol, k);

            idx1 = (UBYTE *)AllocMem(np, MEMF_PUBLIC);
            idx2 = (UBYTE *)AllocMem(np, MEMF_PUBLIC);

            if (idx1 && idx2) {
                /* i piani stanno uno dopo l'altro: si passano come vettore di
                   puntatori, che e' la forma usata anche dal visore (BitMap) */
                for (k = 0; k < 8; k++)
                    pl[k] = (k < (ULONG)nplanes) ? (planar + k * plane_size) : NULL;

                tA0 = now_us();  chunky_1px(pl, rowbytes, nplanes, w, h, idx1);
                tA1 = now_us();
                tB0 = now_us();  chunky_8px(pl, rowbytes, nplanes, w, h, idx2);
                tB1 = now_us();

                identici = (memcmp(idx1, idx2, np) == 0);
                for (k = 0; k < np; k++) dst[k] = pal565[idx2[k]];

                snprintf(conv_esito, sizeof(conv_esito),
                        S(VS_I_CONV),
                        (unsigned long)(tA1 - tA0), (unsigned long)(tB1 - tB0),
                        identici ? S(VS_I_SAME) : S(VS_M_DIFF));
                TraceLine(conv_esito);
            }
            else {                     /* niente memoria per la misura: si va per pixel */
                for (j = 0; j < (ULONG)h; j++)
                    for (i = 0; i < (ULONG)w; i++) {
                        ULONG idx = 0, pl;
                        for (pl = 0; pl < nplanes && pl < 8; pl++)
                            if (planar[pl*plane_size + j*rowbytes + (i>>3)] & (0x80 >> (i&7)))
                                idx |= 1UL << pl;
                        dst[j*(ULONG)w + i] = pal565[idx];
                    }
                snprintf(conv_esito, sizeof(conv_esito), S(VS_I_CONVNOMEM));
                TraceLine(conv_esito);
            }
            if (idx1) FreeMem(idx1, np);
            if (idx2) FreeMem(idx2, np);
        }
        FreeMem(planar, need);
    }

    t1 = now_us();                 /* stessa unita' della misura dei convertitori */

    {
        ULONG us = t1 - t0;
        ULONG px = (ULONG)w * (ULONG)h;
        ULONG mp = us ? (px / us) : 0;                 /* pixel per microsecondo = Mpixel/s */
        ULONG md = us ? (((px % us) * 10) / us) : 0;   /* primo decimale */
        char tb[300];   /* PORT (12/11/26): era 150 con un path intero dentro */

        snprintf(img_esito, sizeof(img_esito), S(VS_I_RES),
                (long)w, (long)h, (long)nplanes,
                comp == 0 ? S(VS_I_UNCOMP) : "ByteRun1",
                masking ? ", masked" : "",
                (unsigned long)(us / 1000), (unsigned long)(us % 1000),
                (unsigned long)mp, (unsigned long)md);

        snprintf(tb, sizeof(tb), "img: %s -> %s", (char *)FilePart((STRPTR)path), img_esito);
        TraceLine(tb);
    }

    FreeMem(srcbuf, size); srcbuf = NULL;
    return img_esito;
}
