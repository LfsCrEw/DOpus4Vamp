/* gui1992.c - PORT ADDITION (11/11/26)
 *
 * Strato comune per le finestre dei moduli in stile DOpus 4 (vedi gui1992.h).
 * Qui vive TUTTO quello che abbiamo imparato pagandolo sul campo:
 *
 *  1. la VisInfo arriva da DOpus (DOPUSMSG_GETVIS): penne, font e finestra;
 *  2. fill_out_req lega il requester alla finestra di DOpus e lo centra;
 *  3. rb_widthfine / rb_heightfine sono PIXEL in piu', non caratteri;
 *  4. i testi si cancellano SOLO nelle celle che si scrivono: cancellare
 *     blocchi lascia rettangoli visibili, EraseRect usa il fondo del layer
 *     (grigio chiaro) ed e' peggio;
 *  5. i titoli stanno A CAVALLO della cornice e la interrompono;
 *  6. la casella di spunta e' 26x11 px fissi e il pulsante 12 px: servono due
 *     righe di font per gadget, altrimenti la riga sotto taglia quella sopra;
 *  7. le spunte vanno allineate alle preferenze vere con GFLG_SELECTED.
 */
#include "gui1992.h"

#include <exec/exec.h>
#include <exec/memory.h>
#include <exec/ports.h>
#include <dos/dos.h>
#include <intuition/intuitionbase.h>
#include <intuition/screens.h>
#include <proto/all.h>
#include <proto/dopus.h>
#include <dopus/dopusmessage.h>
#include <string.h>

#include "trace.h"
#include "vloc.h"

struct DOpusBase *DOpusBase;

struct Library *GuiAslBase = NULL;

static struct RequesterBase gui_req;
static struct VisInfo       gui_vis;
static struct Window       *gui_win = NULL;
static struct Gadget       *gui_gad[GUI_MAX_GADGET + 1];
static int                  gui_ngad = 0;

static void gui_ntasti_azzera(void);     /* v2: scorciatoie e stato occupato */
static void disegna_gadget_pagina(int add);

/* Le cornici le ridisegna RefreshRequesterObject: se il titolo fosse scritto
 * una volta sola all'apertura, la cornice ci finirebbe SOPRA (difetto visto
 * dal vivo nella v0.8). Per questo i titoli si ricordano e si riscrivono dopo
 * ogni refresh. */
#define GUI_MAX_SEZ 8
static struct { int col, riga; char txt[48]; } gui_sez[GUI_MAX_SEZ];
static int gui_nsez = 0;

/* ---------------------------------------------------------------- il bus */
#include "busporta.h"

static int gui_bus_vis(char *porta, struct VisInfo *vis)
{
    struct DOpusMessage msg;
    struct MsgPort *p, *risposta;
    int esito = 0;

    if (!(risposta = CreateMsgPort())) return 0;

    msg.msg.mn_Node.ln_Type = NT_MESSAGE;
    msg.msg.mn_Node.ln_Name = NULL;
    msg.msg.mn_ReplyPort    = risposta;
    msg.msg.mn_Length       = (UWORD)sizeof(struct DOpusMessage);
    msg.command = DOPUSMSG_GETVIS;
    msg.data    = (APTR)vis;

    /* FindPort e PutMsg dentro Forbid: la porta di DOpus non puo' sparire
       fra le due chiamate */
    Forbid();
    if (!(p = FindPort((CONST_STRPTR)porta))) {
        Permit();
        DeleteMsgPort(risposta);
        return 0;
    }
    PutMsg(p, (struct Message *)&msg);
    Permit();
    WaitPort(risposta);
    if (GetMsg(risposta)) esito = 1;
    DeleteMsgPort(risposta);
    return esito;
}

static void gui_vis_info(struct VisInfo *vis, char *porta)
{
    vis->vi_fg = 1; vis->vi_bg = 0; vis->vi_shine = 2; vis->vi_shadow = 1;
    vis->vi_font = NULL; vis->vi_screen = NULL;
    vis->vi_stringcol[0] = 1; vis->vi_stringcol[1] = 0;
    vis->vi_activestringcol[0] = 1; vis->vi_activestringcol[1] = 0;
    vis->vi_flags = VISF_WINDOW;
    vis->vi_language = NULL;

    if (!gui_bus_vis(porta, vis)) {
        struct Screen *pub = LockPubScreen(NULL);

        if (pub) {
            struct DrawInfo *dri = GetScreenDrawInfo(pub);

            if (dri) {
                vis->vi_fg = dri->dri_Pens[TEXTPEN];
                vis->vi_bg = dri->dri_Pens[BACKGROUNDPEN];
                vis->vi_shine = dri->dri_Pens[SHINEPEN];
                vis->vi_shadow = dri->dri_Pens[SHADOWPEN];
                FreeScreenDrawInfo(pub, dri);
            }
            UnlockPubScreen(NULL, pub);
        }
    }
}

static void gui_fill_req(struct RequesterBase *req, struct VisInfo *vis)
{
    req->rb_fg = vis->vi_fg;
    req->rb_bg = vis->vi_bg;
    req->rb_shine = vis->vi_shine;
    req->rb_shadow = vis->vi_shadow;
    req->rb_font = vis->vi_font;
    req->rb_flags &= ~RBF_WINDOWCENTER;
    if (vis->vi_screen) {
        if (vis->vi_flags & VISF_WINDOW) {
            req->rb_screen = ((struct Window *)vis->vi_screen)->WScreen;
            req->rb_window = (struct Window *)vis->vi_screen;
            req->rb_flags |= RBF_WINDOWCENTER;
        }
        else req->rb_screen = vis->vi_screen;
    }
    else req->rb_screen = NULL;
}

/* ------------------------------------------------------------- apertura */
int gui_apri(const char *titolo, int larg_car, int alt_car, const char *porta)
{
    char nomeporta[32];

    if (!DOpusBase) DOpusBase = (struct DOpusBase *)OpenLibrary((STRPTR)"dopus4vamp.library", 0);
    if (!DOpusBase) return 0;

    IntuitionBase = DOpusBase->IntuitionBase;
    GfxBase = DOpusBase->GfxBase;

    if (porta && porta[0]) { strncpy(nomeporta, porta, 31); nomeporta[31] = 0; }
    else bus_trova_porta(nomeporta);     /* PORT 1.1.2: non trovata = "" */

    gui_vis_info(&gui_vis, nomeporta);

    memset(&gui_req, 0, sizeof(gui_req));
    gui_req.rb_width = (short)larg_car;
    gui_req.rb_height = (short)alt_car;
    gui_req.rb_widthfine = 0;          /* PIXEL, non caratteri! */
    gui_req.rb_heightfine = 0;
    gui_req.rb_leftoffset = 7;
    gui_req.rb_topoffset = 4;
    gui_req.rb_flags = 0;
    gui_fill_req(&gui_req, &gui_vis);

    gui_req.rb_flags |= RBF_BORDERS | RBF_CLOSEGAD;
    gui_req.rb_title = (char *)titolo;
    gui_req.rb_idcmpflags = IDCMP_GADGETUP | IDCMP_CLOSEWINDOW | IDCMP_VANILLAKEY |
                            IDCMP_REFRESHWINDOW | IDCMP_MOUSEBUTTONS;

    {
    struct TextFont *font_orig = gui_req.rb_font;

    if (!(gui_win = OpenRequester(&gui_req))) {
        TraceLine("gui1992: il requester non entra (provo senza bordi)");
        /* PORT (12/11/26): anche quando fallisce, OpenRequester (Library/
           requesters.c) alloca PrivateData in rb_memory e puo' aprire topaz
           (RBP_CLOSEFONT): il secondo tentativo azzerava rb_memory e riapriva
           il font, perdendo l'uno e l'altro. Si chiude e si riparte dal font
           di prima. */
        CloseRequester(&gui_req);
        gui_req.rb_privateflags &= ~RBP_CLOSEFONT;
        gui_req.rb_font = font_orig;
        gui_req.rb_flags = (gui_req.rb_flags & ~(RBF_BORDERS | RBF_CLOSEGAD)) | RBF_WINDOWCENTER;
        gui_req.rb_title = NULL;
        if (!(gui_win = OpenRequester(&gui_req))) {
            TraceLine("gui1992: il requester non si apre: schermo troppo piccolo per la griglia");
            CloseRequester(&gui_req);
            return 0;
        }
    }
    }

    gui_ngad = 0;
    gui_nsez = 0;
    gui_ntasti_azzera();
    gui_gad[0] = NULL;
    return 1;
}

int   gui_attiva(void)            { return (gui_win != NULL); }
struct Window *gui_finestra(void) { return gui_win; }

/* PORT 1.1 (25/11/26): "LED" verde/rosso (pagina AMMX). Le penne si
   chiedono allo schermo una volta sola (ObtainBestPen, graphics V39) e si
   restituiscono alla chiusura. Se lo schermo non ha colori liberi resta la
   differenza di forma: pieno = acceso, vuoto = spento. */
static LONG gui_led_pen[2] = { -1, -1 };     /* 0 rosso, 1 verde */
static struct ColorMap *gui_led_cm = NULL;

static void gui_led_libera(void)
{
    int i;

    if (!gui_led_cm) return;
    for (i = 0; i < 2; i++)
        if (gui_led_pen[i] >= 0) { ReleasePen(gui_led_cm, (ULONG)gui_led_pen[i]); gui_led_pen[i] = -1; }
    gui_led_cm = NULL;
}

void gui_led(int col, int riga, int acceso)
{
    struct RastPort *r;
    int x, y, w, h, pen;

    if (!gui_win) return;
    r = gui_win->RPort;
    if (!gui_led_cm && GfxBase->LibNode.lib_Version >= 39) {
        static struct TagItem t[] = { {OBP_Precision, PRECISION_GUI}, {TAG_DONE, 0} };

        gui_led_cm = gui_win->WScreen->ViewPort.ColorMap;
        gui_led_pen[0] = ObtainBestPenA(gui_led_cm, 0xEEEEEEEE, 0x22222222, 0x22222222, t);
        gui_led_pen[1] = ObtainBestPenA(gui_led_cm, 0x11111111, 0xDDDDDDDD, 0x33333333, t);
    }
    w = r->Font->tf_XSize * 2;
    h = r->Font->tf_YSize - 2;
    x = gui_req.rb_leftoffset + gui_win->BorderLeft + col * r->Font->tf_XSize;
    y = gui_req.rb_topoffset + gui_win->BorderTop + riga * r->Font->tf_YSize + 1;
    pen = gui_led_pen[acceso ? 1 : 0];

    SetAPen(r, gui_req.rb_bg);
    RectFill(r, x, y, x + w - 1, y + h - 1);
    if (pen >= 0) {
        SetAPen(r, (ULONG)pen);
        RectFill(r, x + 1, y + 1, x + w - 2, y + h - 2);
    }
    else if (acceso) {
        SetAPen(r, gui_req.rb_fg);
        RectFill(r, x + 1, y + 1, x + w - 2, y + h - 2);
    }
    SetAPen(r, gui_req.rb_fg);              /* contorno */
    Move(r, x, y); Draw(r, x + w - 1, y); Draw(r, x + w - 1, y + h - 1);
    Draw(r, x, y + h - 1); Draw(r, x, y);
}

void gui_chiudi(void)
{
    if (!gui_win) return;
    gui_led_libera();
    ClearPointer(gui_win);
    CloseRequester(&gui_req);       /* senza questo DOpus resta bloccato */
    gui_win = NULL;
    gui_ngad = 0;
}

/* ---------------------------------------------------------- primitivi */
static struct RastPort *rp(void) { return gui_win->RPort; }
static int chw(void) { return rp()->Font->tf_XSize; }
static int chh(void) { return rp()->Font->tf_YSize; }

static int px(int col)  { return gui_req.rb_leftoffset + gui_win->BorderLeft + col * chw(); }
static int py(int riga) { return gui_req.rb_topoffset + gui_win->BorderTop + riga * chh(); }

void gui_testo_esteso(int col, int riga, const char *s, int grassetto, int dy, int cancella)
{
    struct RastPort *r = rp();
    int x = px(col), y = py(riga), len = (int)strlen(s);

    /* v2: mai scrivere oltre le celle bonificate (il testo uscirebbe dal
       riquadro, visto dal vivo nel Vampire Center 0.4) */
    if (cancella > 0 && len > cancella) len = cancella;

    /* bonifica SOLO le celle che stiamo per scrivere */
    /* PORT (12/11/26): con cancella == 0 il RectFill avrebbe xmax < xmin
       (non definito su OS3) */
    if (cancella > 0) {
        SetAPen(r, gui_req.rb_bg);
        RectFill(r, x, y, x + cancella * chw() - 1, y + chh() - 1);
    }

    SetAPen(r, gui_req.rb_fg);
    Move(r, x, y + r->Font->tf_Baseline + dy);
    Text(r, (CONST_STRPTR)s, (WORD)len);
    if (grassetto) {                        /* grassetto: seconda passata a +1 px */
        Move(r, x + 1, y + r->Font->tf_Baseline + dy);
        Text(r, (CONST_STRPTR)s, (WORD)len);
    }
}

void gui_testo(int col, int riga, const char *s, int grassetto)
{
    gui_testo_esteso(col, riga, s, grassetto, 0, (int)strlen(s));
}

void gui_campo(int riga, int col_etich, int col_val, const char *etichetta, const char *valore)
{
    gui_testo_esteso(col_etich, riga, etichetta, 1, 0, (int)strlen(etichetta));
    gui_testo_esteso(col_val, riga, valore, 0, 0, 60);
}

void gui_spunta(int riga, int col_casella, int col_etich, int col_stato,
                const char *etichetta, int stato, const char *nota)
{
    /* +2 px: la casella e' alta 11 px, il font 8: senza correzione il testo
       resta appoggiato in cima alla casella */
    gui_testo_esteso(col_etich, riga, etichetta, 0, 2, 12);
    gui_testo_esteso(col_stato, riga, stato ? S(VS_GUI_ON) : S(VS_GUI_OFF), stato, 2, 9);
    if (nota) gui_testo_esteso(col_stato + 10, riga, nota, 0, 2, 46);
    (void)col_casella;
}

void gui_sezione(int col, int riga, int larg, int alt, const char *titolo)
{
    struct RastPort *r = rp();
    int x = px(col), y = py(riga);
    struct TagItem tags[8];

    tags[0].ti_Tag = RO_Type;        tags[0].ti_Data = OBJECT_BORDER;
    tags[1].ti_Tag = RO_BorderType;  tags[1].ti_Data = BORDER_NORMAL;
    tags[2].ti_Tag = RO_Left;        tags[2].ti_Data = (ULONG)col;
    tags[3].ti_Tag = RO_Top;         tags[3].ti_Data = (ULONG)riga;
    tags[4].ti_Tag = RO_Width;       tags[4].ti_Data = (ULONG)larg;
    tags[5].ti_Tag = RO_Height;      tags[5].ti_Data = (ULONG)alt;
    tags[6].ti_Tag = TAG_END;        tags[6].ti_Data = 0;

    (void)r; (void)x; (void)y;
    AddRequesterObject(&gui_req, tags);

    if (titolo && titolo[0] && gui_nsez < GUI_MAX_SEZ) {
        int i = 0;

        gui_sez[gui_nsez].col = col;
        gui_sez[gui_nsez].riga = riga;
        while (titolo[i] && i < (int)sizeof(gui_sez[0].txt) - 1) { gui_sez[gui_nsez].txt[i] = titolo[i]; i++; }
        gui_sez[gui_nsez].txt[i] = 0;
        gui_nsez++;
    }
}

/* titolo a cavallo della cornice: prima si cancella il tratto di bordo, poi si
   scrive in grassetto (due passate a +1 px) */
static void disegna_titolo(int col, int riga, const char *titolo)
{
    struct RastPort *r = rp();
    int x = px(col), y = py(riga);
    int dy = -3;

    SetAPen(r, gui_req.rb_bg);
    RectFill(r, x - chw(), y - (chh() / 2) + 1,
                x + (int)strlen(titolo) * chw() + chw() - 1,
                y + chh() + 1);
    SetAPen(r, gui_req.rb_fg);
    Move(r, x, y + r->Font->tf_Baseline + dy);
    Text(r, (CONST_STRPTR)titolo, (WORD)strlen(titolo));
    Move(r, x + 1, y + r->Font->tf_Baseline + dy);
    Text(r, (CONST_STRPTR)titolo, (WORD)strlen(titolo));
}

/* -------------------------------------------------------------- gadget */
int gui_gadget(struct TagItem *tags[], int n)
{
    int g;
    struct Gadget *nuovo, *ultimo = NULL, *primo = NULL;

    for (g = 0; g < n && g < GUI_MAX_GADGET; g++) {
        if (!(nuovo = (struct Gadget *)AddRequesterObject(&gui_req, tags[g]))) return 0;
        if (ultimo) ultimo->NextGadget = nuovo;
        else primo = nuovo;
        ultimo = nuovo;
        gui_gad[g] = nuovo;
    }
    gui_gad[g] = NULL;
    gui_ngad = g;

    if (primo)
        AddGadgets(gui_req.rb_window, primo, NULL, gui_ngad,
                   gui_req.rb_shine, gui_req.rb_shadow, 1);
    gui_win = gui_req.rb_window;
    return 1;
}

struct Gadget *gui_gadget_n(int i)
{
    if (i < 0 || i >= gui_ngad) return NULL;
    return gui_gad[i];
}

void gui_gadget_stato(int i, int selezionato)
{
    struct Gadget *g = gui_gadget_n(i);

    if (!g) return;
    if (selezionato) g->Flags |= GFLG_SELECTED;
    else             g->Flags &= ~GFLG_SELECTED;
}

void gui_refresh(void)
{
    int i;

    RefreshRequesterObject(&gui_req, NULL);
    if (gui_ngad) RefreshGList(gui_gad[0], gui_win, NULL, gui_ngad);

    for (i = 0; i < gui_nsez; i++)
        disegna_titolo(gui_sez[i].col, gui_sez[i].riga, gui_sez[i].txt);
    disegna_gadget_pagina(0);       /* v2: cornici ed etichette della pagina */
}

/* ---------------------------------------------------------------- ciclo */
struct IntuiMessage *gui_msg(void)
{
    return (struct IntuiMessage *)GetMsg(gui_win->UserPort);
}

void gui_reply(struct IntuiMessage *m)
{
    ReplyMsg((struct Message *)m);
}

void gui_ridisegna(void)
{
    BeginRefresh(gui_win);
    gui_refresh();
    EndRefresh(gui_win, TRUE);
}

void gui_attendi(void)
{
    if (gui_win) Wait(1L << gui_win->UserPort->mp_SigBit);
}

/* =====================================================================
 * v2 (11/11/26): regole prese da DockAwesome
 * ===================================================================== */

int gui_larghezza_px(const char *s)
{
    int n = 0;
    const char *p;

    if (!gui_win || !s) return 0;
    /* "_" non si vede: la libreria lo toglie e sottolinea la lettera dopo */
    for (p = s; *p; p++) if (*p != '_') n++;
    if (n == (int)strlen(s))
        return (int)TextLength(rp(), (CONST_STRPTR)s, (UWORD)n);
    {
        char b[96];
        int i = 0;

        for (p = s; *p && i < (int)sizeof(b) - 1; p++) if (*p != '_') b[i++] = *p;
        b[i] = 0;
        return (int)TextLength(rp(), (CONST_STRPTR)b, (UWORD)i);
    }
}

int gui_colonne(const char *s)
{
    int w = gui_larghezza_px(s), c = chw();

    if (c <= 0) return 0;
    return (w + c - 1) / c;
}

int gui_colonna_valori(int col_etich, const char *etichette[])
{
    int i, max = 0, c;

    for (i = 0; etichette && etichette[i]; i++) {
        /* +1: il grassetto e' una seconda passata a +1 px */
        c = (gui_larghezza_px(etichette[i]) + 1 + chw() - 1) / chw();
        if (c > max) max = c;
    }
    return col_etich + max + 2;
}

void gui_campo_largo(int riga, int col_etich, int col_val,
                     const char *etichetta, const char *valore, int larg_val)
{
    gui_testo_esteso(col_etich, riga, etichetta, 1, 0, (int)strlen(etichetta));
    gui_testo_esteso(col_val, riga, valore, 0, 0, larg_val);
}

void gui_sezione_titolo(int i, const char *titolo)
{
    int k = 0, vecchio;

    if (i < 0 || i >= gui_nsez || !titolo) return;
    vecchio = (int)strlen(gui_sez[i].txt);
    while (titolo[k] && k < (int)sizeof(gui_sez[0].txt) - 1) { gui_sez[i].txt[k] = titolo[k]; k++; }
    gui_sez[i].txt[k] = 0;
    if (!gui_win) return;

    /* il titolo vecchio poteva essere piu' lungo: la cornice ridisegnata NON
       cancella il testo (visto dal vivo: "Audio na"). Si cancella prima la
       stessa area che occupava il titolo vecchio, poi cornice, poi titolo. */
    if (vecchio > k) {
        struct RastPort *r = rp();
        int x = px(gui_sez[i].col), y = py(gui_sez[i].riga);

        SetAPen(r, gui_req.rb_bg);
        RectFill(r, x - chw(), y - (chh() / 2) + 1,
                    x + vecchio * chw() + chw() - 1, y + chh() + 1);
        RefreshRequesterObject(&gui_req, NULL);
        if (gui_ngad) RefreshGList(gui_gad[0], gui_win, NULL, gui_ngad);
    }
    disegna_titolo(gui_sez[i].col, gui_sez[i].riga, gui_sez[i].txt);
}

/* ------------------------------------------------------- stato occupato */
static char gui_titolo_orig[80];
static int  gui_busy = 0;
static int  gui_ridisegno_pendente = 0;

void gui_occupato(const char *stato)
{
    struct TagItem t[2];

    if (!gui_win) return;

    if (stato) {
        if (!gui_busy) {
            const char *o = gui_req.rb_title ? gui_req.rb_title : "";

            strncpy(gui_titolo_orig, o, sizeof(gui_titolo_orig) - 1);
            gui_titolo_orig[sizeof(gui_titolo_orig) - 1] = 0;
        }
        gui_busy = 1;
        t[0].ti_Tag = WA_BusyPointer; t[0].ti_Data = TRUE;
        t[1].ti_Tag = TAG_DONE;       t[1].ti_Data = 0;
        SetWindowPointerA(gui_win, t);
        SetWindowTitles(gui_win, (STRPTR)stato, (STRPTR)-1);
        return;
    }

    if (!gui_busy) return;
    gui_busy = 0;
    t[0].ti_Tag = TAG_DONE; t[0].ti_Data = 0;
    SetWindowPointerA(gui_win, t);
    SetWindowTitles(gui_win, (STRPTR)gui_titolo_orig, (STRPTR)-1);

    /* clic e tasti arrivati durante il lavoro: via. Il ridisegno no: si
       ricorda e lo si segnala al prossimo gui_evento(). */
    {
        struct IntuiMessage *m;

        while ((m = gui_msg())) {
            if (m->Class == IDCMP_REFRESHWINDOW) gui_ridisegno_pendente = 1;
            gui_reply(m);
        }
        if (gui_ridisegno_pendente) gui_ridisegna();
    }
}

/* ------------------------------------------------------- gadget di pagina */
static struct Gadget *gui_pg[GUI_MAX_GADGET_PAG];
static const char    *gui_pg_txt[GUI_MAX_GADGET_PAG];
static int            gui_pg_pag[GUI_MAX_GADGET_PAG];
static int            gui_npg = 0;
static int            gui_pag_vista = -1;     /* pagina i cui gadget sono nella finestra */

int gui_gadget_pagina(int pagina, struct TagItem *tags[], const char *testi[], int n)
{
    int g;
    struct Gadget *nuovo;

    if (!gui_win) return 0;
    for (g = 0; g < n; g++) {
        if (gui_npg >= GUI_MAX_GADGET_PAG) return 0;
        if (!(nuovo = (struct Gadget *)AddRequesterObject(&gui_req, tags[g]))) return 0;
        nuovo->NextGadget = NULL;
        gui_pg[gui_npg] = nuovo;
        gui_pg_txt[gui_npg] = testi ? testi[g] : NULL;
        gui_pg_pag[gui_npg] = pagina;
        gui_npg++;
    }
    return 1;
}

/* catena dei gadget della pagina `p`; ritorna il primo, *n quanti, e prepara
   i testi nell'ordine giusto per AddGadgets.
   PORT (12/11/26): i NextGadget si riscrivono SOLO se ricostruisci != 0, cioe'
   quando i gadget sono staccati dalla finestra (prima di AddGadgets). Se sono
   gia' agganciati (refresh, RemoveGList) la catena c'e' gia' ed e' contigua:
   riscriverla metteva NextGadget = NULL sull'ultimo e tagliava fuori i gadget
   aggiunti dopo gui_mostra_pagina(). */
static struct Gadget *catena_pagina(int p, int *n, char **testi, int ricostruisci)
{
    struct Gadget *primo = NULL, *ultimo = NULL;
    int i;

    *n = 0;
    for (i = 0; i < gui_npg; i++) {
        if (gui_pg_pag[i] != p) continue;
        if (ricostruisci && ultimo) ultimo->NextGadget = gui_pg[i];
        if (!primo) primo = gui_pg[i];
        ultimo = gui_pg[i];
        if (ricostruisci) ultimo->NextGadget = NULL;
        testi[*n] = (char *)(gui_pg_txt[i] ? gui_pg_txt[i] : "");
        (*n)++;
    }
    testi[*n] = NULL;
    return primo;
}

/* disegna cornici ed etichette dei gadget mostrati (add = 1 li aggiunge) */
static void disegna_gadget_pagina(int add)
{
    char *testi[GUI_MAX_GADGET_PAG + 1];
    struct Gadget *primo;
    int n;

    if (gui_pag_vista < 0) return;
    if (!(primo = catena_pagina(gui_pag_vista, &n, testi, add)) || !n) return;
    SetAPen(rp(), gui_req.rb_fg);
    SetBPen(rp(), gui_req.rb_bg);
    AddGadgets(gui_win, primo, testi, n, gui_req.rb_shine, gui_req.rb_shadow, add);
    RefreshGList(primo, gui_win, NULL, n);
}

void gui_mostra_pagina(int pagina)
{
    char *testi[GUI_MAX_GADGET_PAG + 1];
    struct Gadget *primo, *g;
    int n, i;

    if (!gui_win || pagina == gui_pag_vista) return;

    /* via quelli della pagina vecchia, e la loro area torna fondo */
    if (gui_pag_vista >= 0 && (primo = catena_pagina(gui_pag_vista, &n, testi, 0)) && n) {
        RemoveGList(gui_win, primo, n);
        SetAPen(rp(), gui_req.rb_bg);
        for (i = 0, g = primo; i < n && g; i++, g = g->NextGadget)
            RectFill(rp(), g->LeftEdge, g->TopEdge,
                     g->LeftEdge + g->Width - 1, g->TopEdge + g->Height - 1);
    }
    gui_pag_vista = pagina;
    disegna_gadget_pagina(1);
}

void gui_ridisegna_gadget_pagina(void) { if (gui_win) disegna_gadget_pagina(0); }

struct Gadget *gui_gadget_id(int gadget_id)
{
    int i;

    for (i = 0; i < gui_ngad; i++)
        if (gui_gad[i] && (int)gui_gad[i]->GadgetID == gadget_id) return gui_gad[i];
    for (i = 0; i < gui_npg; i++)
        if ((int)gui_pg[i]->GadgetID == gadget_id) return gui_pg[i];
    return NULL;
}

static int pagina_di(struct Gadget *g)
{
    int i;

    for (i = 0; i < gui_npg; i++) if (gui_pg[i] == g) return gui_pg_pag[i];
    return -1;      /* gadget fisso */
}

/* ------------------------------------------------------------ scorciatoie */
#define GUI_MAX_TASTI 48
static struct { struct Gadget *g; char tasto; } gui_tasti[GUI_MAX_TASTI];
static int gui_ntasti = 0;

static void gui_ntasti_azzera(void)
{
    gui_ntasti = 0;
    gui_busy = 0;
    gui_ridisegno_pendente = 0;
    gui_npg = 0;
    gui_pag_vista = -1;
}

static char minuscola(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }

static void aggiungi_tasto(struct Gadget *g, char tasto)
{
    int i;

    if (!g) return;
    tasto = minuscola(tasto);
    for (i = 0; i < gui_ntasti; i++)
        if (gui_tasti[i].g == g) { gui_tasti[i].tasto = tasto; return; }
    if (gui_ntasti >= GUI_MAX_TASTI) return;
    gui_tasti[gui_ntasti].g = g;
    gui_tasti[gui_ntasti].tasto = tasto;
    gui_ntasti++;
}

void gui_tasto(int gadget_idx, char tasto)       { aggiungi_tasto(gui_gadget_n(gadget_idx), tasto); }
void gui_tasto_pagina(int gadget_id, char tasto) { aggiungi_tasto(gui_gadget_id(gadget_id), tasto); }

/* ---------------------------------------------------------------- eventi */
int gui_evento(struct GuiEvento *ev)
{
    struct IntuiMessage *m;
    ULONG classe;
    UWORD codice;
    int id = -1, i;

    ev->tipo = GUI_EV_NESSUNO; ev->id = -1; ev->tasto = 0;
    if (!gui_win) return 0;

    if (gui_ridisegno_pendente) {
        gui_ridisegno_pendente = 0;
        ev->tipo = GUI_EV_RIDISEGNA;
        return 1;
    }

    while ((m = gui_msg())) {
        classe = m->Class;
        codice = m->Code;
        if (classe == IDCMP_GADGETUP && m->IAddress)
            id = (int)((struct Gadget *)m->IAddress)->GadgetID;
        gui_reply(m);

        switch (classe) {
            case IDCMP_REFRESHWINDOW:
                gui_ridisegna();
                ev->tipo = GUI_EV_RIDISEGNA;
                return 1;

            case IDCMP_GADGETUP:
                ev->tipo = GUI_EV_GADGET;
                ev->id = id;
                return 1;

            case IDCMP_CLOSEWINDOW:
                ev->tipo = GUI_EV_CHIUDI;
                return 1;

            case IDCMP_VANILLAKEY:
                if (codice == 0x1b) { ev->tipo = GUI_EV_CHIUDI; return 1; }
                for (i = 0; i < gui_ntasti; i++) {
                    struct Gadget *g = gui_tasti[i].g;
                    int pag;

                    if (gui_tasti[i].tasto != minuscola((char)codice)) continue;
                    if (g->Flags & GFLG_DISABLED) continue;
                    /* il tasto di un gadget nascosto non fa nulla */
                    if ((pag = pagina_di(g)) >= 0 && pag != gui_pag_vista) continue;
                    if (g->Activation & GACT_TOGGLESELECT) {
                        g->Flags ^= GFLG_SELECTED;
                        RefreshGList(g, gui_win, NULL, 1);
                    }
                    ev->tipo = GUI_EV_GADGET;
                    ev->id = (int)g->GadgetID;
                    return 1;
                }
                ev->tipo = GUI_EV_TASTO;
                ev->tasto = (int)codice;
                return 1;
        }
    }
    return 0;
}

/* PORT 1.1 (27/11/26): cornice incisa disegnata direttamente (non oggetto del
   requester), per dividere UNA pagina in riquadri. Da ridisegnare a ogni
   disegno della pagina; gui_pulisci_area() la cancella. */
void gui_pulisci_area(int col, int riga, int larg, int alt)
{
    struct RastPort *r;

    if (!gui_win) return;
    r = rp();
    SetAPen(r, gui_req.rb_bg);
    RectFill(r, px(col), py(riga), px(col + larg) - 1, py(riga + alt) - 1);
}

void gui_cornice(int col, int riga, int larg, int alt, const char *titolo)
{
    struct RastPort *r;
    int x0, y0, x1, y1;

    if (!gui_win) return;
    r = rp();
    x0 = px(col) + chw() / 2;  y0 = py(riga) + chh() / 2;
    x1 = px(col + larg) - chw() / 2;  y1 = py(riga + alt) + chh() / 2;
    SetAPen(r, gui_vis.vi_shadow);
    Move(r, x0, y1); Draw(r, x0, y0); Draw(r, x1, y0); Draw(r, x1, y1); Draw(r, x0, y1);
    SetAPen(r, gui_vis.vi_shine);
    Move(r, x0 + 1, y1 - 1); Draw(r, x0 + 1, y0 + 1); Draw(r, x1 - 1, y0 + 1);
    Move(r, x1 + 1, y0); Draw(r, x1 + 1, y1 + 1); Draw(r, x0, y1 + 1);
    if (titolo) disegna_titolo(col + 2, riga, titolo);
}
