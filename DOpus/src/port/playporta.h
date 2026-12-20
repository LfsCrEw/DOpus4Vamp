/* playporta.h - PORT 1.1.2 (20/12/26): messaggi da DOpus al player.
 * Il messaggio e' un blocco AllocVec(MEMF_PUBLIC) che DIVENTA DEL PLAYER: lo
 * libera lui, nessuna risposta. DOpus cosi' non aspetta mai. */
#ifndef PLAYPORTA_H
#define PLAYPORTA_H
#include <exec/ports.h>

#define PLAY_PORTA   "DOpus_Play"
#define PLAY_MAGIA   0x504C4159UL       /* 'PLAY' */

#define PLAY_SUONA     1        /* lista nuova con questo file, e via */
#define PLAY_AGGIUNGI  2        /* in coda alla lista */
#define PLAY_LASCIA    3        /* lo schermo `schermo` si chiude: vai sul Workbench */

struct PlayMsg {
    struct Message m;
    ULONG magia;
    UWORD cmd;
    UWORD loop;                 /* LoopPlay: la lista ricomincia */
    UWORD penne;                /* 1 = fg/bg/shine/shadow valgono */
    UBYTE fg, bg, shine, shadow;
    char  schermo[64];          /* schermo pubblico di DOpus */
    char  path[512];
};
#endif
