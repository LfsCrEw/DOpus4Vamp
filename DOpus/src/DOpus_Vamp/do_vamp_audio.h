/* do_vamp_audio.h - PORT ADDITION: pagina Audio del Vampire Center */
#ifndef DO_VAMP_AUDIO_H
#define DO_VAMP_AUDIO_H

void        audio_init(void);
void        audio_fine(void);
int         audio_saga(void);          /* 1 = SAGA (Arne) presente */
const char *audio_info(void);          /* riga di stato              */
/* PORT 1.1: la stessa informazione in righe separate */
const char *audio_chipset(void);       /* "SAGA / Arne" o Paula      */
const char *audio_registri(void);      /* POTGOR e card              */
int audio_ahi_unita0(char *out, int max); /* modo e Hz; 1 = qualita' bassa */
const char *audio_prova(int bit);      /* 8 = audio.device, 16 = AUDx diretti */
/* PORT 1.1.1 (29/11/26) */
ULONG       audio_mappa_canali(void);  /* bit n = canale n acceso       */
const char *audio_bip_canale(int ch, int volpct);   /* bip su Arne ch */
void        audio_prenotati(char *out, int max);     /* registro ArneCanali */
extern void (*audio_durante)(void);   /* chiamata ogni ~100 ms mentre una prova suona */

extern char a_mem[160];
extern char a_esito8[160];
extern char a_esito16[160];

#endif
