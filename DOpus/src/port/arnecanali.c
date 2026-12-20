/* arnecanali.c - PORT 1.1.1 (29/11/26): registro comune dei canali Arne
 * (vedi arnecanali.h). Cerca/crea come registro_canali() di The Arniex. */
#include <exec/types.h>
#include <exec/memory.h>
#include <proto/exec.h>
#include "arnecanali.h"

#define DMACON2R (*(volatile UWORD *)0x00DFF202UL)

static void copia(char *d, const char *s, int max)
{
    int i = 0;
    while (s && s[i] && i < max - 1) { d[i] = s[i]; i++; }
    d[i] = 0;
}

static int uguale(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

static struct ArneCanali *registro(void)
{
    struct ArneCanali *ac;

    Forbid();
    ac = (struct ArneCanali *)FindSemaphore((STRPTR)ARNE_CANALI_NOME);
    if (!ac) {
        /* resta in memoria anche dopo di noi: il nome va copiato nel blocco */
        ac = AllocMem(sizeof(struct ArneCanali) + 16, MEMF_PUBLIC | MEMF_CLEAR);
        if (ac) {
            char *nm = (char *)(ac + 1);
            copia(nm, ARNE_CANALI_NOME, 16);
            ac->ac_Sem.ss_Link.ln_Name = nm;
            ac->ac_Sem.ss_Link.ln_Pri = 0;
            ac->ac_Versione = 1;
            AddSemaphore(&ac->ac_Sem);
        }
    }
    Permit();
    return ac;
}

/* libero per chi: nome vuoto (o gia' nostro) e canale che non suona */
static int libero(struct ArneCanali *ac, int c, const char *chi, UWORD d2)
{
    if (d2 & (UWORD)(1U << (c - 4))) return 0;
    return !ac->ac_Chi[c][0] || uguale(ac->ac_Chi[c], chi);
}

int arne_prenota(int voluto, const char *chi, char *da_chi)
{
    struct ArneCanali *ac = registro();
    UWORD d2;
    int c, scelto = -1;

    if (da_chi) da_chi[0] = 0;
    if (voluto < 4 || voluto > 15) voluto = 15;   /* 4 solo se scelto a mano */
    if (!ac) return voluto;                 /* senza memoria: come prima */

    ObtainSemaphore(&ac->ac_Sem);
    d2 = DMACON2R;
    if (libero(ac, voluto, chi, d2)) scelto = voluto;
    else {
        if (da_chi) copia(da_chi, ac->ac_Chi[voluto], 24);
        for (c = 15; c >= 5; c--)
            if (libero(ac, c, chi, d2)) { scelto = c; break; }
    }
    if (scelto >= 0) copia(ac->ac_Chi[scelto], chi, 24);
    ReleaseSemaphore(&ac->ac_Sem);
    return scelto;
}

void arne_libera(int canale, const char *chi)
{
    struct ArneCanali *ac;

    if (canale < 0 || canale > 15) return;
    Forbid();
    ac = (struct ArneCanali *)FindSemaphore((STRPTR)ARNE_CANALI_NOME);
    Permit();
    if (!ac) return;
    ObtainSemaphore(&ac->ac_Sem);
    if (uguale(ac->ac_Chi[canale], chi)) ac->ac_Chi[canale][0] = 0;
    ReleaseSemaphore(&ac->ac_Sem);
}

void arne_chi(int canale, char *out)
{
    struct ArneCanali *ac;

    out[0] = 0;
    if (canale < 0 || canale > 15) return;
    Forbid();
    ac = (struct ArneCanali *)FindSemaphore((STRPTR)ARNE_CANALI_NOME);
    Permit();
    if (!ac) return;
    ObtainSemaphoreShared(&ac->ac_Sem);
    copia(out, ac->ac_Chi[canale], 24);
    ReleaseSemaphore(&ac->ac_Sem);
}
