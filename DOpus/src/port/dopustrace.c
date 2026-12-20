/* dopustrace.c - PORT ADDITION (non e' codice originale)
 *
 * Nome storico delle tracce del programma principale: ora sono solo un
 * strato sottile su port/trace.c (traccia unica, spenta di default).
 * Il livello si accende con ENV:DOpusTrace (0 spento, 1 anomalie,
 * 2 verboso) e il file e' T:dopus.trace, non piu' un percorso di sviluppo.
 */
#include <exec/types.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include "trace.h"

/* azzera il file: una traccia per ogni avvio, senza mescolare le esecuzioni */
void dtrace_reset(void)
{
    TraceReset();
}

void dtrace(const char *msg)
{
    TraceRaw(msg);
}

/* riga "etichetta 00000000": per vedere i valori veri */
void dtracehex(const char *label, ULONG v)
{
    TraceHex(label, (unsigned long)v);
}
