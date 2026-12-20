/* ammx.c - PORT ADDITION 1.1 (25/11/26): pagina AMMX del Vampire Center.
 *
 * Richiesta di SkIzZoLFs: una pagina per le istruzioni SIMD del 68080, con
 * informazioni, prove e misure. Questa e' la PRIMA FASE: per ogni lavoro
 * che DOpus fa (o fara') si esegue la stessa cosa con il codice 68k di oggi
 * e con l'AMMX (ammx080.asm), SUGLI STESSI DATI:
 *   1. il risultato deve essere identico byte per byte (se no: DIVERSO, e
 *      quel lavoro resta in 68k);
 *   2. si misura il tempo di tutti e due (EClock, sotto Forbid come l'AMMX).
 * Solo i lavori uguali e piu' veloci diventeranno interruttori veri nella
 * seconda fase (visore, audio, copie).
 *
 * L'AMMX gira SOLO se exec dice 68080 (AttnFlags bit 10): altrove le
 * istruzioni sarebbero illegali.
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/execbase.h>
#include <devices/timer.h>
#include <proto/exec.h>
#include <proto/timer.h>
#include <stdio.h>
#include <string.h>
#include "do_vamp_ammx.h"
#include "chunky.h"
#include "trace.h"
#include "vloc.h"

extern struct ExecBase *SysBase;
extern struct Device *TimerBase;            /* aperto da misura.c */

/* asm (ammx080.asm) */
extern void ammx_copia(const void *src, void *dst, ULONG nquad);
extern void ammx_riempi(void *dst, ULONG nquad, ULONG val);
extern void ammx_16a8(const UBYTE *src, UBYTE *dst, ULONG n8);
extern void ammx_volume(const WORD *src, WORD *dst, ULONG nquad, ULONG vol);
extern void ammx_dimezza(UBYTE *buf, LONG w, LONG righe, LONG mod);
extern void ammx_565a(const ULONG *argb, UWORD *dst, ULONG n4);
extern void ammx_565b(const ULONG *argb, UWORD *dst, ULONG n4);
extern void ammx_p2c_riga(UBYTE *piani[8], UBYTE *out, ULONG ngruppi);
extern void ammx_scambia16_k(const UBYTE *s, UBYTE *d, ULONG nquad);
extern void ammx_segno8_k(const UBYTE *s, UBYTE *d, ULONG nquad);

struct AmmxRiga ammx_righe[AMMX_LAVORI];
int ammx_fatto = 0;

int ammx_presente(void)
{
    return (SysBase->AttnFlags & (1 << 10)) != 0;      /* AFB_68080 */
}

/* ---------------------------------------------------------------- tempo */
static ULONG am_freq = 0;

static ULONG am_ora(void)
{
    struct EClockVal e;

    if (!TimerBase) return 0;
    am_freq = ReadEClock(&e);
    return e.ev_lo;
}

/* decimi di millisecondo (vedi misura.c: si divide prima la frequenza) */
static ULONG am_dms(ULONG delta)
{
    ULONG per;

    if (!am_freq) return 0;
    per = am_freq / 10000;
    if (!per) return 0;
    return delta / per;
}

/* --------------------------------------------------------------- memoria */
#define MAXBUF 8
static void *am_buf[MAXBUF];
static ULONG am_len[MAXBUF];
static int   am_nbuf;

static void *am_alloc(ULONG n)
{
    void *p;

    if (am_nbuf >= MAXBUF) return NULL;
    if (!(p = AllocMem(n, MEMF_ANY | MEMF_CLEAR))) return NULL;   /* AllocMem: allineato a 8 */
    am_buf[am_nbuf] = p;
    am_len[am_nbuf++] = n;
    return p;
}

static void am_libera(void)
{
    while (am_nbuf > 0) {
        am_nbuf--;
        FreeMem(am_buf[am_nbuf], am_len[am_nbuf]);
    }
}

/* dati pseudo-casuali ma sempre uguali (si possono rifare) */
static void am_riempi_caso(UBYTE *p, ULONG n, ULONG seme)
{
    ULONG x = seme;

    while (n--) {
        x = x * 1103515245UL + 12345UL;
        *p++ = (UBYTE)(x >> 16);
    }
}

/* ------------------------------------------------------- versioni 68k */
static void c_riempi(ULONG *d, ULONG nlong, ULONG v)
{
    while (nlong--) *d++ = v;
}

static void c_16a8(const UBYTE *s, UBYTE *d, ULONG n)
{
    while (n--) { *d++ = s[1]; s += 2; }
}

static void c_scambia16(const UBYTE *s, UBYTE *d, ULONG nbyte)
{
    for (; nbyte >= 2; nbyte -= 2, s += 2, d += 2) { d[0] = s[1]; d[1] = s[0]; }
}

static void c_segno8(const UBYTE *s, UBYTE *d, ULONG n)
{
    while (n--) *d++ = (UBYTE)(*s++ - 128);
}

static void c_volume(const WORD *s, WORD *d, ULONG n, LONG vol)
{
    while (n--) *d++ = (WORD)(((LONG)*s++ * vol) >> 8);
}

static void c_dimezza(UBYTE *buf, LONG w, LONG righe, LONG mod)
{
    LONG y, x, c;

    for (y = 0; y + 1 < righe; y += 2) {
        UBYTE *a = buf + y * mod, *b = a + mod, *o = buf + (y / 2) * mod;

        for (x = 0; x + 1 < w; x += 2) {
            for (c = 0; c < 4; c++) {
                int v0 = (a[x * 4 + c] + b[x * 4 + c] + 1) >> 1;
                int v1 = (a[x * 4 + 4 + c] + b[x * 4 + 4 + c] + 1) >> 1;
                o[(x / 2) * 4 + c] = (UBYTE)((v0 + v1 + 1) >> 1);
            }
        }
    }
}

static void c_565(const ULONG *s, UWORD *d, ULONG n)
{
    while (n--) {
        ULONG p = *s++;
        UBYTE r = (UBYTE)(p >> 16), g = (UBYTE)(p >> 8), b = (UBYTE)p;

        *d++ = (UWORD)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
    }
}

/* ------------------------------------------------------------- una prova */
#define RIPETI_MIN_DMS 300      /* almeno 30 ms di lavoro per misura */

static void am_esito(int i, int id, ULONG t68, ULONG tam, ULONG byte, int uguale)
{
    struct AmmxRiga *r = &ammx_righe[i];

    r->nome_id = id;
    r->dms_68k = t68;
    r->dms_ammx = tam;
    r->byte = byte;
    r->uguale = uguale;
    r->fatto = 1;
}

/* esegue `corpo` R volte e ritorna i decimi di ms per UNA volta (x10:
   centesimi di ms, per i lavori brevi) */
#define CRONO(var, R, corpo) do { \
        ULONG _t0, _k; \
        Forbid(); \
        _t0 = am_ora(); \
        for (_k = 0; _k < (R); _k++) { corpo; } \
        var = am_dms(am_ora() - _t0); \
        Permit(); \
    } while (0)

/* sceglie quante ripetizioni servono per arrivare a ~30 ms */
static ULONG am_ripeti(ULONG dms_una)
{
    if (dms_una == 0) return 64;
    if (dms_una >= RIPETI_MIN_DMS) return 1;
    return (RIPETI_MIN_DMS + dms_una - 1) / dms_una;
}

int ammx_prova_tutto(void)
{
    ULONG t68, tam, R, k;
    int ok, i = 0;

    memset(ammx_righe, 0, sizeof(ammx_righe));
    ammx_fatto = 0;
    if (!ammx_presente()) return 0;
    am_nbuf = 0;

    TraceLine("ammx: inizio prove");

    /* 1. copia 1 MB: CopyMem (cio' che DOpus usa) contro LOAD/STORE */
    {
        const ULONG N = 1024UL * 1024UL;
        UBYTE *s = am_alloc(N), *d1 = am_alloc(N), *d2 = am_alloc(N);

        if (s && d1 && d2) {
            am_riempi_caso(s, N, 1);
            CRONO(t68, 1, CopyMem(s, d1, N));
            R = am_ripeti(t68);
            CRONO(t68, R, CopyMem(s, d1, N));
            CRONO(tam, R, ammx_copia(s, d2, N / 8));
            ok = (memcmp(d1, d2, N) == 0) && (memcmp(s, d2, N) == 0);
            am_esito(i, VS_AX_COPY, t68, tam, N * R, ok);
            ammx_righe[i].ripeti = R;
        }
        else ammx_righe[i].nomem = 1, ammx_righe[i].nome_id = VS_AX_COPY;
        i++;
        am_libera();
    }

    /* 2. riempimento 1 MB */
    {
        const ULONG N = 1024UL * 1024UL;
        ULONG *d1 = am_alloc(N), *d2 = am_alloc(N);

        if (d1 && d2) {
            CRONO(t68, 1, c_riempi(d1, N / 4, 0x12345678UL));
            R = am_ripeti(t68);
            CRONO(t68, R, c_riempi(d1, N / 4, 0x12345678UL));
            CRONO(tam, R, ammx_riempi(d2, N / 8, 0x12345678UL));
            ok = (memcmp(d1, d2, N) == 0);
            am_esito(i, VS_AX_FILL, t68, tam, N * R, ok);
            ammx_righe[i].ripeti = R;
        }
        else ammx_righe[i].nomem = 1, ammx_righe[i].nome_id = VS_AX_FILL;
        i++;
        am_libera();
    }

    /* 3. WAV 16 bit -> 8 bit (512 KB di campioni) */
    {
        const ULONG NC = 256UL * 1024UL;          /* campioni */
        UBYTE *s = am_alloc(NC * 2), *d1 = am_alloc(NC), *d2 = am_alloc(NC);

        if (s && d1 && d2) {
            am_riempi_caso(s, NC * 2, 3);
            CRONO(t68, 1, c_16a8(s, d1, NC));
            R = am_ripeti(t68);
            CRONO(t68, R, c_16a8(s, d1, NC));
            CRONO(tam, R, ammx_16a8(s, d2, NC / 8));
            ok = (memcmp(d1, d2, NC) == 0);
            am_esito(i, VS_AX_A16, t68, tam, NC * 2 * R, ok);
            ammx_righe[i].ripeti = R;
        }
        else ammx_righe[i].nomem = 1, ammx_righe[i].nome_id = VS_AX_A16;
        i++;
        am_libera();
    }

    /* 3b. WAV 16 bit little -> big endian (il lavoro vero di DOpus per AHI) */
    {
        const ULONG N = 512UL * 1024UL;
        UBYTE *s = am_alloc(N), *d1 = am_alloc(N), *d2 = am_alloc(N);

        if (s && d1 && d2) {
            am_riempi_caso(s, N, 8);
            CRONO(t68, 1, c_scambia16(s, d1, N));
            R = am_ripeti(t68);
            CRONO(t68, R, c_scambia16(s, d1, N));
            CRONO(tam, R, ammx_scambia16_k(s, d2, N / 8));
            ok = (memcmp(d1, d2, N) == 0);
            am_esito(i, VS_AX_SWAP, t68, tam, N * R, ok);
            ammx_righe[i].ripeti = R;
        }
        else ammx_righe[i].nomem = 1, ammx_righe[i].nome_id = VS_AX_SWAP;
        i++;
        am_libera();
    }

    /* 3c. WAV 8 bit senza segno -> con segno */
    {
        const ULONG N = 512UL * 1024UL;
        UBYTE *s = am_alloc(N), *d1 = am_alloc(N), *d2 = am_alloc(N);

        if (s && d1 && d2) {
            am_riempi_caso(s, N, 9);
            CRONO(t68, 1, c_segno8(s, d1, N));
            R = am_ripeti(t68);
            CRONO(t68, R, c_segno8(s, d1, N));
            CRONO(tam, R, ammx_segno8_k(s, d2, N / 8));
            ok = (memcmp(d1, d2, N) == 0);
            am_esito(i, VS_AX_SIGN8, t68, tam, N * R, ok);
            ammx_righe[i].ripeti = R;
        }
        else ammx_righe[i].nomem = 1, ammx_righe[i].nome_id = VS_AX_SIGN8;
        i++;
        am_libera();
    }

    /* 4. volume 16 bit (x 0,75 = 192/256) */
    {
        const ULONG NC = 256UL * 1024UL;
        WORD *s = am_alloc(NC * 2), *d1 = am_alloc(NC * 2), *d2 = am_alloc(NC * 2);

        if (s && d1 && d2) {
            am_riempi_caso((UBYTE *)s, NC * 2, 4);
            CRONO(t68, 1, c_volume(s, d1, NC, 192));
            R = am_ripeti(t68);
            CRONO(t68, R, c_volume(s, d1, NC, 192));
            CRONO(tam, R, ammx_volume(s, d2, NC / 4, 192));
            ok = (memcmp(d1, d2, NC * 2) == 0);
            am_esito(i, VS_AX_VOL, t68, tam, NC * 2 * R, ok);
            ammx_righe[i].ripeti = R;
            if (!ok) {
                char b[100];
                for (k = 0; k < NC && d1[k] == d2[k]; k++) ;
                sprintf(b, "ammx: volume diverso al campione %lu: in %ld, 68k %ld, ammx %ld",
                        (unsigned long)k, (long)s[k], (long)d1[k], (long)d2[k]);
                TraceLine(b);
            }
        }
        else ammx_righe[i].nomem = 1, ammx_righe[i].nome_id = VS_AX_VOL;
        i++;
        am_libera();
    }

    /* 5. dimezza foto RGBA 640x512 (sul posto: si parte ogni volta da una
          copia dell'originale, misurata a parte e tolta) */
    {
        const LONG W = 640, H = 512, MOD = W * 4;
        const ULONG N = (ULONG)MOD * H;
        UBYTE *o = am_alloc(N), *b1 = am_alloc(N), *b2 = am_alloc(N);

        if (o && b1 && b2) {
            ULONG tc;

            am_riempi_caso(o, N, 5);
            CRONO(t68, 1, (CopyMem(o, b1, N), c_dimezza(b1, W, H, MOD)));
            R = am_ripeti(t68);
            CRONO(tc,  R, CopyMem(o, b1, N));
            CRONO(t68, R, (CopyMem(o, b1, N), c_dimezza(b1, W, H, MOD)));
            CRONO(tam, R, (CopyMem(o, b2, N), ammx_dimezza(b2, W, H, MOD)));
            t68 = (t68 > tc) ? t68 - tc : 1;
            tam = (tam > tc) ? tam - tc : 1;
            ok = 1;
            for (k = 0; k < (ULONG)(H / 2); k++)
                if (memcmp(b1 + k * MOD, b2 + k * MOD, (size_t)(W / 2) * 4)) { ok = 0; break; }
            am_esito(i, VS_AX_HALF, t68, tam, N * R, ok);
            ammx_righe[i].ripeti = R;
        }
        else ammx_righe[i].nomem = 1, ammx_righe[i].nome_id = VS_AX_HALF;
        i++;
        am_libera();
    }

    /* 6. ARGB -> RGB565 (640x512): due ordini possibili di PACK3216 */
    {
        const ULONG NP = 640UL * 512UL;
        ULONG *s = am_alloc(NP * 4);
        UWORD *d1 = am_alloc(NP * 2), *d2 = am_alloc(NP * 2);

        if (s && d1 && d2) {
            int ordine = 0;

            am_riempi_caso((UBYTE *)s, NP * 4, 6);
            c_565(s, d1, NP);
            Forbid(); ammx_565a(s, d2, NP / 4); Permit();
            if (!memcmp(d1, d2, NP * 2)) ordine = 1;
            else {
                Forbid(); ammx_565b(s, d2, NP / 4); Permit();
                if (!memcmp(d1, d2, NP * 2)) ordine = 2;
            }
            {
                char b[100];
                sprintf(b, "ammx: PACK3216 ordine giusto = %s", ordine == 1 ? "a (d0,d1)" :
                        ordine == 2 ? "b (d1,d0)" : "NESSUNO");
                TraceLine(b);
                if (!ordine)
                    for (k = 0; k < NP; k++)
                        if (d1[k] != d2[k]) {
                            sprintf(b, "ammx: 565 diverso al pixel %lu: argb %08lx, 68k %04x, ammx %04x",
                                    (unsigned long)k, (unsigned long)s[k], d1[k], d2[k]);
                            TraceLine(b);
                            break;
                        }
            }
            CRONO(t68, 1, c_565(s, d1, NP));
            R = am_ripeti(t68);
            CRONO(t68, R, c_565(s, d1, NP));
            if (ordine == 2) CRONO(tam, R, ammx_565b(s, d2, NP / 4));
            else             CRONO(tam, R, ammx_565a(s, d2, NP / 4));
            am_esito(i, VS_AX_565, t68, tam, NP * 4 * R, ordine != 0);
            ammx_righe[i].ripeti = R;
        }
        else ammx_righe[i].nomem = 1, ammx_righe[i].nome_id = VS_AX_565;
        i++;
        am_libera();
    }

    /* 7. piani -> chunky 640x512, 8 piani: chunky_8px (la routine che DOpus
          usa nel visore IFF) contro C2P */
    {
        const int W = 640, H = 512, D = 8;
        const ULONG RB = W / 8, PL = RB * H;
        UBYTE *piani = am_alloc(PL * D), *o1 = am_alloc((ULONG)W * H), *o2 = am_alloc((ULONG)W * H);

        if (piani && o1 && o2) {
            UBYTE *pl[8], *riga[8];
            int p, y;

            am_riempi_caso(piani, PL * D, 7);
            for (p = 0; p < 8; p++) pl[p] = piani + p * PL;
            CRONO(t68, 1, chunky_8px(pl, RB, D, W, H, o1));
            R = am_ripeti(t68);
            CRONO(t68, R, chunky_8px(pl, RB, D, W, H, o1));
            CRONO(tam, R,
                  for (y = 0; y < H; y++) {
                      for (p = 0; p < 8; p++) riga[p] = pl[p] + y * RB;
                      ammx_p2c_riga(riga, o2 + y * W, RB);
                  });
            ok = (memcmp(o1, o2, (size_t)W * H) == 0);
            if (!ok) {
                char b[100];
                for (k = 0; k < (ULONG)W * H && o1[k] == o2[k]; k++) ;
                sprintf(b, "ammx: p2c diverso al pixel %lu: 68k %02x, ammx %02x",
                        (unsigned long)k, o1[k], o2[k]);
                TraceLine(b);
            }
            am_esito(i, VS_AX_P2C, t68, tam, PL * D * R, ok);
            ammx_righe[i].ripeti = R;
        }
        else ammx_righe[i].nomem = 1, ammx_righe[i].nome_id = VS_AX_P2C;
        i++;
        am_libera();
    }

    /* traccia: una riga per lavoro */
    for (k = 0; k < AMMX_LAVORI; k++) {
        struct AmmxRiga *r = &ammx_righe[k];
        char b[160];

        if (!r->fatto) continue;
        sprintf(b, "ammx: %s  x%lu  68k %lu.%lu ms  ammx %lu.%lu ms  %s",
                S(r->nome_id), (unsigned long)r->ripeti,
                (unsigned long)(r->dms_68k / 10), (unsigned long)(r->dms_68k % 10),
                (unsigned long)(r->dms_ammx / 10), (unsigned long)(r->dms_ammx % 10),
                r->uguale ? "uguale" : "DIVERSO");
        TraceLine(b);
    }
    TraceLine("ammx: fine prove");
    ammx_fatto = 1;
    return 1;
}
