/* iconwin.c - PORT ADDITION 1.1 (25/11/26), non e' codice originale.
 *
 * Mostra un'icona (.info) in una FINESTRA sullo schermo di DOpus, disegnata
 * da icon.library V44+ (DrawIconStateA): icone a colori (GlowIcons, NewIcons,
 * PNG) rimappate sullo schermo vero, stato normale e selezionato affiancati.
 *
 * Perche': il vecchio readicon() apriva uno schermo proprio a pochi colori e
 * con icon.library V44 la profondita' restava NON inizializzata: sul 3.9 si
 * vedeva uno schermo intero azzurro con la sola sagoma nera (segnalazione
 * utente 21/11/26). Qui niente schermo nuovo, niente palette da indovinare.
 *
 * Ritorna: 0 = non mostrata (chi chiama usa il vecchio metodo),
 *          1 = mostrata, avanti (clic, Q, spazio),
 *          2 = mostrata, l'utente vuole uscire (ESC, tasto destro, chiusura):
 *              ferma anche la serie dello Show.
 */
#include "dopus.h"
#include <workbench/icon.h>
#include <intuition/imageclass.h>
#include "trace.h"

#define ICW_MARGINE 16

int iconwin_mostra(struct Screen *scr, const char *nome)
{
    struct DiskObject *dobj;
    struct Window *win;
    struct Rectangle r;
    struct RastPort trp;
    char titolo[160];
    int iw, ih, ww, wh, x1, x2, y, fatto = 0, esci = 0, premuto = 0;

    if (!scr || !nome || !IconBase || IconBase->lib_Version < 44) return 0;

    if (!(dobj = GetIconTags((STRPTR)nome,
                             ICONGETA_Screen,     (ULONG)scr,
                             ICONGETA_RemapIcon,  TRUE,
                             TAG_END))) {
        TraceLine("iconwin: GetIconTags fallita");
        return 0;
    }

    /* misura dell'icona senza cornice e senza scritta */
    InitRastPort(&trp);
    if (!GetIconRectangleA(&trp, dobj, NULL, &r, NULL)) {
        r.MinX = r.MinY = 0;
        r.MaxX = r.MaxY = 63;
    }
    iw = r.MaxX - r.MinX + 1;
    ih = r.MaxY - r.MinY + 1;
    if (iw < 1 || iw > 1024 || ih < 1 || ih > 1024) {
        FreeDiskObject(dobj);
        return 0;
    }

    ww = iw * 2 + ICW_MARGINE * 3;
    wh = ih + ICW_MARGINE * 2;
    if (ww < 200) ww = 200;

    lsprintf(titolo, "%s.info - clic avanti, ESC esci",
             (char *)FilePart((STRPTR)nome));

    win = OpenWindowTags(NULL,
            WA_CustomScreen, (ULONG)scr,
            WA_InnerWidth,   (ULONG)ww,
            WA_InnerHeight,  (ULONG)wh,
            WA_Left,         (ULONG)((scr->Width  - ww) / 2),
            WA_Top,          (ULONG)((scr->Height - wh) / 2),
            WA_Title,        (ULONG)titolo,
            WA_AutoAdjust,   TRUE,
            WA_Flags,        WFLG_DRAGBAR | WFLG_DEPTHGADGET | WFLG_CLOSEGADGET |
                             WFLG_ACTIVATE | WFLG_RMBTRAP | WFLG_SMART_REFRESH,
            WA_IDCMP,        IDCMP_CLOSEWINDOW | IDCMP_REFRESHWINDOW |
                             IDCMP_VANILLAKEY | IDCMP_MOUSEBUTTONS,
            TAG_END);
    if (!win) {
        TraceLine("iconwin: finestra non aperta");
        FreeDiskObject(dobj);
        return 0;
    }

    /* le due icone centrate: normale a sinistra, selezionata a destra */
    x1 = win->BorderLeft + (ww - (iw * 2 + ICW_MARGINE)) / 2 - r.MinX;
    x2 = x1 + iw + ICW_MARGINE;
    y  = win->BorderTop + (wh - ih) / 2 - r.MinY;

#define ICW_DISEGNA() do { \
        DrawIconStateA(win->RPort, dobj, NULL, x1, y, IDS_NORMAL, NULL); \
        DrawIconStateA(win->RPort, dobj, NULL, x2, y, IDS_SELECTED, NULL); \
    } while (0)

    ICW_DISEGNA();
    TraceLine("iconwin: icona mostrata");

    while (!fatto) {
        struct IntuiMessage *msg;

        Wait(1L << win->UserPort->mp_SigBit);
        while ((msg = (struct IntuiMessage *)GetMsg(win->UserPort))) {
            ULONG cls = msg->Class;
            UWORD code = msg->Code;

            ReplyMsg((struct Message *)msg);
            switch (cls) {
                case IDCMP_CLOSEWINDOW:
                    fatto = esci = 1;
                    break;
                case IDCMP_REFRESHWINDOW:
                    BeginRefresh(win);
                    ICW_DISEGNA();
                    EndRefresh(win, TRUE);
                    break;
                case IDCMP_VANILLAKEY:
                    if (code == 27) fatto = esci = 1;
                    else if (code == 'q' || code == 'Q' || code == ' ' || code == 13) fatto = 1;
                    break;
                case IDCMP_MOUSEBUTTONS:
                    if (code == MENUDOWN) fatto = esci = 1;
                    /* PORT 1.1.2: conta solo un clic cominciato QUI. DOpus apre alla
                       pressione del secondo clic: il suo rilascio arrivava a
                       questa finestra e la chiudeva appena aperta. */
                    else if (code == SELECTDOWN) premuto = 1;
                    else if (code == SELECTUP && premuto) fatto = 1;
                    break;
                default:
                    break;
            }
        }
    }

    CloseWindow(win);
    FreeDiskObject(dobj);
    return esci ? 2 : 1;
}
