/*
 * PORT (13/11/26): "Aminet Edition".
 *
 * Compilato con -DDOPUS_AMINET (./build-gcc.sh con EDIZIONE=AMINET) il
 * programma mostra un requester che invita a passare dall'Apollo Vampire
 * Lair: all'avvio e poi ogni 10 minuti, solo con DOpus fermo (nessuna
 * operazione in corso) e la sua finestra attiva. Mai all'uscita.
 * Nessuna funzione viene tolta. Senza -DDOPUS_AMINET questo file non genera
 * codice e il programma e' la Full Edition.
 *
 * Il testo e l'intervallo stanno solo qui.
 */

#include "dopus.h"

#ifdef DOPUS_AMINET

#ifndef AMINET_INTERVALLO
#define AMINET_INTERVALLO   (10*60)     /* secondi; -DAMINET_INTERVALLO=30 per provarlo */
#endif

#define AMINET_URL "https://apollo-vampire-lair.com/"

static const char aminet_testo[]=
    "Directory Opus 4 Vampire Edition 1.0.1 - Aminet Edition\n\n"
    "Thank you for using DOpus Vampire Aminet Edition!\n\n"
    "Please join  " AMINET_URL "\n"
    "to get the Full Edition and access to a growing library\n"
    "of Apollo V4 software, created by passionate Apollo V4\n"
    "developers in their free time. Help us support them!";

static ULONG aminet_ultimo;     /* secondi dell'ultimo requester, 0 = mai */

static ULONG aminet_adesso(void)
{
    struct DateStamp ds;

    DateStamp(&ds);
    return((ULONG)ds.ds_Days*86400+(ULONG)ds.ds_Minute*60+ds.ds_Tick/TICKS_PER_SECOND);
}

/* openurl.library (standard su Amiga, apre il browser preferito):
   URL_OpenA(url,tags) all'offset -30. Niente header esterni. */
#include <inline/macros.h>
#define URL_OpenA(url,tags) \
    LP2(0x1e,ULONG,URL_OpenA,STRPTR,url,a0,struct TagItem *,tags,a1,,OpenURLBase)

static void aminet_mostra(void)
{
    struct Library *OpenURLBase;

    if (!Window || status_iconified) return;
    /* con openurl.library un pulsante apre il sito; senza, solo Continue */
    if ((OpenURLBase=OpenLibrary("openurl.library",1))) {
        if (simplerequest((char *)aminet_testo,"Visit the Lair",
                globstring[STR_CONTINUE],NULL)==1)
            URL_OpenA((STRPTR)AMINET_URL,NULL);
        CloseLibrary(OpenURLBase);
    }
    else simplerequest((char *)aminet_testo,globstring[STR_CONTINUE],NULL);
    aminet_ultimo=aminet_adesso();
}

/* Chiamata una volta, a finestra aperta, prima del ciclo principale. */
void aminet_avvio(void)
{
    aminet_mostra();
}

/* Chiamata dal ciclo principale (doidcmp.c) prima di ogni Wait, cioe' con
   DOpus fermo: mai durante un'operazione. */
void aminet_controlla(void)
{
    ULONG ora=aminet_adesso();

    /* ora<aminet_ultimo: l'orologio e' stato spostato indietro */
    if (aminet_ultimo && ora>=aminet_ultimo && ora-aminet_ultimo<AMINET_INTERVALLO)
        return;
    aminet_mostra();
}

#endif /* DOPUS_AMINET */
