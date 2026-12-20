/* gui1992.h - PORT ADDITION (11/11/26)
 *
 * Un piccolo strato per fare finestre di modulo "in stile DOpus 4": requester
 * sulla finestra di DOpus, gadget e testi della libreria del 1992.
 *
 * PERCHE' ESISTE: le regole di questa GUI le abbiamo pagate una per una
 * (rb_widthfine in PIXEL, casella di spunta 26x11 px fissa, RO_Text non
 * disegnato sulle spunte, cancellare solo le celle scritte...). Metterle in un
 * file solo vuol dire non ripagarle nel Vampire Center e in ogni modulo nuovo.
 *
 * Uso minimo:
 *
 *     if (!gui_apri("MioModulo", 80, 26, porta)) return 0;
 *     gui_sezione(1, 1, 78, 8, "Dati");          prima dei gadget
 *     gui_campo(3, 3, 17, "Modulo:", "0.1");
 *     gui_gadget(mie_tags, N);                    dopo le sezioni
 *     ... gui_refresh(); disegna(); ...
 *     while (!uscita) { m = gui_msg(); ...; gui_attendi(); }
 *     gui_chiudi();                               SEMPRE
 */
#ifndef GUI1992_H
#define GUI1992_H

#include <exec/types.h>
#include <intuition/intuition.h>
#include <dopus/dopusbase.h>      /* definisce DOpusListView, serve a requesters.h */
#include <dopus/requesters.h>

extern struct DOpusBase *DOpusBase;     /* definita in gui1992.c */

#define GUI_MAX_GADGET 24

/* apre DOpus + il requester centrato sulla sua finestra. 1 = ok.
 * `porta` e' il nome della porta ("DOPUS.1" se NULL). */
int   gui_apri(const char *titolo, int larg_car, int alt_car, const char *porta);
int   gui_attiva(void);
struct Window *gui_finestra(void);
void  gui_chiudi(void);
void  gui_led(int col, int riga, int acceso);   /* PORT 1.1: LED verde/rosso */
void  gui_cornice(int col, int riga, int larg, int alt, const char *titolo); /* PORT 1.1: riquadro dentro una pagina */
void  gui_pulisci_area(int col, int riga, int larg, int alt);

/* riquadro di sezione; `titolo` viene scritto a cavallo della cornice.
 * Va chiamata PRIMA di gui_gadget() (i bordi entrano nella lista oggetti). */
void  gui_sezione(int col, int riga, int larg, int alt, const char *titolo);

/* testo: riga e colonna in caratteri */
void  gui_testo(int col, int riga, const char *s, int grassetto);

/* come gui_testo, ma con correzione verticale (dy, pixel) e bonifica di
 * `cancella` celle (per i campi che cambiano lunghezza). */
void  gui_testo_esteso(int col, int riga, const char *s, int grassetto,
                       int dy, int cancella);

/* riga "Etichetta:   valore" con etichetta in grassetto */
void  gui_campo(int riga, int col_etich, int col_val,
                const char *etichetta, const char *valore);

/* spunta + etichetta + stato + nota. La casella e' 26x11 px: usare righe
 * distanti DUE caratteri, altrimenti si sovrappongono. */
void  gui_spunta(int riga, int col_casella, int col_etich, int col_stato,
                 const char *etichetta, int stato, const char *nota);

/* gadget: si passano le tag list gia' pronte (RO_Type/OBJECT_GADGET/...).
 * 1 = tutti creati; i puntatori restano accessibili con gui_gadget_n(). */
int   gui_gadget(struct TagItem *tags[], int n);
struct Gadget *gui_gadget_n(int i);
void  gui_gadget_stato(int i, int selezionato);   /* GFLG_SELECTED + refresh */

void  gui_refresh(void);          /* RefreshRequesterObject di tutto */
void  gui_ridisegna(void);        /* BeginRefresh + refresh + EndRefresh */

struct IntuiMessage *gui_msg(void);
void  gui_reply(struct IntuiMessage *m);
void  gui_attendi(void);          /* Wait sulla porta della finestra */

/* ======================================================================
 * v2 (11/11/26) - regole prese da DockAwesome, nello stile del 1992
 * ====================================================================== */

/* MISURE DAL FONT, NON A OCCHIO: larghezza vera di un testo nel font del
 * requester, e quante colonne-carattere occupa (arrotondato per eccesso). */
int   gui_larghezza_px(const char *s);
int   gui_colonne(const char *s);

/* colonna dei valori per un gruppo di etichette: col_etich + la piu' larga
 * + 2 colonne di respiro. `etichette` termina con NULL. */
int   gui_colonna_valori(int col_etich, const char *etichette[]);

/* come gui_campo, ma la bonifica del valore e' `larg_val` colonne (il campo
 * piu' largo che puo' comparire li', non la lunghezza attuale). */
void  gui_campo_largo(int riga, int col_etich, int col_val,
                      const char *etichetta, const char *valore, int larg_val);

/* titolo di una sezione gia' creata (0 = la prima): si ridisegna subito */
void  gui_sezione_titolo(int i, const char *titolo);

/* STATO OCCUPATO: puntatore a orologio + lo stato nel titolo della finestra.
 * NULL ripristina puntatore e titolo e SCARTA i clic arrivati nel frattempo
 * (un utente impaziente non deve rilanciare la stessa misura tre volte). */
void  gui_occupato(const char *stato);

/* SCORCIATOIE: un tasto (lettera, maiuscole = minuscole) preme un gadget.
 * Il testo del gadget puo' avere "_" davanti alla lettera: la libreria la
 * sottolinea da se'. Per le spunte il tasto inverte anche lo stato. */
void  gui_tasto(int gadget_idx, char tasto);

/* EVENTI NORMALIZZATI (come dock_ui_poll): non blocca, risponde sempre al
 * messaggio di Intuition, 0 = coda vuota. ESC e il gadget di chiusura danno
 * GUI_EV_CHIUDI; il ridisegno della finestra lo fa gui1992 e poi lo segnala
 * con GUI_EV_RIDISEGNA perche' il modulo riscriva i suoi testi. */
#define GUI_EV_NESSUNO    0
#define GUI_EV_GADGET     1        /* ev->id = GadgetID */
#define GUI_EV_CHIUDI     2
#define GUI_EV_RIDISEGNA  3
#define GUI_EV_TASTO      4        /* ev->tasto = tasto senza scorciatoia */

struct GuiEvento {
    int tipo;
    int id;
    int tasto;
};

int   gui_evento(struct GuiEvento *ev);

/* GADGET DI PAGINA (per i centri a piu' pagine, come ConfigOpus del 1992):
 * si creano TUTTI una volta, dopo gui_gadget(), ma restano fuori dalla
 * finestra; gui_mostra_pagina() toglie quelli della pagina vecchia
 * (RemoveGList + cancellazione della loro area) e mette quelli della nuova
 * (AddGadgets della libreria: cornice + etichetta con "_" sottolineato).
 * Le tag NON devono avere RO_Text: l'etichetta la passa `testi[]`, perche'
 * RefreshRequesterObject disegnerebbe i testi anche dei gadget nascosti.
 * Non e' il RemoveGList vietato: quello era durante NEWSIZE. */
#define GUI_MAX_GADGET_PAG 32

int   gui_gadget_pagina(int pagina, struct TagItem *tags[], const char *testi[], int n);
void  gui_mostra_pagina(int pagina);
void  gui_ridisegna_gadget_pagina(void);    /* dopo aver ripulito i testi della pagina */
struct Gadget *gui_gadget_id(int gadget_id);   /* cerca fra fissi e di pagina */
void  gui_tasto_pagina(int gadget_id, char tasto);

#endif
