/* ifwin.h - PORT ADDITION (non e' codice originale)
 *
 * Il visore IFF del 1992 apre uno SCHERMO suo (iffload.c: OpenScreenTagList con
 * SA_BitMap) e una finestra senza bordi grande quanto lo schermo: nel 1992
 * aveva senso (palette tutta per l'immagine, scroll senza copie).
 *
 * Su una macchina con schermo RTG (Workbench in 15/16/24/32 bit, cioe' ogni
 * Vampire) conviene il contrario: una FINESTRA sul Workbench, colori veri,
 * niente cambio di schermo, immagine dove si sta lavorando.
 */
#ifndef PROGRAM_IFWIN_H
#define PROGRAM_IFWIN_H

#include <exec/types.h>
#include <graphics/gfx.h>
#include <intuition/screens.h>

/* 1 = questa macchina puo' mostrare le immagini in finestra: schermo
   truecolor (>= 15 bit) e Picasso96API disponibile. */
int ifwin_possibile(struct Screen *scr);

/* Scelta dell'utente, scritta dalla scheda "Immagine" del Vampire Center
   (ENV:DOpusSchermoImmagini): 1 = finestra sul Workbench (predefinito),
   0 = schermo dedicato del 1992. */
int ifwin_finestra_preferita(void);

/* Mostra l'immagine gia' decodificata nei piani di bm, sulla finestra aperta
   sullo schermo scr (quello del Workbench).
     nome     nome da mettere nel titolo della finestra
     cmap     i colori CMAP dell'IFF (3 byte per colore), NULL se manca
     ncol     quanti colori ci sono in cmap
     ehb      1 = EXTRA_HALFBRITE: i colori 32..63 sono la meta' dei primi 32
     idx/tot  "3 di 15" quando DOpus mostra piu' file con SHOW (0/0 = uno solo)
   Ritorna 1 se l'immagine e' stata mostrata (e la finestra chiusa dall'utente),
   0 se non si e' potuto: in quel caso il chiamante prosegue con lo schermo
   dedicato, come nel 1992. */
int ifwin_mostra(struct Screen *scr, const char *nome, const struct BitMap *bm,
                 int w, int h, int depth, const UBYTE *cmap, int ncol, int ehb,
                 int ham, int idx, int tot);

/* PORT (11/11/26 sera): `ham` = 0, 6 (HAM6) o 8 (HAM8) nella chiamata sopra.
   E per gli ILBM truecolor (24 o 32 piani, senza palette), che una struct
   BitMap non puo' contenere: si passa il BODY cosi' com'e' nel file. */
/* PORT (13/11/26): immagini non IFF con datatypes.library */
int ifwin_mostra_datatype(struct Screen *scr, const char *nome, int idx, int tot);
/* PORT 1.1.1: lo stesso su uno schermo suo (scelta "schermo dedicato") */
/* PORT 1.1.2: a schermo pieno; attesa = decimi di secondo, 0 = finche' si vuole */
int ifwin_mostra_datatype_schermo(const char *nome, int idx, int tot, int attesa);
/* PORT 1.1.2: sfondo nero dello Show multiplo, nel modo del Workbench (o NULL) */
struct Screen *ifwin_schermo_nero(void);
int ifwin_mostra_profonda(struct Screen *scr, const char *nome,
                          const UBYTE *body, ULONG bodylen, int w, int h,
                          int depth, int comp, int masking, int idx, int tot);

#endif
