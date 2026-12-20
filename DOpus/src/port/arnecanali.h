/* arnecanali.h - PORT 1.1.1 (29/11/26): registro comune dei canali Arne
 *
 * Semaforo pubblico di Exec "ArneCanali", lo stesso di The Arniex
 * (TheArniex/Sorgenti/arniex.h: la struttura DEVE restare identica).
 * ac_Chi[n] = nome di chi tiene il canale n, "" = libero. Chi non lo trova
 * lo crea (AllocMem PUBLIC|CLEAR, mai liberato, nome copiato nel blocco).
 * Regole comuni (accordo con The Arniex 41.14):
 *  - prenotare: ObtainSemaphore, ac_Chi[n] vuoto E bit di DMACON2R spento,
 *    scrivere il nome, ReleaseSemaphore;
 *  - liberare: svuotare il nome solo se e' ancora il nostro;
 *  - AHI (arne.audio) usa il canale 0, ApolloPlay il 4: non si toccano.
 */
#ifndef ARNECANALI_H
#define ARNECANALI_H

#include <exec/semaphores.h>

#define ARNE_CANALI_NOME  "ArneCanali"
struct ArneCanali {
    struct SignalSemaphore ac_Sem;
    UWORD  ac_Versione;         /* 1 */
    UWORD  ac_Pad;
    char   ac_Chi[16][24];      /* chi usa il canale n ("" = libero) */
};

#define ARNE_CHI_DOPUS  "DOpus4Vamp"

/* Prenota il canale `voluto` (4..15, il 4 solo se scelto a mano) per `chi`; se e' preso (da un altro
   nome o perche' suona) cerca dal 15 in giu' fino al 5. Ritorna il canale
   prenotato, -1 se non ce n'e' uno libero. Se il voluto era preso, in
   *da_chi (se non NULL, almeno 24 byte) c'e' il nome di chi lo tiene
   ("" se stava solo suonando). */
int  arne_prenota(int voluto, const char *chi, char *da_chi);

/* Libera il canale, solo se e' ancora di `chi`. */
void arne_libera(int canale, const char *chi);

/* Copia in out (>= 24 byte) chi tiene il canale; "" = nessuno. */
void arne_chi(int canale, char *out);

#endif
