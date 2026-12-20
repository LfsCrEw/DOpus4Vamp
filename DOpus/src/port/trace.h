/* trace.h - PORT ADDITION (non e' codice originale)
 *
 * Un solo meccanismo di traccia per tutti i binari di DOpus.
 *
 *   ENV:DOpusTrace       0 = spento (DEFAULT) | 1 = anomalie | 2 = verboso
 *   ENV:DOpusTracePath   cartella dei file (default "PROGDIR:", dalla 1.1)
 *   ENV:DOpusTraceDove   F file, S cavo seriale, G scatola di Guardia (default F)
 *
 * Ogni programma chiama una volta TraceInit("nome") all'avvio; il file e'
 * "<path><nome>.trace". Si apre/scrive/chiude A OGNI RIGA: cosi' il file
 * resta completo anche se il programma muore (e' cosi' che sono stati
 * trovati il falso errore "traccia 40" e il crash di DOpus_Icon).
 * A livello 0 non viene fatto NESSUN accesso al disco.
 */
#ifndef DOPUS_TRACE_H
#define DOPUS_TRACE_H

void  TraceInit(const char *name);        /* una volta sola, all'avvio */
int   TraceLevel(void);                   /* 0 = spento */
const char *TraceFileName(void);          /* percorso del file, "" se spento */

void  TraceLine(const char *msg);         /* msg + a capo */
void  TraceRaw(const char *msg);          /* msg cosi' com'e' (niente a capo) */
void  TraceVerboseLine(const char *msg);  /* solo a livello 2 */
void  TraceReset(void);                   /* azzera il file e riscrive l'intestazione */
void  TraceHex(const char *label, unsigned long v);

#endif
