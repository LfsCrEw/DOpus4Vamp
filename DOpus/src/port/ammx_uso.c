/* ammx_uso.c - PORT ADDITION 1.1 (25/11/26), vedi ammx_uso.h.
 *
 * Regole (Scoperte-Amiga, vampire-v4.md): l'AMMX gira sotto Forbid (sul 3.9
 * le meta' alte dei registri D non sono salvate ai cambi di task), a pezzi
 * piccoli perche' il Forbid duri poco; le code (byte che non fanno un
 * blocco da 8) le fa il C.
 */
#include <exec/types.h>
#include <exec/execbase.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include "ammx_uso.h"

extern struct ExecBase *SysBase;

extern void ammx_scambia16_k(const UBYTE *s, UBYTE *d, ULONG nquad);   /* ammx080.asm */
extern void ammx_segno8_k(const UBYTE *s, UBYTE *d, ULONG nquad);
extern void ammx_p2c_riga(UBYTE *piani[8], UBYTE *out, ULONG ngruppi);

#define PEZZO 65536UL           /* byte per ogni Forbid */

int ammx_c_e(void)
{
    return (SysBase->AttnFlags & (1 << 10)) != 0;
}

int ammx_flussi_impostati(void)
{
    char b[12];
    LONG n = GetVar((CONST_STRPTR)"DOpusAMMX", (STRPTR)b, sizeof(b) - 1, 0);
    int v = 0, i;

    if (n <= 0) return AMMX_TUTTI;
    for (i = 0; i < n && b[i] >= '0' && b[i] <= '9'; i++) v = v * 10 + (b[i] - '0');
    return v & AMMX_TUTTI;
}

int ammx_flussi(void)
{
#ifdef DOPUS_AMINET
    return 0;                    /* edizione Aminet: AMMX spento */
#else
    return ammx_c_e() ? ammx_flussi_impostati() : 0;
#endif
}

void ammx_scambia16(const UBYTE *s, UBYTE *d, ULONG nbyte)
{
    nbyte &= ~1UL;
    if (ammx_flussi() & AMMX_AUDIO) {
        while (nbyte >= 8) {
            ULONG n = (nbyte > PEZZO) ? PEZZO : (nbyte & ~7UL);
            Forbid();
            ammx_scambia16_k(s, d, n / 8);
            Permit();
            s += n; d += n; nbyte -= n;
        }
    }
    while (nbyte) { d[0] = s[1]; d[1] = s[0]; s += 2; d += 2; nbyte -= 2; }
}

void ammx_segno8(const UBYTE *s, UBYTE *d, ULONG nbyte)
{
    if (ammx_flussi() & AMMX_AUDIO) {
        while (nbyte >= 8) {
            ULONG n = (nbyte > PEZZO) ? PEZZO : (nbyte & ~7UL);
            Forbid();
            ammx_segno8_k(s, d, n / 8);
            Permit();
            s += n; d += n; nbyte -= n;
        }
    }
    while (nbyte--) *d++ = (UBYTE)(*s++ - 128);
}

int ammx_p2c(UBYTE *piani[8], ULONG rowbytes, int depth, int w, int h, UBYTE *out)
{
    UBYTE *zeri, *riga = NULL, *pl[8];
    ULONG ng = ((ULONG)w + 7) / 8;
    int p, y, coda = (w & 7) != 0;

    if (!(ammx_flussi() & AMMX_VISORE) || depth < 1 || depth > 8 || w < 8 || h < 1)
        return 0;
    if (ng > rowbytes) return 0;
    if (!(zeri = AllocMem(rowbytes, MEMF_ANY | MEMF_CLEAR))) return 0;
    if (coda && !(riga = AllocMem(ng * 8, MEMF_ANY))) { FreeMem(zeri, rowbytes); return 0; }

    for (y = 0; y < h; y++) {
        for (p = 0; p < 8; p++)
            pl[p] = (p < depth && piani[p]) ? piani[p] + (ULONG)y * rowbytes : zeri;
        Forbid();
        ammx_p2c_riga(pl, coda ? riga : out + (ULONG)y * w, ng);
        Permit();
        if (coda) CopyMem(riga, out + (ULONG)y * w, (ULONG)w);
    }
    if (riga) FreeMem(riga, ng * 8);
    FreeMem(zeri, rowbytes);
    return 1;
}
