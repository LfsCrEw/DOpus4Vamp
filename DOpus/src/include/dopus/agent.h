/* agent.h - PORT ADDITION (11/11/26): "bus" per pilotare/osservare DOpus
 *
 * Perche' esiste: da fuori (ARexx) si possono gia' LANCIARE tutte le funzioni
 * di DOpus, ma non si puo' **vedere** lo stato (lister, selezione, cartella,
 * requester aperti) ne' sapere **quando** una funzione ha finito. Senza queste
 * due cose ogni prova diventa: clicco, aspetto, guardo uno screenshot e spero.
 *
 * Come funziona: nessun potere speciale e nessuna struttura toccata da fuori.
 * Il chiamante (C:DOpusCmd) manda un `struct DOpusMessage` alla porta ARexx di
 * DOpus, esattamente come fa DOpus_Print con DOPUSMSG_GETNEXTFILE; DOpus lo
 * serve in `rexx_dispatch()` **nel proprio task** (Program/rexx.c) e riempie la
 * struttura di risposta. Cosi' non c'e' rientranza, non c'e' polling e i
 * comandi si serializzano da soli con il resto di DOpus.
 *
 * Regola: qui dentro SOLO lettura. Le modifiche di stato (rename, delete,
 * config) verranno dopo, con dry-run e journal.
 */
#ifndef DOPUS_AGENT_H
#define DOPUS_AGENT_H

#include <exec/types.h>

/* 2 (12/11/26): coda ordinata dei comandi, numeri di sequenza, cd, active */
#define AGENT_VERSION   2

/* codici di comando (in DOpusMessage.command); 3,4,5 sono gia' usati */
#define DOPUSMSG_AGENT_STATUS   6
#define DOPUSMSG_AGENT_LIST     7

/* ------------------------------------------------------------ STATUS */
struct AgentStatus {
    ULONG  version;             /* AGENT_VERSION */
    LONG   active_window;       /* 0 = sinistra, 1 = destra */
    LONG   busy;                /* STATUS_BUSY (funzione in corso) */
    LONG   requester;           /* 1 = un requester e' attaccato alla finestra */
    LONG   iconified;
    LONG   entries[2];          /* voci nel lister */
    LONG   filesel[2];          /* voci selezionate */
    LONG   bytestot[2];         /* somma delle dimensioni */
    char   dir[2][256];         /* cartella mostrata */
    char   dopusver[32];        /* es. "4.16 Vampire Edition 1.0" (str_version_string) */
    char   lastfunc[64];        /* ultima funzione lanciata dal bus */
    LONG   libver, librev;      /* dopus4vamp.library */
    /* AGENT_VERSION 2: la coda del bus (busy vale 1 anche finche' c'e' qualcosa
       in coda o in esecuzione: waitidle aspetta davvero la fine) */
    LONG   queued;              /* comandi in coda + quello in esecuzione */
    ULONG  seq_done;            /* numero dell'ultimo comando FINITO */
    ULONG  seq_last;            /* numero dell'ultimo comando accodato */
};

/* -------------------------------------------------------------- LIST */
/* Il chiamante passa un buffer suo (MEMF_PUBLIC); DOpus lo riempie con una
   riga di testo per voce:  "T|dimensione|selezionata|nome\n"
   T = D (cartella)  F (file)  ? (altro: device, archivio, ...) */
struct AgentList {
    LONG   win;                 /* 0/1 */
    LONG   only_selected;       /* 1 = solo le voci selezionate */
    ULONG  buflen;              /* dimensione del buffer */
    char  *buf;                 /* dove scrivere (fornito dal chiamante) */
    LONG   count;               /* quante voci sono state scritte */
    LONG   truncated;           /* 1 = il buffer si e' riempito */
};

/* ---------------------------------------------------- SELECT / FUNC */
#define DOPUSMSG_AGENT_SELECT   8
#define DOPUSMSG_AGENT_FUNC     9

/* selezione per nome: name="*" = tutte, altrimenti nome esatto (case-insensitive) */
struct AgentSelect {
    LONG  win;
    LONG  deselect;             /* 1 = deseleziona invece di selezionare */
    LONG  all;                  /* 1 = tutte le voci */
    char  name[64];
    LONG  count;                /* voci toccate */
};

/* eseguire una funzione come la lancerebbe un pulsante ("*Read", "*Show", ...) */
struct AgentFunc {
    char  func[96];
    LONG  started;
    ULONG seq;                  /* v2: numero in coda (0 = coda piena / rifiutato) */
};

/* --------------------------------------------- CHIUDI VISORI */
#define DOPUSMSG_AGENT_CLOSEVIEWERS 10

struct AgentClose {
    LONG closed;                /* quante finestre di visore sono state chiuse */
};

/* ------------------------------------------- v2: CD e ACTIVE (in coda) */
#define DOPUSMSG_AGENT_CD       11
#define DOPUSMSG_AGENT_ACTIVE   12

/* leggere una cartella in un pannello (come il trascinamento sulla finestra) */
struct AgentCd {
    LONG  win;
    char  path[256];
    ULONG seq;                  /* 0 = rifiutato */
};

/* rendere attivo un pannello senza il "toggle" di *OtherWindow */
struct AgentActive {
    LONG  win;
    ULONG seq;
};

#endif /* DOPUS_AGENT_H */
