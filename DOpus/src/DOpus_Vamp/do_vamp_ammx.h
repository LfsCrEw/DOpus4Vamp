/* do_vamp_ammx.h - PORT ADDITION 1.1 (25/11/26): pagina AMMX */
#ifndef DO_VAMP_AMMX_H
#define DO_VAMP_AMMX_H

#define AMMX_LAVORI 9

struct AmmxRiga {
    int   nome_id;      /* stringa VS_AX_* */
    ULONG dms_68k;      /* decimi di ms per TUTTE le ripetizioni */
    ULONG dms_ammx;
    ULONG byte;         /* byte trattati in tutto (per i MB/s) */
    ULONG ripeti;
    int   uguale;       /* 1 = stesso risultato byte per byte */
    int   fatto, nomem;
};

extern struct AmmxRiga ammx_righe[AMMX_LAVORI];
extern int ammx_fatto;

int ammx_presente(void);
int ammx_prova_tutto(void);

#endif
