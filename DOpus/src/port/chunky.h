/* chunky.h - PORT ADDITION (non e' codice originale)
 *
 * Da un'immagine a PIANI (il formato in cui il decoder IFF del 1992 lascia i
 * dati) a un byte per pixel, cioe' l'indice di colore.
 *
 * Serve a due programmi e per questo sta qui, una volta sola:
 *   - il Vampire Center (pagina Immagine): applica poi la palette e produce
 *     RGB565, il formato dello schermo SAGA;
 *   - il visore a finestra (Program/ifwin.c): passa gli indici a
 *     p96WritePixelArray insieme alla palette dell'immagine, cosi' sullo
 *     schermo RTG del Workbench i colori sono quelli veri dell'IFF.
 */
#ifndef PORT_CHUNKY_H
#define PORT_CHUNKY_H

#include <exec/types.h>
#include <graphics/gfx.h>

/* Un pixel per volta: otto letture di piano per pixel. E' il modo del codice
   1992 (che pero' in piu' chiamava la conversione di palette a OGNI pixel).
   Resta come termine di paragone per le misure. */
void chunky_1px(UBYTE *plane[8], ULONG rowbytes, int depth, int w, int h, UBYTE *out);

/* Otto pixel per volta: si legge un byte di piano per piano (ottica
   sequenziale) e da quelli si ricavano gli otto indici. Misurato 5,2x piu'
   veloce del precedente su 640x512x8 (266 ms contro 1381 ms). */
void chunky_8px(UBYTE *plane[8], ULONG rowbytes, int depth, int w, int h, UBYTE *out);

/* Comodita': da un BitMap gia' decodificato. rowbytes deve essere lo stesso
   passo con cui readpic() ha scritto, cioe' ((w+15)/16)*2. */
void chunky_da_bitmap(const struct BitMap *bm, ULONG rowbytes, int w, int h, UBYTE *out);

/* Tabella di palette RGB (3 byte per voce) -> 256 voci RGB565. Con
   evita_chiave si sostituisce $F81F (chiave di trasparenza del PiP) con $F81E. */
void chunky_pal565(const UBYTE *cmap, int ncol, UWORD *pal, int evita_chiave);

/* Indici -> RGB565, due pixel per volta (store a 32 bit). */
void chunky_indici_565(const UBYTE *idx, UWORD *dst, ULONG n, const UWORD *pal);

/* Riga y dei piani -> riga RGB565, senza buffer intermedio di indici.
   E' la strada del visore su SAGA PiP. */
void chunky_riga_565(UBYTE *plane[8], ULONG rowbytes, int depth, int w, int y,
                     UWORD *dst, const UWORD *pal);

#endif
