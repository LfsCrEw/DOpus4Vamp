/* amigent.h - PORT ADDITION 1.1 (25/11/26), non e' codice originale.
 *
 * Collegamento FACOLTATIVO con amigentd 1.5.0 (porta ARexx "AMIGENT"), il
 * demone che permette a un agente IA (Claude) di guardare e usare l'Amiga.
 * DOpus funziona identico senza amigentd: ogni funzione qui torna 0 e basta.
 *
 * Comandi usati (risposte provate sull'Amiga il 25/11/26):
 *   VERSION -> "amigentd 1.5.0 (21.11.2026)"
 *   CLIENTS -> una riga per collegamento: "tipo<TAB>indirizzo<TAB>id"
 *              (127.0.0.1 = collegamento locale, non conta come agente)
 *   BUSY    -> vuoto = Intuition libera; testo = un menu o un popup la tiene
 *   PAUSE n -> amigentd smette di leggere lo schermo per n secondi
 *   RESUME  -> riprende subito
 *
 * Tempo massimo per ogni domanda: se amigentd non risponde entro ~1 s non lo
 * si interroga piu' fino all'uscita del programma (DOpus non resta appeso).
 */
#ifndef PORT_AMIGENT_H
#define PORT_AMIGENT_H

/* 1 = risposta in out, 0 = amigentd non c'e', -1 = non risponde */
int amigent_cmd(const char *cmd, char *out, int max);

int amigent_presente(void);                       /* porta AMIGENT c'e'?      */
int amigent_versione(char *out, int max);          /* "1.5.0" o ""             */
int amigent_agenti(char *primo_ind, int max);      /* quanti agenti collegati  */
int amigent_occupato(void);                        /* 1 = Intuition bloccata   */
int amigent_aspetta_libero(int decimi);            /* 1 = libero, 0 = scaduto  */
void amigent_pausa(int secondi);                   /* PAUSE (0 = RESUME)       */

#endif
