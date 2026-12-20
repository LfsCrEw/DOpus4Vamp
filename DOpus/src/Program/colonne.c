/* colonne.c - PORT ADDITION 1.1 (25/11/26): larghezza delle colonne col mouse.
 *
 * Richiesta di SkIzZoLFs: nelle liste le colonne (nome, commento, tipo...)
 * hanno una larghezza fissa scelta in ConfigOpus (Formato liste). Ora si
 * possono allargare o stringere direttamente nella lista:
 *
 *   Ctrl + tasto sinistro su una colonna, poi trascinare a destra/sinistra.
 *
 * La lista si ridisegna dal vivo; la barra di stato dice colonna e larghezza.
 * Tasto destro o Esc = annulla e torna come prima. La nuova larghezza resta
 * nella configurazione in memoria (config_changed: all'uscita DOpus chiede
 * se salvarla, come per ogni altra modifica).
 *
 * Si allargano solo le colonne a larghezza variabile: nome, commento, tipo
 * file, proprietario, gruppo (gli stessi campi della finestra Formato liste,
 * con gli stessi limiti). Dimensione, protezioni e data hanno una misura
 * fissa (la data si accorcia da ConfigOpus, Formato data).
 */
#include "dopus.h"
#include "vloc.h"
#include "trace.h"

/* stessi limiti di ConfigOpus (Config/data.c maxlength[], minimo 5) */
static const int col_max[5] = { 64, 80, 40, 32, 32 };

/* larghezza in caratteri di una colonna come la scrive buildfileliststring;
   *k = indice in displaylength (-1 = colonna a misura fissa) */
static int col_larg(int win, int tipo, int *k)
{
    *k = -1;
    switch (tipo) {
    case DISPLAY_NAME:     *k = 0; return config->displaylength[win][0] > 0 ? config->displaylength[win][0] : 28;
    case DISPLAY_SIZE:     return ((config->listerdisplayflags[win] & SIZE_KMG) == SIZE_KMG) ? 6 : 10;
    case DISPLAY_PROTECT:  return 9;
    case DISPLAY_DATE:     return larghezza_data() + 1;
    case DISPLAY_COMMENT:  *k = 1; return config->displaylength[win][1];
    case DISPLAY_FILETYPE: *k = 2; return config->displaylength[win][2];
    case DISPLAY_OWNER:    if (!AccountsBase) return 0; *k = 3; return config->displaylength[win][3];
    case DISPLAY_GROUP:    if (!AccountsBase) return 0; *k = 4; return config->displaylength[win][4];
    case DISPLAY_NETPROT:  return AccountsBase ? 10 : 0;
    }
    return 0;
}

static void col_stato(int k, int larg)
{
    static const int nomi[5] = { VS_COL_NAME, VS_COL_COMMENT, VS_COL_TYPE, VS_COL_OWNER, VS_COL_GROUP };
    char buf[80];

    lsprintf(buf, S(VS_COL_WIDTH), S(nomi[k]), (long)larg);
    dostatustext(buf);
}

/* Ctrl+clic in una lista. Ritorna 1 se il clic e' stato usato qui. */
int colonne_trascina(int win, int x)
{
    struct DirectoryWindow *dw = dopus_curwin[win];
    int c, a, pos = 0, w, k = -1, orig, cur, fine = 0, annulla = 0;

    if (!dw || dw->total <= 0 || !dw->firstentry ||
        dw->firstentry->type == ENTRY_CUSTOM || dw->firstentry->type == ENTRY_DEVICE)
        return 0;

    c = (x - scrdata_dirwin_xpos[win]) / (int)scrdata_font_xsize + dw->hoffset;
    for (a = 0; a <= DISPLAY_LAST; a++) {
        int t = config->displaypos[win][a], kk;

        if (t < 0) break;
        w = col_larg(win, t, &kk);
        if (c >= pos && c < pos + w) { k = kk; break; }
        pos += w;
    }
    if (a > DISPLAY_LAST || config->displaypos[win][a] < 0) return 0;   /* oltre l'ultima */
    if (k < 0) {                                       /* colonna a misura fissa */
        dostatustext(S(VS_COL_FIXED));
        return 1;
    }

    orig = cur = config->displaylength[win][k];
    if (orig <= 0) orig = cur = 28;
    col_stato(k, cur);
    dtrace("COLONNE: trascino\n");

    Window->Flags |= WFLG_REPORTMOUSE;
    while (!fine) {
        while (getintuimsg()) {
            ULONG class = IMsg->Class;
            USHORT code = IMsg->Code;
            WORD mx = IMsg->MouseX;

            ReplyMsg((struct Message *)IMsg);
            if (class == IDCMP_MOUSEBUTTONS) {
                if (code == MENUDOWN) { annulla = 1; fine = 1; break; }
                if (code == SELECTUP) { fine = 1; break; }
            }
            else if (class == IDCMP_RAWKEY && code == 0x45) { annulla = 1; fine = 1; break; }
            else if (class == IDCMP_MOUSEMOVE) {
                int n = orig + (mx - x) / (int)scrdata_font_xsize;

                if (n < 5) n = 5;
                else if (n > col_max[k]) n = col_max[k];
                if (n != cur) {
                    cur = n;
                    config->displaylength[win][k] = cur;
                    refreshwindow(win, 1);
                    col_stato(k, cur);
                }
            }
        }
        if (!fine) Wait(1 << Window->UserPort->mp_SigBit);
    }
    Window->Flags &= ~WFLG_REPORTMOUSE;

    if (annulla && cur != orig) {
        config->displaylength[win][k] = orig;
        refreshwindow(win, 1);
        cur = orig;
    }
    if (cur != orig) config_changed = 1;
    okay();
    return 1;
}
