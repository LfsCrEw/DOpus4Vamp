/* DOpus_Play.c - PORT 1.1.2 (20/12/26): mini player in sottofondo.
 *
 * Idea dell'utente: una finestrella minimale, sempre davanti, con nome, durata
 * e volume, mentre DOpus resta libero di lavorare.
 *
 * Due processi:
 *  - questo: finestra, lista, messaggi di DOpus (port/playporta.h);
 *  - "DOpus_Play audio": solo suono, con lo stesso motore di DOpus
 *    (Program/ahiaudio.c). Se un menu blocca i layer e la finestra resta ferma,
 *    la musica continua.
 * Pausa e barra: si ferma il suono e si riparte dal punto (ahi_inizio_ms).
 * Alla fine della lista la finestra si chiude da sola.
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/ports.h>
#include <dos/dos.h>
#include <dos/dostags.h>
#include <devices/timer.h>
#include <intuition/intuition.h>
#include <intuition/intuitionbase.h>
#include <intuition/screens.h>
#include <graphics/gfxbase.h>
#include <graphics/clip.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/layers.h>
#include <string.h>
#include "playporta.h"
#include "trace.h"
#include "vloc.h"

static const char play_ver[] __attribute__((used)) = "$VER: DOpus_Play 1.0 (20.12.2026)";

struct IntuitionBase *IntuitionBase = NULL;
struct GfxBase       *GfxBase = NULL;
struct Library       *LayersBase = NULL;

/* --------------------------------------------- motore (ahiaudio.c) */
extern int    ahi_wav_play_file(const char *path, int loop);
extern void   ahi_close(void);
extern ULONG  ahi_posizione(void);
extern void   ahi_volume_vivo(int pct);
extern int    ahi_volume_ora(void);
extern const char *ahi_chi;
extern ULONG  ahi_inizio_ms, ahi_blocco_ms, ahi_last_atteso;
extern LONG   ahi_last_error;
extern int    ahi_respiro;
extern char   ahi_wav_motivo[];
extern volatile UWORD ahi_inf_tipo, ahi_inf_ch, ahi_inf_bit;
extern volatile ULONG ahi_inf_rate;

#define SEG_LAVORO  SIGBREAKF_CTRL_E    /* al processo audio: c'e' da fare */
#define SEG_FATTO   SIGBREAKF_CTRL_F    /* dal processo audio: finito */

static struct Task *ui_task;
static struct Task *volatile au_task = NULL;
static volatile int au_suona = 0, au_esci = 0, au_esito = 0, au_vivo = 0;
static char au_path[512];

static void audio_main(void)
{
    au_task = FindTask(NULL);
    Signal(ui_task, SEG_FATTO);
    for (;;) {
        if (!au_suona && !au_esci) Wait(SEG_LAVORO);
        if (au_suona) {
            int r = ahi_wav_play_file(au_path, 0);

            ahi_close();
            Forbid();
            SetSignal(0, SIGBREAKF_CTRL_C);     /* uno stop gia' servito */
            au_esito = r;
            au_suona = 0;
            Signal(ui_task, SEG_FATTO);
            Permit();
        }
        if (au_esci) break;
    }
    Forbid();                   /* il codice resta caricato finche' non siamo usciti */
    au_vivo = 0;
    Signal(ui_task, SEG_FATTO);
}

static void motore_ferma(void)
{
    Forbid();
    if (au_suona) Signal(au_task, SIGBREAKF_CTRL_C);
    Permit();
    while (au_suona) Wait(SEG_FATTO);
}

static void motore_avvia(const char *path, ULONG ms)
{
    motore_ferma();
    strcpy(au_path, path);
    ahi_inizio_ms  = ms;
    ahi_last_error = 0;
    ahi_inf_tipo   = 0;
    ahi_last_atteso = 0;                /* la durata del brano di prima */
    au_esito = 0;
    au_suona = 1;
    Signal(au_task, SEG_LAVORO);
}

/* ------------------------------------------------------------ lista */
#define MAX_LISTA 1000
static char *lista[MAX_LISTA];
static int   quanti = 0, corrente = 0, ripeti = 0;

#define FERMO  0
#define SUONA  1
#define PAUSA  2
#define ERRORE 3
static int   stato = FERMO, uscita = 0, err_tick = 0;
static ULONG punto = 0;                 /* dove riprendere */

static void lista_svuota(void)
{
    while (quanti) FreeVec(lista[--quanti]);
    corrente = 0;
}

static void lista_aggiungi(const char *path)
{
    if (quanti < MAX_LISTA && (lista[quanti] = AllocVec(strlen(path) + 1, MEMF_ANY)))
        strcpy(lista[quanti++], path);
}

/* ---------------------------------------------------------- finestra */
static struct Window *win = NULL;
static char  scr_nome[64] = "";         /* schermo chiesto da DOpus */
static int   penne_dopus = 0;
static UWORD p_fg, p_bg, p_shine, p_shadow, p_fill;
static UWORD d_fg, d_bg, d_shine, d_shadow;
static int   pos_x = -1, pos_y = -1, pos_salvata_x = -1, pos_salvata_y = -1;
static int   fh, L, A, bt, y_nome, y_btn, x_barra, w_barra, x_vol, w_vol, w_tempo;
static int   premuto = -1, trascina = 0, barra_x = 0, volume = 100, vol_mostra = 0;
static char  titolo[96];

enum { B_PREC, B_PLAY, B_STOP, B_SUCC, B_NUM };

static void acat2(char *d, const char *s, int max)
{
    int n = strlen(d);
    while (*s && n < max - 1) d[n++] = *s++;
    d[n] = 0;
}

static void anum2(char *d, ULONG v, int max)
{
    char t[12];
    int i = 11;

    t[i] = 0;
    do { t[--i] = (char)('0' + v % 10); v /= 10; } while (v);
    acat2(d, t + i, max);
}

static void atempo(char *d, ULONG ms, int max)
{
    ULONG s = ms / 1000;

    anum2(d, s / 60, max);
    acat2(d, (s % 60 < 10) ? ":0" : ":", max);
    anum2(d, s % 60, max);
}

static void riquadro(int x, int y, int w, int h, int dentro)
{
    struct RastPort *r = win->RPort;

    SetAPen(r, dentro ? p_shadow : p_shine);
    Move(r, x, y + h - 1); Draw(r, x, y); Draw(r, x + w - 1, y);
    SetAPen(r, dentro ? p_shine : p_shadow);
    Move(r, x + w - 1, y + 1); Draw(r, x + w - 1, y + h - 1); Draw(r, x + 1, y + h - 1);
}

/* triangolo pieno, punta a destra (verso 1) o a sinistra (-1) */
static void triangolo(int x, int y, int w, int h, int verso)
{
    struct RastPort *r = win->RPort;
    int i, m = h / 2;

    for (i = 0; i < w; i++) {
        int k = (m * ((verso > 0) ? (w - 1 - i) : i)) / ((w > 1) ? (w - 1) : 1);
        Move(r, x + i, y + m - k); Draw(r, x + i, y + m + k);
    }
}

static int x_btn(int i) { return win->BorderLeft + 4 + i * (bt + 4 + 2); }

static void dis_bottone(int i)
{
    struct RastPort *r = win->RPort;
    int x = x_btn(i), y = y_btn, w = bt + 4, h = bt;
    int s = bt / 2, ix = x + (w - s) / 2, iy = y + (h - s) / 2;

    SetAPen(r, p_bg);
    RectFill(r, x + 1, y + 1, x + w - 2, y + h - 2);
    riquadro(x, y, w, h, premuto == i);
    SetAPen(r, p_fg);
    switch (i) {
        case B_PREC:
            RectFill(r, ix - 1, iy, ix, iy + s);
            triangolo(ix + 2, iy, s - 1, s, -1);
            break;
        case B_PLAY:
            if (stato == SUONA) {
                RectFill(r, ix, iy, ix + s / 3, iy + s);
                RectFill(r, ix + s - s / 3, iy, ix + s, iy + s);
            }
            else triangolo(ix, iy, s + 1, s, 1);
            break;
        case B_STOP:
            RectFill(r, ix, iy, ix + s, iy + s);
            break;
        case B_SUCC:
            triangolo(ix - 1, iy, s - 1, s, 1);
            RectFill(r, ix + s - 1, iy, ix + s, iy + s);
            break;
    }
}

static ULONG pos_ora(void)
{
    if (stato == SUONA) return ahi_posizione();
    return punto;
}

static void dis_barra(void)
{
    struct RastPort *r = win->RPort;
    ULONG tot = (stato == FERMO || stato == ERRORE) ? 0 : ahi_last_atteso, ora = pos_ora();
    int w = w_barra - 2, p = 0;

    if (trascina == 1) p = barra_x;
    else if (tot) p = (int)((ora / 100UL) * (ULONG)w / (tot / 100UL + 1));
    if (p > w) p = w;
    if (p < 0) p = 0;
    if (p > 0) {
        SetAPen(r, p_fill);
        RectFill(r, x_barra + 1, y_btn + 3, x_barra + p, y_btn + bt - 4);
    }
    if (p < w) {
        SetAPen(r, p_bg);
        RectFill(r, x_barra + 1 + p, y_btn + 3, x_barra + w, y_btn + bt - 4);
    }
}

/* cuneo: si capisce da solo che e' il volume */
static void dis_volume(void)
{
    struct RastPort *r = win->RPort;
    int i, h = bt - 2, piena = (w_vol * volume) / 100;

    for (i = 0; i < w_vol; i++) {
        int k = 1 + (h * (i + 1)) / w_vol;

        if (k > h) k = h;
        SetAPen(r, (i < piena) ? p_fill : p_shadow);
        if (i < piena || !(i & 1)) { Move(r, x_vol + i, y_btn + bt - 2); Draw(r, x_vol + i, y_btn + bt - 1 - k); }
        else {
            SetAPen(r, p_bg);
            Move(r, x_vol + i, y_btn + bt - 2); Draw(r, x_vol + i, y_btn + bt - 1 - k);
        }
    }
}

static void testo(int x, int w, const char *s, int destra)
{
    struct RastPort *r = win->RPort;
    struct TextExtent te;
    int n = strlen(s), tw;

    n = TextFit(r, (STRPTR)s, n, &te, NULL, 1, w, fh + 4);
    tw = TextLength(r, (STRPTR)s, n);
    SetAPen(r, p_bg);
    if (destra) { if (tw < w) RectFill(r, x, y_nome, x + w - tw - 1, y_nome + fh - 1); }
    else if (tw < w) RectFill(r, x + tw, y_nome, x + w - 1, y_nome + fh - 1);
    SetABPenDrMd(r, p_fg, p_bg, JAM2);
    Move(r, destra ? x + w - tw : x, y_nome + r->Font->tf_Baseline);
    Text(r, (STRPTR)s, n);
}

static void dis_nome(void)
{
    char b[300];
    int x = win->BorderLeft + 4, w = L - 8 - w_tempo - 6;

    b[0] = 0;
    if (stato == ERRORE) acat2(b, ahi_wav_motivo[0] ? ahi_wav_motivo : S(VS_W_NOTWAV), sizeof(b));
    else if (quanti) {
        if (quanti > 1) {
            anum2(b, corrente + 1, sizeof(b)); acat2(b, "/", sizeof(b));
            anum2(b, quanti, sizeof(b)); acat2(b, " ", sizeof(b));
        }
        acat2(b, (char *)FilePart((STRPTR)lista[corrente]), sizeof(b));
    }
    testo(x, w, b, 0);
}

static void dis_tempo(void)
{
    char b[40];

    b[0] = 0;
    if (vol_mostra) { anum2(b, volume, sizeof(b)); acat2(b, "%", sizeof(b)); }
    else {
        ULONG ora = pos_ora();

        if (trascina == 1) ora = (ULONG)barra_x * (ahi_last_atteso / 100UL) / (ULONG)(w_barra - 2) * 100UL;
        atempo(b, ora, sizeof(b));
        if (ahi_last_atteso && (stato == SUONA || stato == PAUSA)) {
            acat2(b, " / ", sizeof(b));
            atempo(b, ahi_last_atteso, sizeof(b));
        }
    }
    testo(win->BorderLeft + L - 4 - w_tempo, w_tempo, b, 1);
}

static void dis_tutto(void)
{
    struct RastPort *r;
    int i;

    if (!win) return;
    r = win->RPort;
    SetAPen(r, p_bg);
    RectFill(r, win->BorderLeft, win->BorderTop, win->BorderLeft + L - 1, win->BorderTop + A - 1);
    for (i = 0; i < B_NUM; i++) dis_bottone(i);
    riquadro(x_barra, y_btn + 2, w_barra, bt - 4, 1);
    dis_barra();
    dis_volume();
    dis_nome();
    dis_tempo();
}

static void fai_titolo(void)
{
    static UWORD t_tipo = 999;
    static const char *nomi[] = { "", "PCM", "MP3", "FLAC", "OGG Vorbis", "OGG Opus" };
    UWORD t = (stato == SUONA || stato == PAUSA) ? ahi_inf_tipo : 0;

    if (!win || (t == t_tipo && titolo[0] && t != 0 && stato != SUONA)) return;
    {
        char b[96];

        strcpy(b, "DOpus Play");
        if (t && t <= 5) {
            acat2(b, " - ", sizeof(b)); acat2(b, nomi[t], sizeof(b));
            acat2(b, " ", sizeof(b));   anum2(b, ahi_inf_rate, sizeof(b));
            acat2(b, " Hz ", sizeof(b));
            if (ahi_inf_bit) { anum2(b, ahi_inf_bit, sizeof(b)); acat2(b, " bit ", sizeof(b)); }
            if (ahi_inf_ch <= 2) acat2(b, (ahi_inf_ch == 1) ? "mono" : "stereo", sizeof(b));
            else { anum2(b, ahi_inf_ch, sizeof(b)); acat2(b, " ch", sizeof(b)); }
        }
        t_tipo = t;
        if (strcmp(b, titolo)) {
            strcpy(titolo, b);
            SetWindowTitles(win, (STRPTR)titolo, (STRPTR)-1);
        }
    }
}

static void leggi_posizione(void)
{
    char b[24];
    LONG n = GetVar((CONST_STRPTR)"DOpusPlayPos", (STRPTR)b, sizeof(b) - 1, 0);
    int v[2] = { 0, 0 }, i, k = 0, cifre = 0;

    if (n <= 0) return;
    b[n] = 0;
    for (i = 0; b[i] && k < 2; i++) {
        if (b[i] >= '0' && b[i] <= '9') { v[k] = v[k] * 10 + b[i] - '0'; cifre++; }
        else if (cifre) { k++; cifre = 0; }
    }
    if (k >= 1) { pos_x = pos_salvata_x = v[0]; pos_y = pos_salvata_y = v[1]; }
}

static void scrivi_var(const char *nome, const char *val)
{
    static const char *dove[2] = { "ENV:", "ENVARC:" };
    char p[48];
    BPTR f;
    int i;

    for (i = 0; i < 2; i++) {
        strcpy(p, dove[i]); strcat(p, nome);
        if ((f = Open((CONST_STRPTR)p, MODE_NEWFILE))) { Write(f, (APTR)val, strlen(val)); Close(f); }
    }
}

static void fin_chiudi(void)
{
    if (!win) return;
    pos_x = win->LeftEdge; pos_y = win->TopEdge;
    CloseWindow(win);
    win = NULL;
}

static int fin_apri(void)
{
    struct Screen *scr = NULL;
    struct DrawInfo *dri;
    struct RastPort rp;
    int bx, by, largo, alto;

    if (win) return 1;
    if (scr_nome[0]) scr = LockPubScreen((CONST_STRPTR)scr_nome);
    if (!scr) { penne_dopus = 0; scr = LockPubScreen((CONST_STRPTR)"Workbench"); }
    if (!scr) scr = LockPubScreen(NULL);
    if (!scr) return 0;
    if (!(dri = GetScreenDrawInfo(scr))) { UnlockPubScreen(NULL, scr); return 0; }

    p_fg = dri->dri_Pens[TEXTPEN];    p_bg = dri->dri_Pens[BACKGROUNDPEN];
    p_shine = dri->dri_Pens[SHINEPEN]; p_shadow = dri->dri_Pens[SHADOWPEN];
    p_fill = dri->dri_Pens[FILLPEN];
    if (penne_dopus) { p_fg = d_fg; p_bg = d_bg; p_shine = d_shine; p_shadow = d_shadow; }
    if (p_fill == p_bg) p_fill = p_fg;

    InitRastPort(&rp);
    SetFont(&rp, dri->dri_Font);
    fh = dri->dri_Font->tf_YSize;
    bt = fh + 6;
    if (bt < 14) bt = 14;
    w_tempo = TextLength(&rp, (STRPTR)"000:00 / 000:00", 15);
    L = w_tempo + TextLength(&rp, (STRPTR)"nnnnnnnnnnnnnnnnnnnnnnnnnn", 26) + 14;
    if (L < 300) L = 300;
    bx = scr->WBorLeft + scr->WBorRight;
    by = scr->WBorTop + scr->Font->ta_YSize + 1 + scr->WBorBottom;
    if (L > scr->Width - bx) L = scr->Width - bx;
    A = 3 + fh + 4 + bt + 4;
    largo = L + bx; alto = A + by;

    if (pos_x < 0) { pos_x = scr->Width - largo - 8; pos_y = scr->Height - alto - 8; }
    if (pos_x > scr->Width - largo)  pos_x = scr->Width - largo;
    if (pos_y > scr->Height - alto)  pos_y = scr->Height - alto;
    if (pos_x < 0) pos_x = 0;
    if (pos_y < 0) pos_y = 0;

    titolo[0] = 0;
    win = OpenWindowTags(NULL,
        WA_Left, pos_x, WA_Top, pos_y,
        WA_InnerWidth, L, WA_InnerHeight, A,
        WA_PubScreen, (ULONG)scr,
        WA_Title, (ULONG)"DOpus Play",
        WA_DragBar, TRUE, WA_CloseGadget, TRUE,
        WA_Activate, FALSE, WA_SmartRefresh, TRUE, WA_RMBTrap, TRUE,
        WA_ReportMouse, TRUE, WA_NewLookMenus, TRUE,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_MOUSEBUTTONS | IDCMP_MOUSEMOVE |
                  IDCMP_VANILLAKEY | IDCMP_REFRESHWINDOW,
        TAG_END);
    if (win) {
        SetFont(win->RPort, dri->dri_Font);
        y_nome  = win->BorderTop + 3;
        y_btn   = y_nome + fh + 4;
        w_vol   = L / 6;
        x_vol   = win->BorderLeft + L - 4 - w_vol;
        x_barra = x_btn(B_NUM) + 4;
        w_barra = x_vol - 8 - x_barra;
        dis_tutto();
    }
    FreeScreenDrawInfo(scr, dri);
    UnlockPubScreen(NULL, scr);
    return win != NULL;
}

/* Sempre davanti: se una finestra VERA ci copre si torna sopra. Menu e
   finestrelle a comparsa (senza bordo, piccole) si lasciano stare. Se un altro
   programma fa lo stesso gioco, dopo un po' si smette per qualche secondo. */
static void stai_davanti(void)
{
    static int spinte = 0, riposo = 0;
    struct Screen *scr;
    struct Layer *l;
    int coperta = 0;

    if (!win) return;
    if (riposo) { riposo--; return; }
    scr = win->WScreen;
    LockLayerInfo(&scr->LayerInfo);
    for (l = win->WLayer->front; l; l = l->front) {
        struct Window *w = (struct Window *)l->Window;

        if (!w || w == win) continue;
        if ((w->Flags & WFLG_BORDERLESS) && w->Width < scr->Width * 2 / 3) continue;
        if (l->bounds.MinX <= win->WLayer->bounds.MaxX && l->bounds.MaxX >= win->WLayer->bounds.MinX &&
            l->bounds.MinY <= win->WLayer->bounds.MaxY && l->bounds.MaxY >= win->WLayer->bounds.MinY) {
            coperta = 1;
            break;
        }
    }
    UnlockLayerInfo(&scr->LayerInfo);
    if (!coperta) { spinte = 0; return; }
    if (++spinte > 8) { spinte = 0; riposo = 20; return; }
    WindowToFront(win);
}

/* ------------------------------------------------------------ comandi */
static void ridisegna_stato(void)
{
    if (!win) return;
    dis_bottone(B_PLAY); dis_nome(); dis_barra(); dis_tempo(); fai_titolo();
}

static void suona_da(int n, ULONG ms)
{
    if (!quanti) return;
    if (n < 0) n = 0;
    if (n >= quanti) n = quanti - 1;
    motore_ferma();
    corrente = n;
    punto = ms;
    stato = SUONA;
    motore_avvia(lista[n], ms);
    ridisegna_stato();
}

static void metti_pausa(void)
{
    motore_ferma();
    punto = ahi_posizione();
    stato = PAUSA;
    ridisegna_stato();
}

static void play_pausa(void)
{
    if (stato == SUONA) metti_pausa();
    else suona_da(corrente, (stato == PAUSA) ? punto : 0);
}

static void ferma_tutto(void)
{
    motore_ferma();
    stato = FERMO;
    punto = 0;
    ridisegna_stato();
}

static void prossimo(void)
{
    if (corrente + 1 < quanti) suona_da(corrente + 1, 0);
    else if (ripeti && quanti) suona_da(0, 0);
    else uscita = 1;
}

static void bottone(int i)
{
    switch (i) {
        case B_PREC:
            /* oltre i 3 secondi: da capo; subito: quello prima */
            if (pos_ora() > 3000UL || !corrente) suona_da(corrente, 0);
            else suona_da(corrente - 1, 0);
            break;
        case B_PLAY: play_pausa(); break;
        case B_STOP: ferma_tutto(); break;
        case B_SUCC: if (corrente + 1 < quanti || ripeti) prossimo(); break;
    }
}

static void volume_metti(int v, int salva)
{
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    if (v != volume || salva) { volume = v; ahi_volume_vivo(v); }
    vol_mostra = 6;                     /* ~1,5 s al posto del tempo */
    if (win) { dis_volume(); dis_tempo(); }
    if (salva) {                        /* la stessa del Vampire Center */
        char b[8];
        b[0] = 0; anum2(b, volume, sizeof(b));
        scrivi_var("DOpusAudioVol", b);
    }
}

static void motore_finito(void)         /* SEG_FATTO e niente suona */
{
    if (stato != SUONA || au_suona) return;
    if (au_esito == 1) {
        if (ahi_last_error) {           /* AHI preso da un altro programma */
            punto = ahi_posizione();
            stato = PAUSA;
            ridisegna_stato();
        }
        else prossimo();
    }
    else {
        stato = ERRORE;
        err_tick = 14;                  /* ~3,5 s per leggere il motivo */
        ridisegna_stato();
    }
}

static void messaggio(struct PlayMsg *pm)
{
    if (pm->magia != PLAY_MAGIA) return;
    pm->path[sizeof(pm->path) - 1] = 0;
    pm->schermo[sizeof(pm->schermo) - 1] = 0;
    if (pm->cmd == PLAY_LASCIA) {
        if (!strcmp(pm->schermo, scr_nome)) {
            fin_chiudi();
            scr_nome[0] = 0;
            penne_dopus = 0;
            Delay(25);                  /* DOpus chiude lo schermo */
            pos_x = -1;
            fin_apri();
            fai_titolo();
        }
        return;
    }
    if (pm->cmd != PLAY_SUONA && pm->cmd != PLAY_AGGIUNGI) return;
    uscita = 0;
    /* finestra chiusa mentre DOpus mandava la lista: si ricomincia da qui */
    if (!quanti) pm->cmd = PLAY_SUONA;
    if (pm->schermo[0] && strcmp(pm->schermo, scr_nome)) {
        if (win) { fin_chiudi(); pos_x = -1; }
        strcpy(scr_nome, pm->schermo);
    }
    if (pm->penne) {
        d_fg = pm->fg; d_bg = pm->bg; d_shine = pm->shine; d_shadow = pm->shadow;
        penne_dopus = 1;
    }
    if (pm->cmd == PLAY_SUONA) {
        motore_ferma();
        lista_svuota();
        ripeti = pm->loop;
        volume = ahi_volume_ora();
    }
    lista_aggiungi(pm->path);
    fin_apri();
    if (pm->cmd == PLAY_SUONA) { if (win) dis_volume(); suona_da(0, 0); }
    else if (win) dis_nome();
}

static int in_barra(int x, int y) { return x >= x_barra && x < x_barra + w_barra && y >= y_btn && y < y_btn + bt; }
static int in_vol(int x, int y)   { return x >= x_vol - 3 && x < x_vol + w_vol + 3 && y >= y_btn && y < y_btn + bt; }

static int quale_btn(int x, int y)
{
    int i;

    if (y < y_btn || y >= y_btn + bt) return -1;
    for (i = 0; i < B_NUM; i++)
        if (x >= x_btn(i) && x < x_btn(i) + bt + 4) return i;
    return -1;
}

static void sposta_barra(int x)
{
    barra_x = x - x_barra - 1;
    if (barra_x < 0) barra_x = 0;
    if (barra_x > w_barra - 2) barra_x = w_barra - 2;
    dis_barra(); dis_tempo();
}

static void eventi(void)
{
    struct IntuiMessage *im;
    int mossa = 0, mx = 0;

    while (win && (im = (struct IntuiMessage *)GetMsg(win->UserPort))) {
        ULONG cl = im->Class;
        UWORD co = im->Code;
        int x = im->MouseX, y = im->MouseY;

        ReplyMsg((struct Message *)im);
        switch (cl) {
            case IDCMP_CLOSEWINDOW: uscita = 1; break;
            case IDCMP_REFRESHWINDOW:
                BeginRefresh(win); dis_tutto(); EndRefresh(win, TRUE);
                break;
            case IDCMP_MOUSEMOVE: mossa = 1; mx = x; break;
            case IDCMP_MOUSEBUTTONS:
                if (co == SELECTDOWN) {
                    if ((premuto = quale_btn(x, y)) >= 0) dis_bottone(premuto);
                    else if (in_barra(x, y) && ahi_last_atteso && (stato == SUONA || stato == PAUSA)) {
                        trascina = 1; sposta_barra(x);
                    }
                    else if (in_vol(x, y)) { trascina = 2; volume_metti((x - x_vol) * 100 / (w_vol - 1), 0); }
                }
                else if (co == SELECTUP) {
                    if (premuto >= 0) {
                        int i = premuto;
                        premuto = -1;
                        dis_bottone(i);
                        if (quale_btn(x, y) == i) bottone(i);
                    }
                    else if (trascina == 1) {
                        ULONG ms;

                        sposta_barra(x);
                        ms = (ULONG)barra_x * (ahi_last_atteso / 100UL) / (ULONG)(w_barra - 2) * 100UL;
                        trascina = 0;
                        if (stato == SUONA) suona_da(corrente, ms);
                        else if (stato == PAUSA) { punto = ms; dis_barra(); dis_tempo(); }
                    }
                    else if (trascina == 2) { trascina = 0; volume_metti((x - x_vol) * 100 / (w_vol - 1), 1); }
                    trascina = 0;
                    mossa = 0;
                }
                break;
            case IDCMP_VANILLAKEY:
                switch (co) {
                    case 27:  uscita = 1; break;
                    case ' ': play_pausa(); break;
                    case '+': volume_metti(volume + 5, 1); break;
                    case '-': volume_metti(volume - 5, 1); break;
                    case 's': case 'S': ferma_tutto(); break;
                    case 'n': case 'N': bottone(B_SUCC); break;
                    case 'p': case 'P': bottone(B_PREC); break;
                }
                break;
        }
    }
    /* di tanti movimenti conta l'ultimo */
    if (win && mossa) {
        if (trascina == 1) sposta_barra(mx);
        else if (trascina == 2) volume_metti((mx - x_vol) * 100 / (w_vol - 1), 0);
    }
}

static void battito(void)               /* 4 volte al secondo */
{
    if (vol_mostra && trascina != 2) vol_mostra--;
    if (stato == ERRORE && err_tick && !--err_tick) prossimo();
    if (!win || uscita) return;
    fai_titolo();
    if (stato == SUONA || !vol_mostra) { if (!trascina) dis_barra(); dis_tempo(); }
    stai_davanti();
}

int main(void)
{
    struct MsgPort *porta = NULL, *tporta = NULL;
    struct timerequest *tr = NULL;
    struct PlayMsg *pm;
    int timer = 0, vuoti = 0;

    IntuitionBase = (struct IntuitionBase *)OpenLibrary((CONST_STRPTR)"intuition.library", 39);
    GfxBase       = (struct GfxBase *)OpenLibrary((CONST_STRPTR)"graphics.library", 39);
    LayersBase    = OpenLibrary((CONST_STRPTR)"layers.library", 39);
    if (!IntuitionBase || !GfxBase || !LayersBase) goto via;

    TraceInit("dopus_play");
    ui_task = FindTask(NULL);
    (void)S(VS_W_NOTWAV);               /* il catalogo lo apre questo processo */
    ahi_chi = "DOpus Play";
    ahi_respiro = 1;
    ahi_blocco_ms = 500;
    leggi_posizione();

    if (!(tporta = CreateMsgPort()) ||
        !(tr = (struct timerequest *)CreateIORequest(tporta, sizeof(struct timerequest))) ||
        OpenDevice((CONST_STRPTR)"timer.device", UNIT_VBLANK, (struct IORequest *)tr, 0)) goto via;
    timer = 1;

    SetSignal(0, SEG_FATTO);
    au_vivo = 1;
    if (!CreateNewProcTags(NP_Entry, (ULONG)audio_main, NP_Name, (ULONG)"DOpus_Play audio",
                           NP_StackSize, 40000, NP_Priority, 1, NP_WindowPtr, -1, TAG_END)) {
        au_vivo = 0;
        goto via;
    }
    while (!au_task) Wait(SEG_FATTO);

    /* la porta per ultima: chi la trova deve poterla usare */
    if (!(porta = CreateMsgPort())) goto via;
    Forbid();
    if (FindPort((CONST_STRPTR)PLAY_PORTA)) { Permit(); DeleteMsgPort(porta); porta = NULL; goto via; }
    porta->mp_Node.ln_Name = (char *)PLAY_PORTA;
    porta->mp_Node.ln_Pri  = 0;
    AddPort(porta);
    Permit();

    tr->tr_node.io_Command = TR_ADDREQUEST;
    tr->tr_time.tv_secs = 0; tr->tr_time.tv_micro = 250000;
    SendIO((struct IORequest *)tr);

    for (;;) {
        ULONG seg = Wait((1UL << porta->mp_SigBit) | (1UL << tporta->mp_SigBit) | SEG_FATTO |
                         SIGBREAKF_CTRL_C | (win ? (1UL << win->UserPort->mp_SigBit) : 0));

        while ((pm = (struct PlayMsg *)GetMsg(porta))) { messaggio(pm); FreeVec(pm); vuoti = 0; }
        eventi();
        motore_finito();
        if (CheckIO((struct IORequest *)tr)) {
            WaitIO((struct IORequest *)tr);
            battito();
            if (!quanti && ++vuoti > 40) uscita = 1;    /* nessuno ci ha scritto */
            tr->tr_node.io_Command = TR_ADDREQUEST;
            tr->tr_time.tv_secs = 0; tr->tr_time.tv_micro = 250000;
            SendIO((struct IORequest *)tr);
        }
        if (seg & SIGBREAKF_CTRL_C) uscita = 1;
        if (uscita) {
            /* un Play arrivato proprio ora non deve andare perso */
            Forbid();
            if (porta->mp_MsgList.lh_Head->ln_Succ) { Permit(); Signal(ui_task, 1UL << porta->mp_SigBit); continue; }
            RemPort(porta);
            Permit();
            break;
        }
    }

    AbortIO((struct IORequest *)tr);
    WaitIO((struct IORequest *)tr);
    fin_chiudi();
    if (pos_x >= 0 && (pos_x != pos_salvata_x || pos_y != pos_salvata_y)) {
        char b[24];
        b[0] = 0; anum2(b, pos_x, sizeof(b)); acat2(b, " ", sizeof(b)); anum2(b, pos_y, sizeof(b));
        scrivi_var("DOpusPlayPos", b);
    }

via:
    if (au_vivo) {
        motore_ferma();
        au_esci = 1;
        Signal(au_task, SEG_LAVORO);
        while (au_vivo) Wait(SEG_FATTO);
    }
    if (porta) DeleteMsgPort(porta);
    lista_svuota();
    if (timer) CloseDevice((struct IORequest *)tr);
    if (tr) DeleteIORequest((struct IORequest *)tr);
    if (tporta) DeleteMsgPort(tporta);
    vloc_chiudi();
    if (LayersBase) CloseLibrary(LayersBase);
    if (GfxBase) CloseLibrary((struct Library *)GfxBase);
    if (IntuitionBase) CloseLibrary((struct Library *)IntuitionBase);
    return 0;
}
