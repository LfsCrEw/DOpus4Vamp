/* pip.h - PORT ADDITION (11/11/26)
 *
 * SAGA PiP: una finestra RGB565 sovrapposta allo schermo dalla logica video
 * del core 68080. Non e' un layer di Intuition: il rettangolo vive sopra il
 * framebuffer, non lo tocca e non chiede ridisegni. Da qui due cose che con
 * Intuition costano molto:
 *
 *   - "trasparenza viva": i pixel del buffer che valgono $F81F lasciano vedere
 *     lo schermo vero sotto (source key del core), non una copia catturata;
 *   - costo CPU bassissimo: si scrive solo il rettangolo, non serve convertire
 *     nella profondita' dello schermo ne' ridisegnare le finestre.
 *
 * Fatto verificato su V4SA (core 12556): funziona anche su schermo RTG a 24
 * bit; richiede core >= 11900, larghezza multipla di 32 px, buffer e righe
 * allineati a 64 byte, modulo (offset 0x12) a zero.
 *
 * Uso tipico:
 *     if (!pip_open(scr, 2, x, y, 320, 96)) { ... pip_errore() ... }
 *     for (;;) { UBYTE *b = pip_back(); ...disegna...; pip_present(); }
 *     pip_close();
 *
 * Regola: MAI liberare i buffer prima di pip_close() (ferma il DMA e aspetta
 * un campo video). I registri PiP sono write-only: chi altro li usa non si
 * puo' rilevare ne' ripristinare, per questo c'e' un semaforo di prestito.
 */
#ifndef PORT_PIP_H
#define PORT_PIP_H

#include <exec/types.h>

struct Screen;

#define PIP_UNIT1  1
#define PIP_UNIT2  2

/* chiave di trasparenza del core (RGB565): il pixel di questo colore mostra
   lo schermo sottostante. Per un pixel "quasi chiave" usare 0xF81E. */
#define PIP_CHIAVE  0xF81Fu

/* apre il rettangolo. 1 = ok, 0 = errore (motivo in pip_errore()).
 * w DEVE essere multiplo di 32; x,y sono relativi all'angolo dello schermo. */
int      pip_open(struct Screen *scr, int unit, int x, int y, int w, int h);

/* buffer posteriore da riempire (RGB565, riga per riga) */
UBYTE   *pip_back(void);
ULONG    pip_stride(void);

/* mostra il buffer appena disegnato al prossimo VBlank (niente tearing) */
int      pip_present(void);

/* sposta/ridimensiona senza riaprire (il rettangolo si muove subito) */
int      pip_move(int x, int y);

/* accende/spegne la chiave di trasparenza ($F81F) */
void     pip_key(int on);

/* correzione di allineamento in pixel (su questa macchina +16, -1) */
void     pip_offsets(int dx, int dy);

void     pip_close(void);

int      pip_aperto(void);
int      pip_core(void);          /* revisione del core letta all'apertura */
ULONG    pip_campo(void);         /* contatore VBlank (per i tempi) */
const char *pip_errore(void);

#endif
