/* chunky.c - PORT ADDITION (non e' codice originale)
 *
 * Piani -> un byte per pixel (indice di colore). Vedi chunky.h per il perche'.
 *
 * Due implementazioni e una misura, non un'opinione:
 *
 *   chunky_1px   un pixel per volta, otto letture di piano per pixel;
 *   chunky_8px   otto pixel per volta (un byte di piano per piano).
 *
 * Misura su questa macchina (Vampire, 640x512, 8 piani, 327.680 pixel),
 * stessa immagine, risultati confrontati con memcmp:
 *
 *   1 pixel/volta    1381 ms
 *   8 pixel/volta     266 ms   -> 5,2x, risultati IDENTICI
 *
 * Le due versioni restano tutte e due: la prima e' il termine di paragone
 * della misura, la seconda e' quella che si usa.
 *
 * Aritmetica intera, nessuna dipendenza dalla FPU.
 */
#include <exec/types.h>
#include <graphics/gfx.h>
#include <string.h>
#include "chunky.h"

/* RGB 8:8:8 -> RGB565 (stessa formula del modulo Immagine) */
#define RGB565(r,g,b)  ((UWORD)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

/* Da un byte di piano, gli otto indici che ne escono.
 * Un solo posto per la parte delicata (l'ordine dei bit): lo usano sia
 * chunky_8px sia la conversione diretta in RGB565. */
/*
 * TRASPOSIZIONE DI UNA MATRICE DI BIT 8x8 (11/11/26)
 *
 * Otto piani x otto pixel sono una matrice di bit 8x8: gli indici che ci
 * servono sono la sua TRASPOSTA. Il giro "un test per piano per pixel" costa
 * 64 test ramificati per gruppo (misurato: ~100 cicli/pixel, 333 ms su
 * 640x512): qui la stessa cosa si fa in tre scambi di maschere su due parole
 * da 32 bit (algoritmo classico, Hacker's Delight "transpose8"), cioe' una
 * ventina di operazioni per gruppo.
 *
 * Ordine dei bit: si passa la matrice con i piani INVERTITI (A[0]=piano 7 ...
 * A[7]=piano 0). Cosi' la trasposta esce gia' con il piano p nel bit p, che e'
 * l'ordine degli indici, senza dover girare i bit di ogni byte.
 * Verifica: C:ChunkBench confronta il risultato con un riferimento scritto a
 * mano e stampa "identici" oppure "DIVERSI".
 */
static void trasponi8(UBYTE b[8], UBYTE *o)
{
    ULONG x, y, t;

    x = ((ULONG)b[7] << 24) | ((ULONG)b[6] << 16) | ((ULONG)b[5] << 8) | (ULONG)b[4];
    y = ((ULONG)b[3] << 24) | ((ULONG)b[2] << 16) | ((ULONG)b[1] << 8) | (ULONG)b[0];

    t = (x ^ (x >> 7))  & 0x00AA00AAUL;  x = x ^ t ^ (t << 7);
    t = (y ^ (y >> 7))  & 0x00AA00AAUL;  y = y ^ t ^ (t << 7);
    t = (x ^ (x >> 14)) & 0x0000CCCCUL;  x = x ^ t ^ (t << 14);
    t = (y ^ (y >> 14)) & 0x0000CCCCUL;  y = y ^ t ^ (t << 14);

    t = (x & 0xF0F0F0F0UL) | ((y >> 4) & 0x0F0F0F0FUL);
    y = ((x << 4) & 0xF0F0F0F0UL) | (y & 0x0F0F0F0FUL);
    x = t;

    o[0] = (UBYTE)(x >> 24); o[1] = (UBYTE)(x >> 16);
    o[2] = (UBYTE)(x >> 8);  o[3] = (UBYTE)x;
    o[4] = (UBYTE)(y >> 24); o[5] = (UBYTE)(y >> 16);
    o[6] = (UBYTE)(y >> 8);  o[7] = (UBYTE)y;
}

static void indici8(UBYTE b[8], int depth, UBYTE *o, int n)
{
    int k, pl;

    if (depth == 8) {                      /* il caso misurato: otto piani */
        if (n == 8) { trasponi8(b, o); return; }

        {                                  /* coda di riga (n < 8) */
            UBYTE t[8];

            trasponi8(b, t);
            for (k = 0; k < n; k++) o[k] = t[k];
        }
    }
    else {                                 /* 1..7 piani: stesso giro, ciclo corto */
        for (k = 0; k < n; k++) {
            UBYTE m = (UBYTE)(0x80 >> k), v = 0;

            for (pl = 0; pl < depth; pl++)
                if (b[pl] & m) v |= (UBYTE)(1 << pl);
            o[k] = v;
        }
    }
}

/* ------------------------------------------------------------ 1 pixel/volta */
void chunky_1px(UBYTE *plane[8], ULONG rowbytes, int depth, int w, int h, UBYTE *out)
{
    int x, y, pl;

    if (depth > 8) depth = 8;
    if (depth < 1) depth = 1;              /* un'immagine senza piani non esiste */

    for (y = 0; y < h; y++) {
        UBYTE *o = out + (LONG)y * w;

        for (x = 0; x < w; x++) {
            UBYTE idx = 0;
            UBYTE m = (UBYTE)(0x80 >> (x & 7));
            LONG  off = (LONG)y * (LONG)rowbytes + (x >> 3);

            for (pl = 0; pl < depth; pl++)
                if (plane[pl][off] & m) idx |= (UBYTE)(1 << pl);
            o[x] = idx;
        }
    }
}

/* ---------------------------------------------------------- 8 pixel/volta */
void chunky_8px(UBYTE *plane[8], ULONG rowbytes, int depth, int w, int h, UBYTE *out)
{
    int y, pl, x, k;

    if (depth > 8) depth = 8;
    if (depth < 1) depth = 1;

    for (y = 0; y < h; y++) {
        UBYTE *o = out + (LONG)y * w;
        UBYTE *p[8];
        LONG  off = (LONG)y * (LONG)rowbytes;

        for (pl = 0; pl < depth; pl++) p[pl] = plane[pl] + off;

        for (x = 0; x < w; x += 8) {
            UBYTE b[8];
            int   n = (w - x < 8) ? (w - x) : 8;

            for (pl = 0; pl < depth; pl++) b[pl] = p[pl][x >> 3];
            indici8(b, depth, o + x, n);
        }
    }
}

/*
 * ------------------------------------------------- tabella di palette RGB565
 *
 * Per un'immagine indicizzata la conversione e' una LETTURA in tabella: la
 * palette si calcola una volta sola (256 voci). Farlo per pixel, come il
 * codice del 1992, costava tre moltiplicazioni e una chiamata a ogni pixel.
 *
 * `evita_chiave` serve al PiP: il colore $F81F e' la chiave di trasparenza,
 * quindi una voce di palette di quel colore diventerebbe un buco. In quel caso
 * si usa $F81E (identico a occhio, non chiave).
 */
void chunky_pal565(const UBYTE *cmap, int ncol, UWORD *pal, int evita_chiave)
{
    int i;

    for (i = 0; i < 256; i++) {
        UWORD c;

        if (cmap && i < ncol) c = RGB565(cmap[i*3], cmap[i*3+1], cmap[i*3+2]);
        else                  c = RGB565((UBYTE)i, (UBYTE)i, (UBYTE)i);  /* grigi */

        if (evita_chiave && c == 0xF81F) c = 0xF81E;
        pal[i] = c;
    }
}

/*
 * ------------------------------------------- indici -> RGB565 (buffer pieno)
 *
 * Due pixel per volta con uno store a 32 bit: stesso risultato, meta' scritture.
 * `n` deve essere pari (chi ha un numero dispari di pixel chiude il giro con
 * l'ultimo pixel singolo).
 */
void chunky_indici_565(const UBYTE *idx, UWORD *dst, ULONG n, const UWORD *pal)
{
    ULONG i = 0;

    for (; i + 1 < n; i += 2) {
        ULONG a = pal[idx[i]], b = pal[idx[i+1]];

        *(ULONG *)(dst + i) = (a << 16) | b;      /* 68k: big-endian, a primo */
    }
    if (i < n) dst[i] = pal[idx[i]];
}

/*
 * --------------------------- riga di piano -> riga RGB565 (senza passaggi)
 *
 * E' la strada per il PiP: si legge la riga, si ricava l'indice di otto pixel
 * per volta e si scrive SUBITO la parola RGB565 nella riga di destinazione.
 * Non esiste nessun buffer intermedio di indici: si risparmiano la scrittura
 * e la rilettura di un byte per pixel (327.680 byte su 640x512).
 */
void chunky_riga_565(UBYTE *plane[8], ULONG rowbytes, int depth, int w, int y,
                     UWORD *dst, const UWORD *pal)
{
    UBYTE *p[8];
    LONG   off = (LONG)y * (LONG)rowbytes;
    int    pl, x;

    if (depth > 8) depth = 8;
    if (depth < 1) depth = 1;
    for (pl = 0; pl < depth; pl++) p[pl] = plane[pl] + off;

    for (x = 0; x < w; x += 8) {
        UBYTE b[8], o[8];
        int   n = (w - x < 8) ? (w - x) : 8, k;

        for (pl = 0; pl < depth; pl++) b[pl] = p[pl][x >> 3];
        indici8(b, depth, o, n);

        for (k = 0; k < n; k++) dst[x+k] = pal[o[k]];
    }
}

/* --------------------------------------------------------- da un BitMap */
void chunky_da_bitmap(const struct BitMap *bm, ULONG rowbytes, int w, int h, UBYTE *out)
{
    UBYTE *p[8];
    int pl, d = (int)bm->Depth;

    if (d > 8) d = 8;
    for (pl = 0; pl < 8; pl++) p[pl] = (pl < d) ? bm->Planes[pl] : NULL;
    chunky_8px(p, rowbytes, d, w, h, out);
}
