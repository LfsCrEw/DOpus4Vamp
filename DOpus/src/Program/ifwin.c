/* ifwin.c - PORT ADDITION (non e' codice originale)
 *
 * Immagini FERME in una finestra sul Workbench RTG.
 *
 * Perche' esiste: il visore del 1992 (iffload.c) apre uno schermo suo con
 * SA_BitMap: la palette e' tutta per l'immagine e lo scroll e' gratis, ma si
 * cambia schermo e le dimensioni sono quelle negoziate dall'immagine
 * (minwidth 320 / maxwidth 368 / maxheight 281 in lowres). Su questa macchina
 * il Workbench e' 1440x900 a 24 bit veri: li' una finestra da' colori veri
 * (niente palette da rubare), nessun cambio di schermo e l'immagine dove si
 * sta lavorando.
 *
 * ATTENZIONE ALLA PROFONDITA' (misurato 10/11 su Vampire):
 *   Screen->RastPort.BitMap->Depth vale 8 anche su uno schermo truecolor,
 *   perche' e' il campo "a piani" del BitMap; la verita' sta negli attributi
 *   Picasso96: BITS PER PIXEL 24, RGBFORMAT 2 (R8G8B8), ISP96 1.
 *   Quindi il controllo si fa con p96GetBitMapAttr(), NON con ->Depth.
 *
 * Come si disegna: i piani diventano un byte per pixel (port/chunky.c, lo
 * stesso codice misurato nel Vampire Center), poi quel byte diventa un pixel
 * NEL FORMATO DELLO SCHERMO. Cosi' p96WritePixelArray fa una copia e basta:
 * lo scroll e' immediato e i colori dell'IFF (8 bit per componente) arrivano
 * intatti.
 *
 * Barre di scorrimento DISEGNATE DA NOI (10/11): non sono gadget di
 * Intuition. I prop gadget (AddGList + RefreshGList) su questa macchina
 * piantavano il programma prima ancora del primo disegno (traccia: si ferma
 * dopo "schermo 1440x900, 24 bit per pixel"). Qui le barre sono due strisce
 * RGB nostre, disegnate con lo stesso p96WritePixelArray dell'immagine: si
 * vedono sempre, non c'e' niente da agganciare, e il clic/trascinamento lo
 * gestiamo noi.
 *
 * Cosa NON fa, di proposito:
 *   animazioni (ANIM), brush, PCHG/SHAM, HAM, DYCP, stampe: restano sullo
 *   schermo dedicato del 1992, che quelle cose le sa fare.
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <intuition/intuition.h>
#include <intuition/intuitionbase.h>
#include <intuition/screens.h>
#include <devices/inputevent.h>
#include <graphics/gfx.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <libraries/Picasso96.h>
#include <proto/Picasso96.h>
#include <datatypes/datatypes.h>        /* PORT (13/11/26): Show con datatypes */
#include <datatypes/pictureclass.h>
#include <proto/datatypes.h>
#include <clib/alib_protos.h>           /* DoMethod */
#include <stdio.h>
#include <string.h>
#include "ifwin.h"
#include "chunky.h"
#include "ammx_uso.h"     /* PORT 1.1: piani -> chunky in AMMX */
#include "trace.h"
extern void setnullpointer();
extern char *showpic_nome;   /* PORT (13/11/26): nome vero dentro un archivio */

/* Base della libreria: la dichiara proto/Picasso96.h, la definisce qui. */
struct Library *P96Base = NULL;

/* Il passo con cui readpic() (iffload.c) scrive i piani. */
#define IFWIN_ROWBYTES(w)   ((((ULONG)(w) + 15) / 16) * 2)

#define IFWIN_PASSO     16      /* pixel per tasto freccia */
#define IFWIN_SB        14      /* spessore delle barre */

#define COL_SCURO   0xFF404040UL   /* ombra / contorno   */
#define COL_CHIARO  0xFFFFFFFFUL   /* luce               */
#define COL_CANALE  0xFF909090UL   /* fondo della canalina */
#define COL_CURSORE 0xFFD0D0D0UL   /* cursore            */

/* Codici dei tasti fisici (tabella dei raw key dell'Amiga). */
#define IFWIN_RK_ESC    0x45
#define IFWIN_RK_UP     0x4C
#define IFWIN_RK_DOWN   0x4D
#define IFWIN_RK_RIGHT  0x4E
#define IFWIN_RK_LEFT   0x4F
#define IFWIN_RK_WSU    0x7A    /* rotella, codici del sistema ... */
#define IFWIN_RK_WGIU   0x7B
#define IFWIN_NM_WSU    0x101   /* ... e di NewMouse (newmouse.h)  */
#define IFWIN_NM_WGIU   0x102

/* PORT 1.1.2 (20/12/26, utente): "schermo dedicato" = immagine a schermo
   PIENO, come il visore del 1992: niente bordi ne' barre, sfondo nero,
   puntatore nascosto. Lo accende solo ifwin_mostra_datatype_schermo().
   ifwin_attesa = decimi di secondo prima di passare oltre (Config, 0 = mai). */
static int ifwin_pieno = 0;
static int ifwin_attesa = 0;

struct ifwin_ctx {
    struct Window    *win;
    struct RenderInfo ri;       /* l'immagine, nel formato dello schermo */
    struct RenderInfo ri_bar;   /* le strisce delle barre, sempre A8R8G8B8 */
    UBYTE            *hbuf;     /* striscia orizzontale */
    UBYTE            *vbuf;     /* striscia verticale   */
    int w, h;                   /* dimensioni dell'immagine */
    int ox, oy;                 /* angolo in alto a sinistra che si vede */
    int vpw, vph;               /* area utile (senza le barre) */
    int servh, servv;           /* 1 = quella barra c'e' */
    int lenh, lenv;             /* lunghezza delle canaline */
    int idx, tot;               /* "3 di 15" (tot<=1 = un file solo) */
    UBYTE *pbuf;                /* striscia di avanzamento */
    int byteppx;                /* byte per pixel dello schermo */
    int knoh, knov;             /* lunghezza dei cursori */
};

/* ------------------------------------------------- che schermo abbiamo? */

static int ifwin_formato(struct Screen *scr, ULONG *bpp, ULONG *fmt)
{
    struct Library *p96;
    char tb[160];

    *bpp = 0;
    *fmt = RGBFB_NONE;

    if (!scr || !scr->RastPort.BitMap) return 0;

    p96 = OpenLibrary((CONST_STRPTR)"Picasso96API.library", 0);
    if (!p96) {
        TraceLine("ifwin: Picasso96API.library non c'e'");
        return 0;
    }

    P96Base = p96;
    if (p96GetBitMapAttr(scr->RastPort.BitMap, P96BMA_ISP96)) {
        *bpp = p96GetBitMapAttr(scr->RastPort.BitMap, P96BMA_BITSPERPIXEL);
        *fmt = p96GetBitMapAttr(scr->RastPort.BitMap, P96BMA_RGBFORMAT);
    }
    P96Base = NULL;
    CloseLibrary(p96);

    sprintf(tb, "ifwin: schermo %ldx%ld, %ld bit per pixel, formato %ld",
            (long)scr->Width, (long)scr->Height, (long)*bpp, (long)*fmt);
    TraceLine(tb);

    return (*bpp >= 15) ? 1 : 0;
}

/* 1 = finestra sul Workbench (predefinito), 0 = schermo dedicato.
 * La scelta la scrive la scheda "Immagine" del Vampire Center in
 * ENV:DOpusSchermoImmagini: una sola fonte di verita', letta a ogni apertura. */
int ifwin_finestra_preferita(void)
{
    char buf[16];
    LONG n;

    n = GetVar((CONST_STRPTR)"DOpusSchermoImmagini", (STRPTR)buf, sizeof(buf)-1, 0);
    if (n >= 0) {
        buf[n] = 0;
        TraceLine((buf[0] == '1') ? "ifwin: scelta = SCHERMO dedicato (da ENV:)"
                                  : "ifwin: scelta = FINESTRA (da ENV:)");
    }
    else {
        BPTR f = Open((CONST_STRPTR)"ENVARC:DOpusSchermoImmagini", MODE_OLDFILE);

        n = 0;
        if (f) {
            n = Read(f, buf, sizeof(buf)-1);
            Close(f);
        }
        if (n < 0) n = 0;
        buf[n] = 0;

        if (n > 0)
            TraceLine((buf[0] == '1') ? "ifwin: scelta = SCHERMO dedicato (da ENVARC:)"
                                      : "ifwin: scelta = FINESTRA (da ENVARC:)");
        else
            TraceLine("ifwin: scelta non impostata, predefinito FINESTRA");
    }

    return (buf[0] == '1') ? 0 : 1;
}

int ifwin_possibile(struct Screen *scr)
{
    ULONG bpp, fmt;

    return ifwin_formato(scr, &bpp, &fmt);
}

/* ------------------------------------------------------------- palette */

static int ifwin_palette(const UBYTE *cmap, int ncol, int depth, int ehb,
                         ULONG fmt, ULONG *pal, int n)
{
    int i, bpp;

    switch (fmt) {
        case RGBFB_R8G8B8:   bpp = 3; break;
        case RGBFB_B8G8R8:   bpp = 3; break;
        case RGBFB_R8G8B8A8: bpp = 4; break;
        case RGBFB_B8G8R8A8: bpp = 4; break;
        case RGBFB_A8B8G8R8: bpp = 4; break;
        case RGBFB_A8R8G8B8: bpp = 4; break;
        default:             bpp = 4; break;
    }

    for (i = 0; i < n; i++) {
        ULONG r, g, b, v;

        if (cmap && i < ncol) {
            r = cmap[i * 3 + 0];
            g = cmap[i * 3 + 1];
            b = cmap[i * 3 + 2];
        }
        else
            r = g = b = (n > 1) ? (ULONG)((i * 255) / (n - 1)) : 0;

        if (ehb && depth == 6 && i >= 32) { r >>= 1; g >>= 1; b >>= 1; }

        switch (fmt) {
            case RGBFB_R8G8B8:   v = (r << 16) | (g << 8) | b;                break;
            case RGBFB_B8G8R8:   v = (b << 16) | (g << 8) | r;                break;
            case RGBFB_A8R8G8B8: v = 0xFF000000UL | (r << 16) | (g << 8) | b;  break;
            case RGBFB_A8B8G8R8: v = 0xFF000000UL | (b << 16) | (g << 8) | r;  break;
            case RGBFB_R8G8B8A8: v = (r << 24) | (g << 16) | (b << 8) | 0xFF;  break;
            case RGBFB_B8G8R8A8: v = (b << 24) | (g << 16) | (r << 8) | 0xFF;  break;
            default:             v = 0xFF000000UL | (r << 16) | (g << 8) | b;  break;
        }
        pal[i] = v;
    }
    return bpp;
}

/* Codifica un colore nel formato dello schermo (la stessa logica della
   palette dell'immagine). Serve perche' il blit delle barre deve dichiarare
   lo STESSO formato dello schermo: con A8R8G8B8 Picasso96 interpretava i
   valori come indici di palette e le barre uscivano color lavanda. */
static ULONG ifwin_colore(ULONG r, ULONG g, ULONG b, ULONG fmt)
{
    switch (fmt) {
        case RGBFB_R8G8B8:   return (r << 16) | (g << 8) | b;
        case RGBFB_B8G8R8:   return (b << 16) | (g << 8) | r;
        case RGBFB_A8R8G8B8: return 0xFF000000UL | (r << 16) | (g << 8) | b;
        case RGBFB_A8B8G8R8: return 0xFF000000UL | (b << 16) | (g << 8) | r;
        case RGBFB_R8G8B8A8: return (r << 24) | (g << 16) | (b << 8) | 0xFF;
        case RGBFB_B8G8R8A8: return (b << 24) | (g << 16) | (r << 8) | 0xFF;
        default:             return 0xFF000000UL | (r << 16) | (g << 8) | b;
    }
}

/* scrive un pixel nel formato dello schermo */
static void ifwin_px(UBYTE *p, int byteppx, ULONG colore)
{
    if (byteppx == 4) *(ULONG *)p = colore;
    else { p[0] = (UBYTE)(colore >> 16); p[1] = (UBYTE)(colore >> 8); p[2] = (UBYTE)colore; }
}

/* --------------------------------------------------------- le strisce */

/* canalina: ombra in alto/sinistra, luce in basso/destra (sembra incassata) */
static void ifwin_striscia(UBYTE *buf, int w, int h, int byteppx, ULONG fmt)
{
    int x, y;
    ULONG scuro = ifwin_colore(0x40, 0x40, 0x40, fmt);
    ULONG chiaro = ifwin_colore(0xFF, 0xFF, 0xFF, fmt);
    ULONG fondo  = ifwin_colore(0x90, 0x90, 0x90, fmt);

    if (!buf) return;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
            ifwin_px(buf + ((LONG)y * w + x) * byteppx, byteppx,
                     (x == 0 || y == 0) ? scuro :
                     (x == w - 1 || y == h - 1) ? chiaro : fondo);
}

/* cursore in rilievo: luce in alto/sinistra, ombra in basso/destra.
   PORT 1.1.1 (30/11/26): `vert` = barra di destra. Prima pos/len valevano
   sempre in orizzontale: nella barra verticale (larga 14 pixel) il cursore
   usciva come una striscia schiacciata e fuori posto ("non si vede bene"). */
static void ifwin_cursore(UBYTE *buf, int w, int h, int byteppx, ULONG fmt,
                          int pos, int len, int vert)
{
    int x, y, x1, x2, y1, y2;
    ULONG scuro = ifwin_colore(0x40, 0x40, 0x40, fmt);
    ULONG chiaro = ifwin_colore(0xFF, 0xFF, 0xFF, fmt);
    ULONG corpo  = ifwin_colore(0xD0, 0xD0, 0xD0, fmt);

    if (!buf || len < 2) return;
    if (vert) { x1 = 1; x2 = w - 2; y1 = pos; y2 = pos + len - 1; }
    else      { x1 = pos; x2 = pos + len - 1; y1 = 1; y2 = h - 2; }
    if (x1 < 1) x1 = 1;
    if (y1 < 1) y1 = 1;
    if (x2 > w - 2) x2 = w - 2;
    if (y2 > h - 2) y2 = h - 2;
    for (y = y1; y <= y2; y++)
        for (x = x1; x <= x2; x++)
            ifwin_px(buf + ((LONG)y * w + x) * byteppx, byteppx,
                     (x == x1 || y == y1) ? chiaro :
                     (x == x2 || y == y2) ? scuro : corpo);
}

/* posizione/lunghezza del cursore: 0 se non serve la barra */
static void ifwin_misura(int img, int vista, int canalina, int *pos, int *len)
{
    if (img <= vista) { *pos = 0; *len = 0; return; }

    *len = (int)(((ULONG)canalina * (ULONG)vista) / (ULONG)img);
    if (*len < 12) *len = 12;
    if (*len > canalina) *len = canalina;

    *pos = 0;          /* la posizione la calcola il chiamante sul valore vero */
}

/* ------------------------------------------------------------- disegno */

/* disegna immagine e barre. Unico punto che tocca lo schermo: si chiama dal
   ciclo degli eventi, dal refresh e dai movimenti. */
/* PORT (13/11/26): la striscia di avanzamento da 4 pixel in cima
   all'immagine durante lo Show multiplo e' stata TOLTA: l'utente la vedeva
   come un disturbo ("barra blu" sopra ogni immagine). "3 di 15" resta nel
   titolo della finestra. Rimettere 1 per riaverla. */
#define IFWIN_STRISCIA 0

/* tutto nero: lo sfondo dello schermo pieno attorno all'immagine */
static void ifwin_nero(struct RastPort *rp, int w, int h)
{
    p96RectFill(rp, 0, 0, (UWORD)(w - 1), (UWORD)(h - 1), 0);
}

static void ifwin_disegna(struct ifwin_ctx *c)
{
    struct Window *win;
    int x0, y0, dx, dy, visw, vish, pos, len;

    if (!c->win) return;
    win = c->win;

    /* area disegnabile = dentro i bordi (a (0,0) si e' dentro il bordo) */
    x0 = win->BorderLeft;
    y0 = win->BorderTop;
    c->vpw = win->Width  - win->BorderLeft - win->BorderRight;
    c->vph = win->Height - win->BorderTop  - win->BorderBottom;
    if (c->servh) c->vph -= IFWIN_SB;
    if (c->servv) c->vpw -= IFWIN_SB;
    if (c->vpw < 1 || c->vph < 1) return;

    /* 4 pixel in alto per la striscia di avanzamento ("3 di 15") */
    if (IFWIN_STRISCIA && c->tot > 1) c->vph -= 4;

    /* immagine piu' piccola dell'area: la si centra */
    dx = x0 + ((c->w < c->vpw) ? (c->vpw - c->w) / 2 : 0);
    dy = y0 + ((c->h < c->vph) ? (c->vph - c->h) / 2 : 0);
    if (IFWIN_STRISCIA && c->tot > 1) dy += 4;

    /* limiti dello scorrimento */
    if (c->w > c->vpw) {
        if (c->ox > c->w - c->vpw) c->ox = c->w - c->vpw;
        if (c->ox < 0) c->ox = 0;
    }
    else c->ox = 0;
    if (c->h > c->vph) {
        if (c->oy > c->h - c->vph) c->oy = c->h - c->vph;
        if (c->oy < 0) c->oy = 0;
    }
    else c->oy = 0;

    visw = c->w - c->ox;  if (visw > c->vpw) visw = c->vpw;
    vish = c->h - c->oy;  if (vish > c->vph) vish = c->vph;
    if (visw > 0 && vish > 0)
        p96WritePixelArray(&c->ri, (UWORD)c->ox, (UWORD)c->oy, win->RPort,
                           (UWORD)dx, (UWORD)dy, (UWORD)visw, (UWORD)vish);

    /* striscia di avanzamento in alto: quanto si e' avanti nella lista */
    if (IFWIN_STRISCIA && c->tot > 1 && c->pbuf && c->vpw > 0) {
        ULONG fondo = ifwin_colore(0x30, 0x30, 0x30, c->ri.RGBFormat);
        ULONG pieno = ifwin_colore(0x20, 0x80, 0xFF, c->ri.RGBFormat);
        int quanti = (int)(((LONG)c->vpw * (LONG)c->idx) / (LONG)c->tot);
        int px, py;

        for (py = 0; py < 4; py++)
            for (px = 0; px < c->vpw; px++)
                ifwin_px(c->pbuf + ((LONG)py * c->vpw + px) * c->byteppx,
                         c->byteppx, (px < quanti) ? pieno : fondo);

        c->ri_bar.Memory      = (APTR)c->pbuf;
        c->ri_bar.BytesPerRow = (WORD)(c->vpw * c->byteppx);
        c->ri_bar.RGBFormat   = c->ri.RGBFormat;
        p96WritePixelArray(&c->ri_bar, 0, 0, win->RPort,
                           (UWORD)x0, (UWORD)y0, (UWORD)c->vpw, 4);
    }

    /* barra orizzontale, in basso */
    if (c->servh && c->hbuf && c->lenh > 0) {
        int larg = c->lenh + (c->servv ? IFWIN_SB : 0);

        ifwin_striscia(c->hbuf, larg, IFWIN_SB, c->byteppx, c->ri.RGBFormat);
        ifwin_misura(c->w, c->vpw, c->lenh, &pos, &len);
        if (len) {
            if (c->w > c->vpw)
                pos = (int)(((ULONG)(c->lenh - len) * (ULONG)c->ox) / (ULONG)(c->w - c->vpw));
            else
                pos = 0;
            ifwin_cursore(c->hbuf, larg, IFWIN_SB, c->byteppx, c->ri.RGBFormat, pos, len, 0);
            c->knoh = len;
        }
        c->ri_bar.Memory      = (APTR)c->hbuf;
        c->ri_bar.BytesPerRow = (WORD)(larg * c->byteppx);
        c->ri_bar.RGBFormat   = c->ri.RGBFormat;
        p96WritePixelArray(&c->ri_bar, 0, 0, win->RPort,
                           (UWORD)x0, (UWORD)(y0 + c->vph), (UWORD)larg, IFWIN_SB);
    }

    /* barra verticale, a destra */
    if (c->servv && c->vbuf && c->lenv > 0) {
        ifwin_striscia(c->vbuf, IFWIN_SB, c->lenv, c->byteppx, c->ri.RGBFormat);
        ifwin_misura(c->h, c->vph, c->lenv, &pos, &len);
        if (len) {
            if (c->h > c->vph)
                pos = (int)(((ULONG)(c->lenv - len) * (ULONG)c->oy) / (ULONG)(c->h - c->vph));
            else
                pos = 0;
            ifwin_cursore(c->vbuf, IFWIN_SB, c->lenv, c->byteppx, c->ri.RGBFormat, pos, len, 1);
            c->knov = len;
        }
        c->ri_bar.Memory      = (APTR)c->vbuf;
        c->ri_bar.BytesPerRow = (WORD)(IFWIN_SB * c->byteppx);
        c->ri_bar.RGBFormat   = c->ri.RGBFormat;
        p96WritePixelArray(&c->ri_bar, 0, 0, win->RPort,
                           (UWORD)(x0 + c->vpw), (UWORD)y0, IFWIN_SB, (UWORD)c->lenv);
    }
}

/* Porta l'immagine al punto cliccato su una barra (canale 1 = bassa,
   2 = destra). Serve anche al solo clic: senza, cliccare la canalina non fa
   niente e sembra che le barre non funzionino. */
static void ifwin_clic_barra(struct ifwin_ctx *c, int quale, int mx, int my,
                             int x0, int y0)
{
    if (quale == 1 && c->knoh > 0 && c->lenh > c->knoh && c->w > c->vpw) {
        int p = mx - x0 - c->knoh / 2;

        if (p < 0) p = 0;
        if (p > c->lenh - c->knoh) p = c->lenh - c->knoh;
        c->ox = (int)(((ULONG)p * (ULONG)(c->w - c->vpw)) / (ULONG)(c->lenh - c->knoh));
    }
    else if (quale == 2 && c->knov > 0 && c->lenv > c->knov && c->h > c->vph) {
        int p = my - y0 - c->knov / 2;

        if (p < 0) p = 0;
        if (p > c->lenv - c->knov) p = c->lenv - c->knov;
        c->oy = (int)(((ULONG)p * (ULONG)(c->h - c->vph)) / (ULONG)(c->lenv - c->knov));
    }
    ifwin_disegna(c);
}

/* --------------------------------------------------------------- mostra */

/* La finestra vera e propria: riceve l'immagine GIA' nel formato dello
   schermo (rgb, bpr byte per riga) e la mostra fino alla chiusura. Libera rgb
   e chiude P96Base in ogni caso. 1 = mostrata. (11/11/26 sera: separata da
   ifwin_mostra per servire anche HAM e ILBM a 24 piani.) */
static int ifwin_finestra(struct Screen *scr, const char *nome, ULONG *rgb,
                          int bpr, int byteppx, ULONG fmt, int w, int h, int depth,
                          int idx, int tot)
{
    struct Window    *win = NULL;
    struct ifwin_ctx  c;
    char              titolo[160];
    int               ww, wh, fatto = 0, mouse = 0, mosso = 0;
    /* PORT 1.1 (25/11/26): esci = 1 -> ESC, tasto destro o chiusura: ferma
       TUTTA la serie dello Show (prima ESC chiudeva solo l'immagine e la
       serie andava avanti fino in fondo). Clic e Q = solo "prossima". */
    int               esci = 0;
    int               pieno = ifwin_pieno, tic = 0;
    WORD              ultx = 0, ulty = 0, primox = 0, primoy = 0;

    c.win = NULL;
    c.hbuf = NULL; c.vbuf = NULL;
    c.w = w; c.h = h;
    c.ox = 0; c.oy = 0;
    c.vpw = w; c.vph = h;
    c.servh = c.servv = 0;
    c.lenh = c.lenv = 0;
    c.idx = idx; c.tot = tot;
    c.pbuf = NULL;
    c.byteppx = byteppx;
    c.knoh = c.knov = 0;
    c.ri.Memory      = (APTR)rgb;
    c.ri.BytesPerRow = (WORD)bpr;
    c.ri.pad         = 0;
    c.ri.RGBFormat   = (RGBFTYPE)((fmt == RGBFB_R8G8B8 || fmt == RGBFB_B8G8R8 ||
                                   fmt == RGBFB_R8G8B8A8 || fmt == RGBFB_B8G8R8A8 ||
                                   fmt == RGBFB_A8B8G8R8 || fmt == RGBFB_A8R8G8B8)
                                  ? fmt : RGBFB_A8R8G8B8);
    c.ri_bar.Memory      = NULL;
    c.ri_bar.BytesPerRow = 0;
    c.ri_bar.pad         = 0;
    c.ri_bar.RGBFormat   = RGBFB_A8R8G8B8;

    ww = w;
    wh = h;
    if (ww > scr->Width  - 12) ww = scr->Width  - 12;
    if (wh > scr->Height - 40) wh = scr->Height - 40;
    if (ww < 32) ww = 32;
    if (wh < 32) wh = 32;

    /* PORT (12/11/26): nome e' il percorso COMPLETO (picturename): con
       percorsi lunghi sprintf sforava titolo[160]. Si mostra solo il nome
       del file e la scrittura e' limitata alla misura del buffer. */
    if (tot > 1)
        snprintf(titolo, sizeof(titolo), "%ld di %ld - %s  (%ldx%ldx%ld) - clic avanti, ESC esci",
                (long)idx, (long)tot, showpic_nome ? showpic_nome : (nome ? (char *)FilePart((STRPTR)nome) : "immagine"),
                (long)w, (long)h, (long)depth);
    else
        snprintf(titolo, sizeof(titolo), "%s  (%ldx%ldx%ld) - clic o ESC per chiudere",
                showpic_nome ? showpic_nome : (nome ? (char *)FilePart((STRPTR)nome) : "immagine"), (long)w, (long)h, (long)depth);

    TraceLine("ifwin: apro la finestra");
    if (pieno)
        win = OpenWindowTags(NULL,
            WA_CustomScreen, (ULONG)scr,
            WA_Left,         0,
            WA_Top,          0,
            WA_Width,        (ULONG)scr->Width,
            WA_Height,       (ULONG)scr->Height,
            WA_Flags,        WFLG_BACKDROP | WFLG_BORDERLESS | WFLG_ACTIVATE |
                             WFLG_RMBTRAP | WFLG_REPORTMOUSE,
            WA_IDCMP,        IDCMP_REFRESHWINDOW | IDCMP_VANILLAKEY | IDCMP_RAWKEY |
                             IDCMP_MOUSEBUTTONS | IDCMP_MOUSEMOVE |
                             IDCMP_INTUITICKS | IDCMP_INACTIVEWINDOW,
            TAG_END);
    else
        win = OpenWindowTags(NULL,
            WA_CustomScreen, (ULONG)scr,
            WA_InnerWidth,   (ULONG)ww,
            WA_InnerHeight,  (ULONG)wh,
            WA_Left,         (ULONG)((scr->Width  - ww) / 2),
            WA_Top,          (ULONG)((scr->Height - wh) / 2 - 24),
            WA_Title,        (ULONG)titolo,
            WA_AutoAdjust,   TRUE,
            WA_Flags,        WFLG_DRAGBAR | WFLG_DEPTHGADGET | WFLG_CLOSEGADGET |
                             WFLG_ACTIVATE | WFLG_RMBTRAP |
                             /* senza questo Intuition manda IDCMP_MOUSEMOVE solo
                                mentre si trascina un gadget: con il mouse libero
                                non arriva NIENTE (era il "non si sposta") */
                             WFLG_REPORTMOUSE,
            WA_IDCMP,        IDCMP_CLOSEWINDOW | IDCMP_REFRESHWINDOW |
                             IDCMP_VANILLAKEY | IDCMP_RAWKEY |
                             IDCMP_MOUSEBUTTONS | IDCMP_MOUSEMOVE,
            TAG_END);

    if (!win) {
        FreeMem(rgb, (ULONG)bpr * (ULONG)h);
        CloseLibrary(P96Base); P96Base = NULL;
        TraceLine("ifwin: finestra non aperta, resto sullo schermo dedicato");
        return 0;
    }

    c.win = win;
    if (!pieno) WindowToFront(win);
    ActivateWindow(win);

    /* servono le barre? si decide sui bordi veri, dopo l'apertura */
    c.vpw = win->Width  - win->BorderLeft - win->BorderRight;
    c.vph = win->Height - win->BorderTop  - win->BorderBottom;
    /* PORT 1.1.1 (30/11/26): una barra ruba spazio all'altra. Prima la
       destra si decideva senza contare quella in basso: un'immagine che
       entrava in altezza solo SENZA la barra in basso restava senza barra
       destra (e il fondo non si raggiungeva). Due giri bastano. */
    c.servv = (h > c.vph);
    c.servh = (w > (c.vpw - (c.servv ? IFWIN_SB : 0)));
    c.servv = (h > (c.vph - (c.servh ? IFWIN_SB : 0)));
    c.servh = (w > (c.vpw - (c.servv ? IFWIN_SB : 0)));
    if (pieno) c.servh = c.servv = 0;

    if (IFWIN_STRISCIA && c.tot > 1) {
        c.pbuf = (UBYTE *)AllocMem((ULONG)c.vpw * 4 * c.byteppx, MEMF_PUBLIC);
        if (!c.pbuf) { c.tot = 1; }
    }

    if (c.servh) {
        c.lenh = c.vpw - (c.servv ? IFWIN_SB : 0);
        if (c.lenh > 0) {
            c.hbuf = (UBYTE *)AllocMem((ULONG)(c.lenh + IFWIN_SB) * IFWIN_SB * c.byteppx, MEMF_PUBLIC);
            if (!c.hbuf) c.servh = 0;
        }
        else c.servh = 0;
    }
    if (c.servv) {
        c.lenv = c.vph - (c.servh ? IFWIN_SB : 0);
        if (c.lenv > 0) {
            c.vbuf = (UBYTE *)AllocMem((ULONG)IFWIN_SB * c.lenv * c.byteppx, MEMF_PUBLIC);
            if (!c.vbuf) c.servv = 0;
        }
        else c.servv = 0;
    }

    TraceLine((c.servh || c.servv) ? "ifwin: barre disegnate (nostre, non gadget)"
                                    : "ifwin: immagine intera, niente barre");
    if (pieno) {
        setnullpointer(win);
        ifwin_nero(win->RPort, win->Width, win->Height);
    }
    ifwin_disegna(&c);
    if (pieno) {
        /* lo schermo e' nato dietro: si mostra solo a disegno finito */
        ScreenToFront(scr);
        ActivateWindow(win);
    }
    TraceLine(pieno ? "ifwin: immagine a schermo pieno" : "ifwin: finestra aperta");

    {
        ULONG sig = 1L << win->UserPort->mp_SigBit;

        while (!fatto) {
            struct IntuiMessage *msg;

            Wait(sig);
            while ((msg = (struct IntuiMessage *)GetMsg(win->UserPort))) {
                ULONG cls  = msg->Class;
                UWORD code = msg->Code;
                UWORD qual = msg->Qualifier;
                WORD  mx   = msg->MouseX;
                WORD  my   = msg->MouseY;
                int   x0   = win->BorderLeft;
                int   y0   = win->BorderTop;

                ReplyMsg((struct Message *)msg);

                switch (cls) {
                    case IDCMP_CLOSEWINDOW:
                        fatto = 1; esci = 1;
                        break;

                    case IDCMP_REFRESHWINDOW:
                        BeginRefresh(win);
                        if (pieno) ifwin_nero(win->RPort, win->Width, win->Height);
                        ifwin_disegna(&c);
                        EndRefresh(win, TRUE);
                        break;

                    case IDCMP_VANILLAKEY:
                        if (code == 27) { fatto = 1; esci = 1; }
                        else if (code == 'q' || code == 'Q' || code == 13) fatto = 1;
                        break;

                    case IDCMP_RAWKEY:
                        if (!(code & 0x80)) {
                            int muovi = 0, px = IFWIN_PASSO, py = IFWIN_PASSO;

                            /* come nel 1992: Maiusc = una schermata, Ctrl = in fondo */
                            if (qual & IEQUALIFIER_CONTROL) { px = c.w; py = c.h; }
                            else if (qual & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT)) {
                                if (c.vpw > 40) px = c.vpw - 20;
                                if (c.vph > 40) py = c.vph - 20;
                            }

                            switch (code) {
                                case IFWIN_RK_WSU:
                                case IFWIN_NM_WSU:   c.oy -= 3 * IFWIN_PASSO; muovi = 1; break;
                                case IFWIN_RK_WGIU:
                                case IFWIN_NM_WGIU:  c.oy += 3 * IFWIN_PASSO; muovi = 1; break;
                                case IFWIN_RK_UP:    c.oy -= py; muovi = 1; break;
                                case IFWIN_RK_DOWN:  c.oy += py; muovi = 1; break;
                                case IFWIN_RK_LEFT:  c.ox -= px; muovi = 1; break;
                                case IFWIN_RK_RIGHT: c.ox += px; muovi = 1; break;
                                case IFWIN_RK_ESC:   fatto = 1; esci = 1; break;
                                default: break;
                            }
                            if (muovi) ifwin_disegna(&c);
                        }
                        break;

                    case IDCMP_MOUSEBUTTONS:
                        if (code == MENUDOWN) { fatto = 1; esci = 1; break; }
                        if (code == SELECTDOWN) {
                            static int nc = 0;
                            if (nc < 8) {
                                char tb[120];
                                nc++;
                                sprintf(tb, "ifwin: clic %ld,%ld (bordi %ld,%ld area %ldx%ld barre %ld/%ld)",
                                        (long)mx, (long)my, (long)x0, (long)y0,
                                        (long)c.vpw, (long)c.vph, (long)c.servh, (long)c.servv);
                                TraceLine(tb);
                            }
                            ultx = mx; ulty = my;
                            primox = mx; primoy = my;
                            mosso = 0;
                            if (c.servh && my >= y0 + c.vph && my < y0 + c.vph + IFWIN_SB
                                && mx >= x0 && mx < x0 + c.lenh)
                                mouse = 1;                 /* barra in basso  */
                            else if (c.servv && mx >= x0 + c.vpw && mx < x0 + c.vpw + IFWIN_SB
                                && my >= y0 && my < y0 + c.lenv)
                                mouse = 2;                 /* barra a destra  */
                            else if (mx >= x0 && mx < x0 + c.vpw &&
                                     my >= y0 && my < y0 + c.vph)
                                mouse = 3;                 /* l'immagine      */
                            else mouse = 0;

                            if (mouse == 1 || mouse == 2)
                                ifwin_clic_barra(&c, mouse, mx, my, x0, y0);
                        }
                        else if (code == SELECTUP) {
                            /* clic senza trascinamento sull'immagine = "avanti":
                               DOpus chiama il visore una volta per ogni file
                               selezionato, quindi chiudendosi qui passa al
                               successivo (slideshow a clic). Finiti i file,
                               DOpus riprende e la finestra si chiude da sola. */
                            if (mouse == 3 && !mosso) fatto = 1;
                            mouse = 0;
                        }
                        break;

                    case IDCMP_INACTIVEWINDOW:
                        /* come nel 1992: se si passa a un altro schermo il
                           visore si chiude (non resta nascosto a bloccare
                           DOpus); se e' un caso, si riprende la tastiera */
                        if (win->Flags & WFLG_WINDOWACTIVE) break;   /* gia' ripresa */
                        if (IntuitionBase->ActiveScreen != scr) { fatto = 1; esci = 1; }
                        else ActivateWindow(win);
                        break;

                    case IDCMP_INTUITICKS:
                        if (ifwin_attesa > 0 && mouse == 0 && ++tic >= ifwin_attesa) {
                            fatto = 1;
                            break;
                        }
                        /* immagine piu' grande dello schermo: il mouse contro
                           un bordo la fa scorrere, come l'AutoScroll di prima */
                        if (mouse == 0) {
                            int vx = c.ox, vy = c.oy, dx = c.w - c.vpw, dy = c.h - c.vph;

                            if (dx > 0) {
                                if (mx <= 0) vx -= c.vpw / 20;
                                else if (mx >= win->Width - 1) vx += c.vpw / 20;
                                if (vx > dx) vx = dx;
                                if (vx < 0) vx = 0;
                            }
                            if (dy > 0) {
                                if (my <= 0) vy -= c.vph / 20;
                                else if (my >= win->Height - 1) vy += c.vph / 20;
                                if (vy > dy) vy = dy;
                                if (vy < 0) vy = 0;
                            }
                            if (vx != c.ox || vy != c.oy) {
                                c.ox = vx; c.oy = vy;
                                ifwin_disegna(&c);
                            }
                        }
                        break;

                    case IDCMP_MOUSEMOVE:
                        if (mouse == 1 || mouse == 2) {
                            ifwin_clic_barra(&c, mouse, mx, my, x0, y0);
                        }
                        else if (mouse == 3) {
                            if (!mosso) {
                                int ddx = mx - primox, ddy = my - primoy;

                                if (ddx < 0) ddx = -ddx;
                                if (ddy < 0) ddy = -ddy;
                                if (ddx > 3 || ddy > 3) mosso = 1;
                            }
                            c.ox -= (mx - ultx);
                            c.oy -= (my - ulty);
                            ultx = mx; ulty = my;
                            ifwin_disegna(&c);
                        }
                        break;

                    default:
                        break;
                }
            }
        }
    }

    CloseWindow(win);
    if (c.pbuf) FreeMem(c.pbuf, (ULONG)c.vpw * 4 * c.byteppx);
    if (c.hbuf) FreeMem(c.hbuf, (ULONG)(c.lenh + IFWIN_SB) * IFWIN_SB * c.byteppx);
    if (c.vbuf) FreeMem(c.vbuf, (ULONG)IFWIN_SB * c.lenv * c.byteppx);
    FreeMem(rgb, (ULONG)bpr * (ULONG)h);
    CloseLibrary(P96Base);
    P96Base = NULL;

    TraceLine(esci ? "ifwin: finestra chiusa, serie interrotta" : "ifwin: finestra chiusa");
    return esci ? 2 : 1;      /* 2 = interrompi la serie (chi chiama -> -1) */
}

int ifwin_mostra(struct Screen *scr, const char *nome, const struct BitMap *bm,
                 int w, int h, int depth, const UBYTE *cmap, int ncol, int ehb,
                 int ham, int idx, int tot)
{
    struct Window    *win = NULL;
    struct ifwin_ctx  c;
    ULONG            *pal = NULL, *rgb = NULL;
    UBYTE            *chunk = NULL;
    char              titolo[160];
    ULONG             bpp, fmt;
    int               n, i, ww, wh, fatto = 0, byteppx, bpr, mouse = 0, mosso = 0;
    WORD              ultx = 0, ulty = 0, primox = 0, primoy = 0;
    LONG              pixel;

    if (!scr || !bm || w < 1 || h < 1 || depth < 1 || depth > 8) {
        TraceLine("ifwin: argomenti non validi");
        return 0;
    }
    if (!ifwin_formato(scr, &bpp, &fmt)) {
        TraceLine("ifwin: schermo non adatto (serve truecolor + Picasso96)");
        return 0;
    }
    P96Base = OpenLibrary((CONST_STRPTR)"Picasso96API.library", 0);
    if (!P96Base) {
        TraceLine("ifwin: Picasso96API non apribile");
        return 0;
    }

    n = 1 << depth;
    if (n > 256) n = 256;

    pixel = (LONG)w * (LONG)h;
    pal   = (ULONG *)AllocMem((ULONG)n * sizeof(ULONG), MEMF_PUBLIC | MEMF_CLEAR);
    chunk = (UBYTE *)AllocMem((ULONG)pixel, MEMF_PUBLIC);

    if (!pal || !chunk) {
        if (pal)   FreeMem(pal, (ULONG)n * sizeof(ULONG));
        if (chunk) FreeMem(chunk, (ULONG)pixel);
        CloseLibrary(P96Base); P96Base = NULL;
        TraceLine("ifwin: memoria insufficiente");
        return 0;
    }

    byteppx = ifwin_palette(cmap, ncol, depth, ehb, fmt, pal, n);

    bpr = w * byteppx;
    rgb = (ULONG *)AllocMem((ULONG)bpr * (ULONG)h, MEMF_PUBLIC);

    if (!rgb) {
        FreeMem(pal, (ULONG)n * sizeof(ULONG));
        FreeMem(chunk, (ULONG)pixel);
        CloseLibrary(P96Base); P96Base = NULL;
        TraceLine("ifwin: memoria insufficiente per l'immagine");
        return 0;
    }

    TraceLine("ifwin: converto i piani");
    /* PORT (11/11/26 sera): il passo di riga e' QUELLO CON CUI readpic() HA
       SCRITTO i piani: ((BMA_WIDTH + 15) / 16) * 2, dove BMA_WIDTH e' la
       larghezza della bitmap ALLOCATA (AllocBitMap la allinea). Con il passo
       "teorico" ((w + 15) / 16) * 2 un'immagine larga 360 (3_WOODLADY.IFF:
       46 byte contro 48) usciva storta, ogni riga spostata di 2 byte. */
    {
        ULONG rb = ((GetBitMapAttr((struct BitMap *)bm, BMA_WIDTH) + 15) / 16) * 2;
        UBYTE *pl[8];
        int k, dd = (bm->Depth > 8) ? 8 : (int)bm->Depth;

        /* PORT 1.1 (25/11/26): con il 68080 e l'interruttore Visore acceso
           (pagina AMMX del Vampire Center) i piani passano da C2P */
        for (k = 0; k < 8; k++) pl[k] = (k < dd) ? bm->Planes[k] : NULL;
        if (ammx_p2c(pl, rb, dd, w, h, chunk)) TraceLine("ifwin: piani -> chunky con AMMX");
        else chunky_da_bitmap(bm, rb, w, h, chunk);
    }

    if (ham == 6 || ham == 8) {
        /* PORT (11/11/26 sera): HAM6 / HAM8. Ogni pixel o prende un colore
           della palette, o TIENE i due componenti del pixel a sinistra e ne
           cambia uno (blu, rosso, verde). A inizio riga si parte dal colore 0.
           Prima l'HAM finiva sullo schermo dedicato (3_WOODLADY.IFF). */
        int bitv = ham - 2, x, y;                    /* bit del valore: 4 o 6 */
        UWORD maskv = (UWORD)((1 << bitv) - 1);
        UBYTE *src = chunk, *d = (UBYTE *)rgb;

        for (y = 0; y < h; y++) {
            ULONG r = 0, g = 0, b = 0;

            if (cmap && ncol > 0) { r = cmap[0]; g = cmap[1]; b = cmap[2]; }
            for (x = 0; x < w; x++) {
                UWORD v = *src++, ctl = (UWORD)(v >> bitv), val = (UWORD)(v & maskv);
                ULONG c8 = (bitv == 6) ? (ULONG)((val << 2) | (val >> 4)) : (ULONG)(val * 17);

                switch (ctl) {
                    case 0:
                        if (cmap && val < ncol) { r = cmap[val*3]; g = cmap[val*3+1]; b = cmap[val*3+2]; }
                        else r = g = b = c8;
                        break;
                    case 1: b = c8; break;
                    case 2: r = c8; break;
                    default: g = c8; break;
                }
                ifwin_px(d, byteppx, ifwin_colore(r, g, b, fmt));
                d += byteppx;
            }
        }
    }
    else if (byteppx == 4) {
        ULONG *d = rgb;
        for (i = 0; i < pixel; i++) d[i] = pal[chunk[i]];
    }
    else {
        UBYTE *d = (UBYTE *)rgb;
        for (i = 0; i < pixel; i++) {
            ULONG v = pal[chunk[i]];
            d[0] = (UBYTE)(v >> 16);
            d[1] = (UBYTE)(v >> 8);
            d[2] = (UBYTE)v;
            d += 3;
        }
    }
    TraceLine("ifwin: immagine pronta");

    FreeMem(chunk, (ULONG)pixel);
    FreeMem(pal, (ULONG)n * sizeof(ULONG));
    chunk = NULL; pal = NULL;

    return ifwin_finestra(scr, nome, rgb, bpr, byteppx, fmt, w, h, depth, idx, tot);
}


/* ======================================================================
 * PORT (11/11/26 sera): ILBM TRUECOLOR (24 o 32 piani, "deep ILBM").
 *
 * Niente palette: i piani 0-7 sono il rosso (bit 0 = il meno
 * significativo), 8-15 il verde, 16-23 il blu, 24-31 l'alfa (ignorato).
 * Una struct BitMap ha al massimo 8 piani, quindi si decodifica qui il BODY
 * riga per riga (compressione 0 o ByteRun1) direttamente nel formato dello
 * schermo. Prima questi file non si aprivano affatto (ZANY_BIRD- Peyomodifica
 * e simili): senza CMAP iffload.c usciva con "errore nel file IFF".
 * ====================================================================== */
static int ifwin_byterun1(const UBYTE **pp, const UBYTE *fine, UBYTE *dst, int n)
{
    const UBYTE *p = *pp;

    while (n > 0 && p < fine) {
        BYTE c = (BYTE)*p++;

        if (c >= 0) {
            int k = c + 1;
            if (k > n || p + k > fine) return 0;
            CopyMem((APTR)p, dst, k);
            p += k; dst += k; n -= k;
        }
        else if (c != -128) {
            int k = -c + 1;
            if (k > n || p >= fine) return 0;
            memset(dst, *p++, k);
            dst += k; n -= k;
        }
    }
    *pp = p;
    return n == 0;
}

int ifwin_mostra_profonda(struct Screen *scr, const char *nome,
                          const UBYTE *body, ULONG bodylen, int w, int h,
                          int depth, int comp, int masking, int idx, int tot)
{
    ULONG bpp, fmt, *rgb, pal1[1];
    UBYTE *riga, *d;
    const UBYTE *p = body, *fine = body + bodylen;
    int rowbytes = (int)IFWIN_ROWBYTES(w), piani, byteppx, bpr, x, y, k;

    if (!scr || !body || w < 1 || h < 1 || (depth != 24 && depth != 32) || comp > 1) {
        TraceLine("ifwin: ILBM profondo non gestito (piani o compressione)");
        return 0;
    }
    if (!ifwin_formato(scr, &bpp, &fmt)) return 0;
    if (!(P96Base = OpenLibrary((CONST_STRPTR)"Picasso96API.library", 0))) return 0;

    piani = depth + ((masking == 1) ? 1 : 0);     /* mskHasMask: un piano in piu' */
    byteppx = ifwin_palette(NULL, 0, 1, 0, fmt, pal1, 1);
    bpr = w * byteppx;

    rgb  = (ULONG *)AllocMem((ULONG)bpr * (ULONG)h, MEMF_PUBLIC);
    riga = (UBYTE *)AllocMem((ULONG)rowbytes * (ULONG)piani, MEMF_PUBLIC);
    if (!rgb || !riga) {
        if (rgb)  FreeMem(rgb, (ULONG)bpr * (ULONG)h);
        if (riga) FreeMem(riga, (ULONG)rowbytes * (ULONG)piani);
        CloseLibrary(P96Base); P96Base = NULL;
        TraceLine("ifwin: memoria insufficiente (ILBM profondo)");
        return 0;
    }

    TraceLine("ifwin: decodifico ILBM a 24 bit");
    d = (UBYTE *)rgb;
    for (y = 0; y < h; y++) {
        for (k = 0; k < piani; k++) {
            UBYTE *dst = riga + k * rowbytes;

            if (comp == 1) {
                if (!ifwin_byterun1(&p, fine, dst, rowbytes)) memset(dst, 0, rowbytes);
            }
            else {
                if (p + rowbytes <= fine) { CopyMem((APTR)p, dst, rowbytes); p += rowbytes; }
                else memset(dst, 0, rowbytes);
            }
        }
        for (x = 0; x < w; x++) {
            ULONG c[3] = { 0, 0, 0 };
            int byte = x >> 3, bit = 7 - (x & 7), comp3;

            for (comp3 = 0; comp3 < 3; comp3++) {
                const UBYTE *pl = riga + (comp3 * 8) * rowbytes + byte;
                ULONG v = 0;
                int j;

                for (j = 7; j >= 0; j--)
                    v = (v << 1) | ((pl[j * rowbytes] >> bit) & 1);
                c[comp3] = v;
            }
            ifwin_px(d, byteppx, ifwin_colore(c[0], c[1], c[2], fmt));
            d += byteppx;
        }
    }
    FreeMem(riga, (ULONG)rowbytes * (ULONG)piani);
    TraceLine("ifwin: immagine pronta (24 bit)");

    return ifwin_finestra(scr, nome, rgb, bpr, byteppx, fmt, w, h, depth, idx, tot);
}


/* ======================================================================
 * PORT (13/11/26, idea da dopus4-os3 4.17 "Show function will use datatypes
 * if it fails to load IFF file"): immagini NON IFF (PNG, JPEG, GIF, BMP...:
 * tutto cio' che e' installato in SYS:Classes/DataTypes) nella STESSA finestra
 * RTG delle IFF. Si chiede a datatypes.library di decodificare il file in
 * truecolor (PMODE_V43) e si leggono i pixel in RGB con PDTM_READPIXELARRAY;
 * poi si convertono nel formato dello schermo come per gli ILBM a 24 bit.
 * Ritorna 0 se il file non e' un'immagine riconosciuta o manca qualcosa
 * (datatypes, Picasso96, memoria): chi chiama da' il solito errore.
 * ====================================================================== */
int ifwin_mostra_datatype(struct Screen *scr, const char *nome, int idx, int tot)
{
    struct Library *DataTypesBase = NULL;
    Object *o = NULL;
    struct BitMapHeader *bmh = NULL;
    ULONG bpp, fmt, *rgb = NULL, pal1[1];
    UBYTE *riga = NULL, *d;
    int w, h, y, x, byteppx, bpr, ok = 0;

    if (!scr || !nome) return 0;
    if (!ifwin_formato(scr, &bpp, &fmt)) return 0;
    if (!(DataTypesBase = OpenLibrary((CONST_STRPTR)"datatypes.library", 39))) return 0;

    if (!(o = NewDTObject((APTR)nome,
                          DTA_GroupID,   GID_PICTURE,
                          PDTA_DestMode, PMODE_V43,
                          PDTA_Remap,    FALSE,
                          TAG_END))) {
        TraceLine("ifwin: datatypes non riconosce il file");
        CloseLibrary(DataTypesBase);
        return 0;
    }
    DoDTMethod(o, NULL, NULL, DTM_PROCLAYOUT, 0, TRUE);   /* PORT: GInfo = 0 */
    GetDTAttrs(o, PDTA_BitMapHeader, (ULONG)&bmh, TAG_END);
    if (!bmh || bmh->bmh_Width < 1 || bmh->bmh_Height < 1 ||
        bmh->bmh_Width > 8192 || bmh->bmh_Height > 8192) {
        TraceLine("ifwin: datatypes, dimensioni non valide");
        goto fine;
    }
    w = bmh->bmh_Width; h = bmh->bmh_Height;

    if (!(P96Base = OpenLibrary((CONST_STRPTR)"Picasso96API.library", 0))) goto fine;
    byteppx = ifwin_palette(NULL, 0, 1, 0, fmt, pal1, 1);
    bpr = w * byteppx;
    rgb  = (ULONG *)AllocMem((ULONG)bpr * (ULONG)h, MEMF_PUBLIC);
    riga = (UBYTE *)AllocMem((ULONG)w * 3, MEMF_PUBLIC);
    if (!rgb || !riga) {
        TraceLine("ifwin: memoria insufficiente (datatypes)");
        if (rgb) { FreeMem(rgb, (ULONG)bpr * (ULONG)h); rgb = NULL; }
        CloseLibrary(P96Base); P96Base = NULL;
        goto fine;
    }

    /* riga per riga: niente buffer RGB grande quanto l'immagine intera */
    d = (UBYTE *)rgb;
    for (y = 0; y < h; y++) {
        if (!DoMethod(o, PDTM_READPIXELARRAY, (ULONG)riga, PBPAFMT_RGB, (ULONG)w * 3,
                      0, (ULONG)y, (ULONG)w, 1))
            memset(riga, 0, (ULONG)w * 3);
        for (x = 0; x < w; x++) {
            UBYTE *p = riga + x * 3;
            ifwin_px(d, byteppx, ifwin_colore(p[0], p[1], p[2], fmt));
            d += byteppx;
        }
    }
    FreeMem(riga, (ULONG)w * 3); riga = NULL;
    DisposeDTObject(o); o = NULL;
    CloseLibrary(DataTypesBase); DataTypesBase = NULL;
    TraceLine("ifwin: immagine pronta (datatypes)");

    /* rgb e P96Base passano a ifwin_finestra, che li libera */
    return ifwin_finestra(scr, nome, rgb, bpr, byteppx, fmt, w, h, 24, idx, tot);

fine:
    if (riga) FreeMem(riga, (ULONG)w * 3);
    if (o) DisposeDTObject(o);
    if (DataTypesBase) CloseLibrary(DataTypesBase);
    return ok;
}

/* ======================================================================
 * PORT 1.1.1 (30/11/26): PNG, JPEG, GIF... anche con "schermo dedicato".
 * Prima la strada dei datatypes esisteva solo in finestra: con lo schermo
 * dedicato scelto nel Vampire Center gli IFF andavano sullo schermo esterno
 * ma le altre immagini non si aprivano ("non e' un ILBM"). Ora si apre uno
 * schermo nello stesso modo del Workbench (RTG: colori veri) e l'immagine si
 * mostra li' con lo stesso codice della finestra (dalla 1.1.2 a schermo
 * pieno, senza finestra: vedi ifwin_pieno); alla fine (clic, Esc,
 * tasto destro) lo schermo si chiude. Ritorna come ifwin_mostra_datatype:
 * 0 = non riuscito (chi chiama da' il solito errore).
 * ====================================================================== */
int ifwin_mostra_datatype_schermo(const char *nome, int idx, int tot, int attesa)
{
    struct Screen *scr;
    int a = 0;

    scr = OpenScreenTags(NULL,
                         SA_LikeWorkbench, TRUE,
                         SA_Title,         (ULONG)"DOpus4 Vampire",
                         SA_ShowTitle,     FALSE,
                         SA_Quiet,         TRUE,
                         SA_Behind,        TRUE,
                         SA_Type,          CUSTOMSCREEN,
                         TAG_END);
    if (!scr) {
        TraceLine("ifwin: schermo dedicato per datatypes non si apre");
        return 0;
    }
    if (ifwin_possibile(scr)) {
        ifwin_pieno = 1; ifwin_attesa = attesa;
        a = ifwin_mostra_datatype(scr, nome, idx, tot);
        ifwin_pieno = 0; ifwin_attesa = 0;
    }
    else TraceLine("ifwin: lo schermo dedicato non e' RTG, niente datatypes");
    CloseScreen(scr);
    return a;
}

/* PORT 1.1.2 (20/12/26): lo schermo nero che resta dietro fra un'immagine e
   l'altra dello Show multiplo. Quello del 1992 e' un modo chipset a bassa
   risoluzione: sulla V4 il cambio di modo puo' lasciare il monitor tutto
   grigio (visto il 10/11). Con Picasso96 se ne apre uno nel modo del
   Workbench. NULL = non si puo': chi chiama usa quello vecchio. */
struct Screen *ifwin_schermo_nero(void)
{
    struct Screen *scr;

    if (!(scr = OpenScreenTags(NULL,
                               SA_LikeWorkbench, TRUE,
                               SA_ShowTitle,     FALSE,
                               SA_Quiet,         TRUE,
                               SA_Behind,        TRUE,
                               SA_Type,          CUSTOMSCREEN,
                               TAG_END))) return NULL;
    if (!ifwin_possibile(scr) ||
        !(P96Base = OpenLibrary((CONST_STRPTR)"Picasso96API.library", 0))) {
        CloseScreen(scr);
        return NULL;
    }
    ifwin_nero(&scr->RastPort, scr->Width, scr->Height);
    CloseLibrary(P96Base);
    P96Base = NULL;
    ScreenToFront(scr);
    return scr;
}
