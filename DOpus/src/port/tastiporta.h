/* tastiporta.h - PORT 1.1.5 (26/12/26): DOpus <-> modulo DOpus_Tasti
 * (pannelli di pulsanti in finestre a parte).
 *
 * DOpus -> modulo: struct TastiMsg alla porta "DOpus_Tasti.n" (n = numero di
 *   questo DOpus). Blocco AllocVec(MEMF_PUBLIC) che DIVENTA DEL MODULO: lo
 *   libera lui, nessuna risposta, DOpus non aspetta mai (come playporta.h).
 * modulo -> DOpus: struct DOpusMessage (dopusmessage.h) con comando
 *   DOPUSMSG_TASTI e data = struct TastiBus, alla porta DOPUS.n. DOpus lo
 *   serve in rexx_dispatch() nel proprio task e risponde sempre. */
#ifndef TASTIPORTA_H
#define TASTIPORTA_H
#include <exec/ports.h>
#include <dos/dos.h>

#define TASTI_PORTA   "DOpus_Tasti."
#define TASTI_MAGIA   0x54415354UL      /* 'TAST' */

/* TastiMsg.cmd */
#define TASTI_APRI      1       /* apri il pannello `nome` ("" = quello di serie) */
#define TASTI_AVVIO     2       /* apri i pannelli segnati "apri con DOpus" */
#define TASTI_MOSTRA    3       /* DOpus ha (di nuovo) la finestra: schermo e penne */
#define TASTI_NASCONDI  4       /* DOpus chiude la finestra: togli le finestre */
#define TASTI_ESCI      5       /* DOpus esce */
#define TASTI_LASCIA    7       /* `file` trascinato dalle liste su `win`, a x,y */
#define TASTI_ICONA     6       /* DOpus diventa un'icona: restano i pannelli "fuori" */

#define TASTI_RESTA     8       /* aspetta qualche secondo: arriva un comando dell'agente */
#define TASTI_AGENTE    9       /* struct TastiAgente, da DOpusCmd: a questo si RISPONDE */

struct TastiMsg {
    struct Message m;
    ULONG magia;
    UWORD cmd;
    UBYTE penne[16];            /* i 16 colori di DOpus sullo schermo `schermo` */
    UBYTE fg, bg, shine, shadow;
    char  porta[20];            /* porta di questo DOpus: "DOPUS.1" */
    char  schermo[64];
    char  nome[32];             /* pannello */
    struct Window *win;         /* TASTI_LASCIA (solo da confrontare) */
    WORD  x, y, molti;          /* molti: nelle caselle vuote, senza chiedere */
    char  file[256];
};

/* comando dell'agente (DOpusCmd panels / panel ...). I primi tre campi come in
   TastiMsg; resta di chi lo manda e torna con ReplyMsg() */
struct TastiAgente {
    struct Message m;
    ULONG magia;
    UWORD cmd;
    UWORD n;                    /* quanti argomenti */
    char *arg[8];
    char *out;                  /* risposta: testo inglese, una riga per dato */
    ULONG max;
};

/* un pulsante, come nelle bancate di DOpus */
#define TASTO_NOME  40
#define TASTO_FUNC  256
struct TastoDati {
    char  nome[TASTO_NOME];
    char  func[TASTO_FUNC];     /* "*Copy", "C:List {f}", "*All||*Copy" ... */
    LONG  which, stack;         /* FLAG_... di dopus/config.h */
    UBYTE key, qual;            /* 0xff = nessun tasto */
    signed char type, pri, delay;
    UBYTE fpen, bpen;
    UBYTE angolo;               /* colore dell'angolino: 0 = automatico, se no penna + 1 (solo clic sinistro) */
};

#define DOPUSMSG_TASTI  13      /* DOpusMessage.command (6..12: dopus/agent.h) */

/* TastiBus.op */
#define TB_ESEGUI   1           /* esegui `uno` */
#define TB_BANCO    2           /* copia in `tab` la bancata mostrata */
#define TB_ESPORTA  3           /* aggiunge una bancata con `tab` */
#define TB_COMANDI  4           /* nomi dei comandi interni in `buf`, uno per riga */

#define TB_NO        0          /* rifiutato */
#define TB_FATTO     1
#define TB_OCCUPATO  2          /* DOpus sta facendo altro */

#define TASTI_BANCO 84          /* GADCOUNT: 42 clic sinistro + 42 clic destro */

struct TastiBus {
    ULONG  magia;
    UWORD  op;
    WORD   esito;
    struct DateStamp ora;       /* un clic vecchio non si esegue piu' */
    struct TastoDati uno;
    struct TastoDati *tab;      /* TASTI_BANCO voci */
    char  *buf;
    ULONG  buflen;
    char   file[256];           /* TB_ESEGUI: file lasciato sul pulsante, o "" */
};
#endif
