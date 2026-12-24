/* fumetto.c - PORT ADDITION (13/11/26): fumetto con il nome completo.
 *
 * Idea di SkIzZoLFs (LfsCrew) per DOpus4 Vampire: nelle liste i nomi piu'
 * lunghi della colonna nome vengono tagliati e non se ne vede nemmeno
 * l'estensione. Tenendo il puntatore FERMO (circa mezzo secondo) su un nome
 * tagliato compare un piccolo fumetto accanto al puntatore con il nome
 * intero. Sparisce appena il puntatore cambia riga o si fa qualsiasi altra
 * cosa (clic, tasto, finestra non attiva, DOpus occupato).
 *
 * Come funziona: la finestra principale riceve IDCMP_INTUITICKS (circa 10
 * al secondo e SOLO mentre e' attiva, quindi niente traffico quando non la
 * si usa); doidcmp.c chiama fumetto_tick() a ogni battito e
 * fumetto_chiudi() per ogni altro messaggio. Non si attiva WFLG_REPORTMOUSE
 * (inonderebbe DOpus di messaggi di movimento).
 *
 * Il fumetto e' una finestra senza bordi e senza IDCMP, che non prende
 * l'attivazione: DOpus resta la finestra attiva.
 */
#include "dopus.h"
#include "vloc.h"

extern void TraceLine(const char *);     /* port/trace.c */

#define FUMETTO_ATTESA 5        /* battiti (~0,5 s) prima di mostrarlo */
#define INFO_ATTESA    7        /* fumetto informazioni: ~0,7 s */
#define INFO_RIGHE     6
#define FUMETTO_DURATA 80       /* PORT 1.1.4: ~8 s, poi si chiude da solo */

/* PORT 1.1 (25/11/26): con GENERAL_INFOBALLOON (ConfigOpus, Operazioni ->
   Generale) il fumetto compare su OGNI file o cassetto e mostra nome,
   dimensione, data, protezioni, commento e tipo; cosi' nelle liste bastano
   poche colonne. Senza l'opzione resta il fumetto di prima (solo il nome,
   solo se tagliato). Sparisce come prima al primo clic o tasto. */

static struct Window *fumetto = NULL;
static int  f_win = -1, f_riga = -1, f_off = -1, f_fermo = 0;
/* PORT 1.1.4 (24/12/26): f_basta = gia' mostrato (o clic/tasto) su questo
   punto: non si riapre finche' il puntatore non si muove. Prima dopo un clic
   si metteva f_fermo = -1000, che pero' SCADEVA dopo circa 100 secondi: il
   fumetto si apriva da solo ad Amiga incustodita e restava aperto per
   sempre; e dopo ogni notifica si chiudeva e riapriva da capo. L'utente ha
   trovato due volte l'Amiga bloccata con un fumetto aperto. */
static int  f_basta = 0, f_aperto = 0;
static WORD f_mx = -1, f_my = -1;

/* chiude il fumetto; il conteggio del "puntatore fermo" NON si azzera qui:
   DOpus viene svegliato spesso da altro (orologio, notifiche delle cartelle,
   porte ARexx/agente) e azzerarlo a ogni risveglio impediva al fumetto di
   comparire. Lo azzerano il movimento del puntatore e i clic/tasti
   (fumetto_ferma(1)). */
void fumetto_chiudi(void)
{
    if (fumetto) {
#ifdef DOpus_DIAG
        diagmark("fumetto chiudo");     /* PORT (14/11/26): build diagnostica */
#endif
        CloseWindow(fumetto);
        fumetto = NULL;
        f_basta = 1;
        TraceLine("FUMETTO: chiuso");
#ifdef DOpus_DIAG
        diagmark("fumetto chiuso");
#endif
    }
}

/* chiude il fumetto e spegne i battiti (prima di ogni altra operazione) */
void fumetto_ferma(int azzera)
{
    fumetto_chiudi();
    if (azzera) f_basta = 1;        /* dopo un clic/tasto: non si riapre li' */
    if (Window && (Window->IDCMPFlags & IDCMP_INTUITICKS))
        ModifyIDCMP(Window, Window->IDCMPFlags & ~IDCMP_INTUITICKS);
}

/* voce mostrata alla riga `riga` della lista `win`, o NULL */
static struct Directory *voce_alla_riga(int win, int riga)
{
    struct Directory *d;
    int a;

    if (!dopus_curwin[win]) return NULL;
    a = riga + dopus_curwin[win]->offset;
    if (riga < 0 || riga >= (int)scrdata_dispwin_lines || a >= dopus_curwin[win]->total)
        return NULL;
    d = dopus_curwin[win]->firstentry;
    while (d && a--) d = d->next;
    return d;
}

/* il nome e' tagliato nella colonna? (stessa misura di buildfileliststring) */
static int nome_tagliato(struct Directory *d, int win)
{
    int namelen;

    if (!d || !d->name[0]) return 0;
    if (ENTRYTYPE(d->type) != ENTRY_FILE && ENTRYTYPE(d->type) != ENTRY_DIRECTORY)
        return 0;
    namelen = config->displaylength[win][DISPLAY_NAME];
    if (namelen <= 0) namelen = 28;
    /* con lo scorrimento orizzontale l'inizio del nome puo' essere nascosto */
    if (dopus_curwin[win]->hoffset > 0) return 1;
    return ((int)strlen(d->name) > namelen);
}

static int info_valore(struct Directory *d, int n, char *buf, int max)
{
    char *v = NULL;

    buf[0] = 0;
    switch (n) {
    case 0:
        /* PORT 1.1.4: come nella lista, nome UTF-8 mostrato in ISO-8859-1 */
        if (kb_opt_utf8 && utf8_to_latin1(d->name, buf, max)) return 1;
        v = d->name;
        break;
    case 1:
        if (ENTRYTYPE(d->type) == ENTRY_DIRECTORY) {
            if (d->size >= 0) { char t[24]; lsprintf(buf, S(VS_FB_DIRSIZE), num64(t, d->size)); }
            else strcpy(buf, S(VS_FB_DIR));
        }
        else { char t[24]; lsprintf(buf, S(VS_FB_BYTES), num64(t, d->size)); }
        return 1;
    case 2:
        v = d->datebuf;
        while (*v == ' ') v++;
        break;
    case 3: v = d->protbuf; break;
    case 4: v = d->comment; break;
    case 5: v = d->description; break;
    }
    if (!v || !*v) return 0;
    strncpy(buf, v, max - 1);
    buf[max - 1] = 0;
    return 1;
}

static void apri_fumetto(struct Directory *d, WORD mx, WORD my, int info)
{
    static const int etich[INFO_RIGHE] = { VS_FB_NAME, VS_FB_SIZE, VS_FB_DATE,
                                           VS_FB_PROT, VS_FB_COMMENT, VS_FB_TYPE };
    struct Screen *scr = Window->WScreen;
    struct TextFont *font = scr_font[FONT_DIRS] ? scr_font[FONT_DIRS] : scr->RastPort.Font;
    struct RastPort rp;
    char val[INFO_RIGHE][FILEBUF_SIZE + 4];
    int lun[INFO_RIGHE], usa[INFO_RIGHE];
    int n, righe = 0, colet = 0, colv = 0, larg, alt, sx, sy, y;

    InitRastPort(&rp);
    SetFont(&rp, font);

    for (n = 0; n < INFO_RIGHE; n++) {
        usa[n] = (info || n == 0) ? info_valore(d, n, val[n], sizeof(val[n])) : 0;
        if (!usa[n]) continue;
        righe++;
        lun[n] = strlen(val[n]);
        if (info) {
            int e = TextLength(&rp, (STRPTR)S(etich[n]), strlen(S(etich[n])));
            if (e > colet) colet = e;
        }
    }
    if (info) colet += TextLength(&rp, (STRPTR)":  ", 3);
    for (n = 0; n < INFO_RIGHE; n++) {
        int w;
        if (!usa[n]) continue;
        /* piu' largo dello schermo: si taglia */
        while (lun[n] > 1 && colet + TextLength(&rp, val[n], lun[n]) + 8 > scr->Width) --lun[n];
        w = TextLength(&rp, val[n], lun[n]);
        if (w > colv) colv = w;
    }
    larg = colet + colv + 8;
    alt  = righe * font->tf_YSize + 4;

    /* accanto al puntatore, sempre dentro lo schermo */
    sx = Window->LeftEdge + mx + 12;
    sy = Window->TopEdge + my + 14;
    if (sx + larg > scr->Width)  sx = scr->Width - larg;
    if (sy + alt  > scr->Height) sy = Window->TopEdge + my - alt - 4;
    if (sx < 0) sx = 0;
    if (sy < 0) sy = 0;

#ifdef DOpus_DIAG
    diagmark("fumetto apro");
#endif
    fumetto = OpenWindowTags(NULL,
        WA_CustomScreen, (ULONG)scr,
        WA_Left,         (ULONG)sx,
        WA_Top,          (ULONG)sy,
        WA_Width,        (ULONG)larg,
        WA_Height,       (ULONG)alt,
        WA_Borderless,   TRUE,
        WA_Activate,     FALSE,
        WA_RMBTrap,      TRUE,
        WA_SimpleRefresh,TRUE,
        WA_NoCareRefresh,TRUE,
        WA_IDCMP,        0,
        TAG_END);
    f_aperto = 0;
    if (!fumetto) { f_basta = 1; return; }      /* PORT 1.1.4: niente tentativi a raffica */
    TraceLine("FUMETTO: aperto");

    {
        struct RastPort *r = fumetto->RPort;

        SetFont(r, font);
        SetDrMd(r, JAM1);
        SetAPen(r, screen_pens[config->filesbg].pen);      /* fondo come la lista */
        RectFill(r, 0, 0, larg - 1, alt - 1);
        SetAPen(r, screen_pens[config->filesfg].pen);      /* bordo e testo */
        Move(r, 0, 0); Draw(r, larg - 1, 0); Draw(r, larg - 1, alt - 1);
        Draw(r, 0, alt - 1); Draw(r, 0, 0);
        y = 2 + font->tf_Baseline;
        for (n = 0; n < INFO_RIGHE; n++) {
            if (!usa[n]) continue;
            if (info) {
                Move(r, 4, y);
                Text(r, (STRPTR)S(etich[n]), strlen(S(etich[n])));
                Text(r, (STRPTR)":", 1);
            }
            Move(r, 4 + colet, y);
            Text(r, val[n], lun[n]);
            y += font->tf_YSize;
        }
    }
#ifdef DOpus_DIAG
    diagmark("fumetto disegnato");
#endif
}

void fumetto_tick(void)
{
    WORD mx, my;
    int w, win = -1, riga = -1;

    if (!Window || status_iconified || !(Window->Flags & WFLG_WINDOWACTIVE)) {
        fumetto_chiudi();
        return;
    }
    mx = Window->MouseX;
    my = Window->MouseY;

    for (w = 0; w < 2; w++) {
        if (mx >= scrdata_dirwin_xpos[w] && mx < scrdata_dirwin_xpos[w] + scrdata_dirwin_width[w] &&
            my >= scrdata_dirwin_ypos[w] && my < scrdata_dirwin_ypos[w] + scrdata_dirwin_height) {
            win = w;
            riga = (my - scrdata_dirwin_ypos[w]) / scrdata_font_ysize;
            break;
        }
    }

    /* puntatore fuori dalle liste, o su un'altra riga/scorrimento: si riparte */
    if (win < 0 || win != f_win || riga != f_riga ||
        dopus_curwin[win]->offset != f_off || mx != f_mx || my != f_my) {
        if (fumetto && (win != f_win || riga != f_riga || win < 0 ||
                        (win >= 0 && dopus_curwin[win]->offset != f_off)))
            fumetto_chiudi();
        f_win = win; f_riga = riga; f_mx = mx; f_my = my;
        f_off = (win >= 0) ? dopus_curwin[win]->offset : -1;
        f_fermo = 0;
        f_basta = 0;
        return;
    }

    if (fumetto) {
        if (++f_aperto >= FUMETTO_DURATA) fumetto_chiudi();
        return;
    }
    if (f_basta) return;
    /* menu aperto (anche con MagicMenu e simili): non si aprono finestre */
    if (Window->Flags & WFLG_MENUSTATE) return;
    {
        int info = (config->generalflags & GENERAL_INFOBALLOON) != 0;
        struct Directory *d;

        if (++f_fermo < (info ? INFO_ATTESA : FUMETTO_ATTESA)) return;
        d = voce_alla_riga(win, riga);
        if (!d) return;
        if (info) {
            if (d->name[0] && (ENTRYTYPE(d->type) == ENTRY_FILE ||
                               ENTRYTYPE(d->type) == ENTRY_DIRECTORY))
                apri_fumetto(d, mx, my, 1);
            else f_basta = 1;
        }
        else if (!(config->generalflags2 & GENERAL2_NONAMEBALLOON) && nome_tagliato(d, win))
            apri_fumetto(d, mx, my, 0);
        else f_basta = 1;
    }
}
