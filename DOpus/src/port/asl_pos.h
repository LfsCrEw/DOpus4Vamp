/*
 * asl_pos.h - PORT 1.1 (26/11/26): le finestre ASL (scelta file/cartella/
 * font) si riaprono dove e grandi come l'utente le ha lasciate.
 * Richiesta utente 16/11: si aprivano in alto e piccolissime.
 *
 * ENV:/ENVARC:<nome> = "sinistra alto larghezza altezza". Senza variabile:
 * 2/3 dello schermo, al centro. Valori sempre tenuti dentro lo schermo.
 * Uso:  AslRequest(req, asl_pos_tags("DOpusASL", finestra));
 *       asl_pos_salva("DOpusASL", fr->fr_LeftEdge, fr->fr_TopEdge, fr->fr_Width, fr->fr_Height);
 * Solo funzioni statiche: si include in libreria e programmi (DOS + Intuition
 * aperti dal chiamante). Usa ASLFR_Initial* = ASL_LeftEdge ecc. (stessi numeri,
 * validi anche per i font: ASLFO_Initial*).
 */
#ifndef ASL_POS_H
#define ASL_POS_H

#include <libraries/asl.h>
#include <intuition/screens.h>

static struct TagItem asl_pos_t[5];

static long asl_pos_num(const char **p)
{
    long v = 0;
    while (**p == ' ') (*p)++;
    while (**p >= '0' && **p <= '9') { v = v * 10 + (**p - '0'); (*p)++; }
    return v;
}

static struct TagItem *asl_pos_tags(const char *nome, struct Window *w)
{
    char path[48], b[48];
    const char *p = b;
    long l = -1, t = -1, lar = 0, alt = 0, n;
    long sw = 640, sh = 256;
    struct Screen *s = w ? w->WScreen : NULL;
    BPTR f;

    if (s) { sw = s->Width; sh = s->Height; }
    strcpy(path, "ENV:"); strcat(path, nome);
    if ((f = Open((CONST_STRPTR)path, MODE_OLDFILE))) {
        n = Read(f, b, sizeof(b) - 1);
        Close(f);
        if (n > 0) {
            b[n] = 0;
            l = asl_pos_num(&p); t = asl_pos_num(&p);
            lar = asl_pos_num(&p); alt = asl_pos_num(&p);
        }
    }
    if (lar < 200 || alt < 120) {                       /* predefinito */
        lar = sw * 2 / 3; if (lar > 520) lar = 520;
        alt = sh * 2 / 3;
        l = (sw - lar) / 2; t = (sh - alt) / 2;
    }
    if (lar > sw) lar = sw;
    if (alt > sh) alt = sh;
    if (l < 0 || l + lar > sw) l = (sw - lar) / 2;
    if (t < 0 || t + alt > sh) t = (sh - alt) / 2;

    asl_pos_t[0].ti_Tag = ASL_LeftEdge; asl_pos_t[0].ti_Data = (ULONG)l;
    asl_pos_t[1].ti_Tag = ASL_TopEdge;  asl_pos_t[1].ti_Data = (ULONG)t;
    asl_pos_t[2].ti_Tag = ASL_Width;    asl_pos_t[2].ti_Data = (ULONG)lar;
    asl_pos_t[3].ti_Tag = ASL_Height;   asl_pos_t[3].ti_Data = (ULONG)alt;
    asl_pos_t[4].ti_Tag = TAG_DONE;     asl_pos_t[4].ti_Data = 0;
    return asl_pos_t;
}

static void asl_pos_scrivi(const char *disp, const char *nome, const char *val)
{
    char path[48];
    BPTR f;

    strcpy(path, disp); strcat(path, nome);
    if ((f = Open((CONST_STRPTR)path, MODE_NEWFILE))) { Write(f, (APTR)val, strlen(val)); Close(f); }
}

static void asl_pos_salva(const char *nome, long l, long t, long lar, long alt)
{
    char b[48], *p = b;
    long v[4];
    int i;

    if (lar < 200 || alt < 120) return;
    v[0] = l; v[1] = t; v[2] = lar; v[3] = alt;
    for (i = 0; i < 4; i++) {                           /* niente sprintf: %d di amiga.lib e' a 16 bit */
        char tmp[12]; int k = 0;
        long x = v[i] < 0 ? 0 : v[i];
        do { tmp[k++] = (char)('0' + x % 10); x /= 10; } while (x && k < 11);
        while (k) *p++ = tmp[--k];
        *p++ = (i < 3) ? ' ' : 0;
    }
    asl_pos_scrivi("ENV:", nome, b);
    asl_pos_scrivi("ENVARC:", nome, b);
}

#endif
