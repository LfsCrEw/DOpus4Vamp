/* DOpus_Tasti.c - PORT 1.1.5 (26/12/26): pannelli di pulsanti in finestre a
 * parte, accanto a DOpus (idea dell'utente).
 *
 * Ogni pannello e' una finestra con una griglia di pulsanti fatti come quelli
 * di DOpus: nome, colori, funzione col clic sinistro e una col destro, tasto,
 * flag, stack. Il clic si manda a DOpus, che lo esegue come un pulsante suo.
 *
 * Un solo processo per ogni DOpus aperto, tante finestre. Messaggi:
 * port/tastiporta.h. Pannelli: S:DOpusTasti/<nome>.tasti, testo leggibile.
 * Fermo non consuma niente: nessun timer, si aspettano solo segnali.
 *
 * Mouse: clic = esegue, destro = seconda funzione, Maiuscole+clic (o menu
 * "Modifica i pulsanti") = modifica, clic su una casella vuota = modifica.
 * Il menu si apre col destro fuori dai pulsanti (barra del titolo).
 *
 * Ogni pannello si iconifica da solo (barra del titolo o icona sul Workbench)
 * e puo' restare fuori quando DOpus diventa un'icona.
 */
#include <stdarg.h>
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/ports.h>
#include <dos/dos.h>
#include <dos/dosextens.h>
#include <devices/inputevent.h>
#include <intuition/intuition.h>
#include <intuition/gadgetclass.h>
#include <intuition/icclass.h>
#include <intuition/classes.h>
#include <intuition/classusr.h>
#include <intuition/imageclass.h>
#include <intuition/sghooks.h>
#include <libraries/gadtools.h>
#include <libraries/asl.h>
#include <workbench/workbench.h>
#include <graphics/gfxbase.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/gadtools.h>
#include <proto/asl.h>
#include <proto/keymap.h>
#include <proto/wb.h>
#include <proto/icon.h>
#include <clib/alib_protos.h>
#include <string.h>
#include <stdlib.h>
#include <stddef.h>
#include <strings.h>
#define stricmp strcasecmp
#include <dopus/config.h>
#ifndef FILEBUF_SIZE
#define FILEBUF_SIZE 108                /* dopus/dopusbase.h, che qui porterebbe tutto DOpus */
#endif
#include <dopus/dopusmessage.h>
#include "tastiporta.h"
#include "trace.h"
#include "vloc.h"

static const char tasti_ver[] __attribute__((used)) = "$VER: DOpus_Tasti 1.0 (26.12.2026)";

struct IntuitionBase *IntuitionBase = NULL;
struct GfxBase       *GfxBase = NULL;
struct Library       *GadToolsBase = NULL, *AslBase = NULL, *KeymapBase = NULL;
struct Library       *WorkbenchBase = NULL, *IconBase = NULL;

extern struct Hook *appunti_hook_campi(void);   /* port/appunti.c */
extern void appunti_ferma(void);
extern void NewList(struct List *);             /* amiga.lib */

#define CARTELLA  "S:DOpusTasti"
#define ESTENS    ".tasti"
#define NOMEMAX   24                    /* con .tasti sta nei 30 caratteri di FFS */
#define MAXT      512                   /* caselle di un pannello */
#define MAXCOL    20
#define QUALI (IEQUALIFIER_LSHIFT|IEQUALIFIER_RSHIFT|IEQUALIFIER_CONTROL|IEQUALIFIER_LALT|\
               IEQUALIFIER_RALT|IEQUALIFIER_LCOMMAND|IEQUALIFIER_RCOMMAND)

struct Tasto { struct TastoDati d[2]; };        /* clic sinistro, clic destro */

struct Pannello {
    struct Pannello *next;
    char   nome[32];
    int    col, righe, tot;             /* colonne, righe da mostrare, righe in tutto */
    int    x, y, w, h;                  /* finestra (w,h = interno); w 0 = da calcolare */
    int    avvio;                       /* si apre con DOpus */
    int    fuori;                       /* resta quando DOpus diventa un'icona */
    int    ridotto;                     /* iconificato */
    int    comeicona;                   /* ridotto a: 0 barra del titolo, 1 icona sul Workbench */
    int    bx, by;                      /* posto della barra */
    struct Tasto *t[MAXT];
    /* a finestra aperta */
    int    mostra;                      /* aperto dall'utente: torna con DOpus */
    int    sporco, modifica, scorr, vis, premuto, lato, maiusc;
    char   titolo[64];
    struct Window *win;
    struct Menu   *menu;
    struct Gadget *prop, *icg;
    struct Image  *icimg;
    int    ax, ay, aw, ah;              /* com'e' stata aperta: diverso = l'ha mossa l'utente */
    int    attesa;                      /* decimi di secondo prima di salvare il posto */
    struct Window *barra;               /* ridotto: la barretta... */
    struct AppIcon *appicon;            /* ...o l'icona */
    struct DiskObject *dobj;
    struct AppWindow *appwin;           /* icone lasciate sui pulsanti */
};

static struct Pannello *primo = NULL;
static struct MsgPort  *porta = NULL, *risp = NULL, *app = NULL;
static char  porta_dopus[20] = "DOPUS.1", nome_porta[32];
static char  scr_nome[64] = "";
static int   visibili = 0;              /* DOpus ha la finestra aperta */
static int   icona = 0;                 /* DOpus e' un'icona: restano i pannelli "fuori" */
static int   su_wb = 0;                 /* DOpus sta sul Workbench */
static int   penne_ok = 0, uscita = 0;
static ULONG rgb[16][3];                /* i 16 colori di DOpus, presi dal suo schermo */
static int   rgb_ok = 0;
static LONG  mie[16] = { -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1 };     /* penne prese da noi */
static UBYTE penne[16];
static UWORD d_fg, d_bg, d_shine, d_shadow, p_fg, p_bg, p_shine, p_shadow;

static struct Screen   *scr = NULL;     /* bloccato finche' c'e' una finestra */
static struct DrawInfo *dri = NULL;
static APTR   vi = NULL;
static struct TextAttr  attr;
static char   attr_nome[64];
static int    fh, fw;

/* ------------------------------------------------------------- testo */
static void copia(char *d, const char *s, int max)
{
    int i = 0;

    while (i < max - 1 && s[i]) { d[i] = s[i]; i++; }
    d[i] = 0;
}

static void acat(char *d, const char *s, int max)
{
    int n = strlen(d);

    if (n < max) copia(d + n, s, max - n);
}

static const UWORD metti[2] = { 0x16C0, 0x4E75 };       /* move.b d0,(a3)+ ; rts */

/* argomenti: solo LONG e puntatori */
/* con va_start: leggere da (&f + 1) non va, se GCC la mette in linea gli
   argomenti non li scrive proprio in memoria (26/12/26: nome porta a caso) */
static void fmt(char *d, const char *f, ...)
{
    va_list ap;

    va_start(ap, f);
    RawDoFmt((CONST_STRPTR)f, (APTR)ap, (void (*)())metti, d);
    va_end(ap);
}

static int numero(const char *s) { return (int)strtol(s, NULL, 10); }

static int entro(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

static struct Window *genitore = NULL;  /* finestra di servizio aperta per ultima */

static struct Window *finestra_qualsiasi(void)
{
    struct Pannello *p;

    for (p = primo; p; p = p->next) if (p->win) return p->win;
    return genitore;
}

static int avviso(const char *testo, const char *tasti, const char *arg)
{
    struct EasyStruct es;
    ULONG a[1];

    es.es_StructSize = sizeof(es); es.es_Flags = 0;
    es.es_Title = (STRPTR)"DOpus Tasti";
    es.es_TextFormat = (STRPTR)testo;
    es.es_GadgetFormat = (STRPTR)tasti;
    a[0] = (ULONG)arg;
    return (int)EasyRequestArgs(finestra_qualsiasi(), &es, NULL, a);
}

/* -------------------------------------------------- pannelli e file */
static void dati_vuoti(struct TastoDati *d)
{
    memset(d, 0, sizeof(*d));
    d->stack = 4000;
    d->key = 0xff;
    d->fpen = 1;
}

static struct Tasto *nuovo_tasto(void)
{
    struct Tasto *t = AllocVec(sizeof(struct Tasto), MEMF_ANY);

    if (t) { dati_vuoti(&t->d[0]); dati_vuoti(&t->d[1]); }
    return t;
}

static int tasto_vuoto(struct Tasto *t)
{
    return !t || (!t->d[0].nome[0] && !t->d[0].func[0] && !t->d[1].func[0]);
}

static struct Pannello *nuovo_pannello(const char *nome, int col, int righe)
{
    struct Pannello *p = AllocVec(sizeof(struct Pannello), MEMF_CLEAR), **q;

    if (!p) return NULL;
    copia(p->nome, nome, NOMEMAX + 1);
    p->col = col; p->righe = p->tot = righe;
    p->x = p->y = p->bx = p->by = -1;
    p->premuto = -1;
    for (q = &primo; *q; q = &(*q)->next) ;
    *q = p;
    return p;
}

static void libera_pannello(struct Pannello *p)         /* gia' senza finestra */
{
    struct Pannello **q;
    int i;

    for (q = &primo; *q && *q != p; q = &(*q)->next) ;
    if (*q) *q = p->next;
    for (i = 0; i < MAXT; i++) if (p->t[i]) FreeVec(p->t[i]);
    FreeVec(p);
}

static struct Pannello *cerca(const char *nome)
{
    struct Pannello *p;

    for (p = primo; p; p = p->next) if (!stricmp(p->nome, nome)) return p;
    return NULL;
}

/* righe che servono per l'ultimo pulsante */
static int righe_usate(struct Pannello *p)
{
    int i;

    for (i = MAXT - 1; i >= 0; i--) if (p->t[i]) return i / p->col + 1;
    return 1;
}

static void aggiusta_righe(struct Pannello *p)
{
    int u = righe_usate(p);

    p->righe = entro(p->righe, 1, MAXT / p->col);
    if (p->tot < u) p->tot = u;
    if (p->tot < p->righe) p->tot = p->righe;
    if (p->tot > MAXT / p->col) p->tot = MAXT / p->col;
}

static void percorso(char *b, const char *nome, const char *est)
{
    copia(b, CARTELLA "/", 80); acat(b, nome, 80); acat(b, est, 80);
}

static int esiste(const char *nome)
{
    char b[80];
    BPTR l;

    percorso(b, nome, ESTENS);
    if (!(l = Lock((CONST_STRPTR)b, ACCESS_READ))) return 0;
    UnLock(l);
    return 1;
}

static int errore_scr;          /* FPrintf/FPuts: -1 = errore */
static void riga(BPTR f, const char *k, const char *v)
{
    if (FPuts(f, (CONST_STRPTR)k) || FPutC(f, '=') < 0 || FPuts(f, (CONST_STRPTR)v) || FPutC(f, '\n') < 0)
        errore_scr = 1;
}

static void riga_n(BPTR f, const char *k, LONG v)
{
    char b[16];

    fmt(b, "%ld", v);
    riga(f, k, b);
}

/* R 0 = clic sinistro, 1 = destro; solo cio' che non e' di serie */
static void scrivi_lato(BPTR f, struct TastoDati *d, int r)
{
    static const char *k[2][9] = {
        { "name", "func", "flags", "stack", "pri", "delay", "key", "qual", "type" },
        { "rname", "rfunc", "rflags", "rstack", "rpri", "rdelay", "rkey", "rqual", "rtype" } };

    if (d->nome[0]) riga(f, k[r][0], d->nome);
    if (d->func[0]) riga(f, k[r][1], d->func);
    if (d->which) riga_n(f, k[r][2], d->which);
    if (d->stack != 4000) riga_n(f, k[r][3], d->stack);
    if (d->pri) riga_n(f, k[r][4], d->pri);
    if (d->delay) riga_n(f, k[r][5], d->delay);
    if (d->key != 0xff) riga_n(f, k[r][6], d->key);
    if (d->qual) riga_n(f, k[r][7], d->qual);
    if (d->type) riga_n(f, k[r][8], d->type);
}

static void aggiorna_env(void);

/* prima un file a parte, poi si scambia: se il disco e' pieno il pannello
   di prima resta com'era */
static int salva(struct Pannello *p)
{
    char b[80], tmp[80];
    BPTR f, l;
    int i, ok;

    if ((l = Lock((CONST_STRPTR)CARTELLA, ACCESS_READ))) UnLock(l);
    else if ((l = CreateDir((CONST_STRPTR)CARTELLA))) UnLock(l);
    percorso(b, p->nome, ESTENS);
    percorso(tmp, p->nome, ".tmp");
    errore_scr = 0;
    if ((f = Open((CONST_STRPTR)tmp, MODE_NEWFILE))) {
        if (FPuts(f, (CONST_STRPTR)"; Directory Opus 4 Vampire Edition - button panel\n")) errore_scr = 1;
        riga_n(f, "columns", p->col);
        riga_n(f, "rows", p->righe);
        riga_n(f, "totalrows", p->tot);
        riga_n(f, "openwithdopus", p->avvio);
        riga_n(f, "stayopen", p->fuori);
        riga_n(f, "iconified", p->ridotto);
        riga_n(f, "iconmode", p->comeicona);
        riga_n(f, "iconleft", p->bx);
        riga_n(f, "icontop", p->by);
        riga_n(f, "left", p->x);
        riga_n(f, "top", p->y);
        riga_n(f, "width", p->w);
        riga_n(f, "height", p->h);
        for (i = 0; i < MAXT; i++) if (p->t[i]) {
            if (FPuts(f, (CONST_STRPTR)"\n[button]\n")) errore_scr = 1;
            riga_n(f, "pos", i);
            riga_n(f, "textpen", p->t[i]->d[0].fpen);
            riga_n(f, "backpen", p->t[i]->d[0].bpen);
            if (p->t[i]->d[0].angolo) riga_n(f, "cornerpen", p->t[i]->d[0].angolo - 1);
            scrivi_lato(f, &p->t[i]->d[0], 0);
            scrivi_lato(f, &p->t[i]->d[1], 1);
            if (p->t[i]->d[1].fpen != p->t[i]->d[0].fpen) riga_n(f, "rtextpen", p->t[i]->d[1].fpen);
            if (p->t[i]->d[1].bpen != p->t[i]->d[0].bpen) riga_n(f, "rbackpen", p->t[i]->d[1].bpen);
        }
        if (!Close(f)) errore_scr = 1;
        ok = !errore_scr;
        if (ok) {
            DeleteFile((CONST_STRPTR)b);
            ok = Rename((CONST_STRPTR)tmp, (CONST_STRPTR)b) != 0;
        }
        else DeleteFile((CONST_STRPTR)tmp);
    }
    else ok = 0;
    if (ok) p->sporco = 0;
    else avviso(S(VT_NOSALVA), "Ok", b);
    return ok;
}

static void leggi_campo(struct Pannello *p, struct Tasto *t, char *k, char *v)
{
    if (!t) {
        if (!stricmp(k, "columns")) p->col = entro(numero(v), 1, MAXCOL);
        else if (!stricmp(k, "rows")) p->righe = numero(v);
        else if (!stricmp(k, "totalrows")) p->tot = numero(v);
        else if (!stricmp(k, "openwithdopus")) p->avvio = numero(v) != 0;
        else if (!stricmp(k, "stayopen")) p->fuori = numero(v) != 0;
        else if (!stricmp(k, "iconified")) p->ridotto = numero(v) != 0;
        else if (!stricmp(k, "iconmode")) p->comeicona = numero(v) != 0;
        else if (!stricmp(k, "iconleft")) p->bx = numero(v);
        else if (!stricmp(k, "icontop")) p->by = numero(v);
        else if (!stricmp(k, "left")) p->x = numero(v);
        else if (!stricmp(k, "top")) p->y = numero(v);
        else if (!stricmp(k, "width")) p->w = entro(numero(v), 0, 16000);
        else if (!stricmp(k, "height")) p->h = entro(numero(v), 0, 16000);
        return;
    }
    /* senza rtextpen e rbackpen il destro ha i colori del sinistro */
    if (!stricmp(k, "rtextpen")) t->d[1].fpen = numero(v) & 15;
    else if (!stricmp(k, "rbackpen")) t->d[1].bpen = numero(v) & 15;
    else if (!stricmp(k, "textpen")) t->d[0].fpen = t->d[1].fpen = numero(v) & 15;
    else if (!stricmp(k, "backpen")) t->d[0].bpen = t->d[1].bpen = numero(v) & 15;
    else if (!stricmp(k, "cornerpen")) t->d[0].angolo = (numero(v) & 15) + 1;
    else {
        struct TastoDati *d = &t->d[0];

        if (k[0] == 'r' || k[0] == 'R') { d = &t->d[1]; k++; }
        if (!stricmp(k, "name")) copia(d->nome, v, TASTO_NOME);
        else if (!stricmp(k, "func")) copia(d->func, v, TASTO_FUNC);
        else if (!stricmp(k, "flags")) d->which = numero(v);
        else if (!stricmp(k, "stack")) { d->stack = numero(v); if (d->stack < 4000) d->stack = 4000; }
        else if (!stricmp(k, "pri")) d->pri = entro(numero(v), -128, 127);
        else if (!stricmp(k, "delay")) d->delay = entro(numero(v), -128, 127);
        else if (!stricmp(k, "key")) d->key = numero(v);
        else if (!stricmp(k, "qual")) d->qual = numero(v);
        else if (!stricmp(k, "type")) d->type = numero(v);
    }
}

static void metti_tasto(struct Pannello *p, struct Tasto *t, int pos)
{
    if (!t) return;
    if (pos >= 0 && pos < MAXT && !p->t[pos] && !tasto_vuoto(t)) p->t[pos] = t;
    else FreeVec(t);
}

static struct Pannello *carica(const char *nome)
{
    static char r[400];
    char b[80], *v;
    struct Pannello *p;
    struct Tasto *t = NULL;
    int pos = -1;
    BPTR f;

    percorso(b, nome, ESTENS);
    if (!(f = Open((CONST_STRPTR)b, MODE_OLDFILE))) return NULL;
    if (!(p = nuovo_pannello(nome, 4, 4))) { Close(f); return NULL; }
    while (FGets(f, (STRPTR)r, sizeof(r) - 1)) {
        int n = strlen(r), c;

        if (n && r[n - 1] != '\n') while ((c = FGetC(f)) != '\n' && c != -1) ;     /* riga troppo lunga */
        while (n && (r[n - 1] == '\n' || r[n - 1] == '\r')) r[--n] = 0;
        if (!stricmp(r, "[button]")) {
            metti_tasto(p, t, pos);
            pos = -1;
            if (!(t = nuovo_tasto())) break;
            continue;
        }
        if (r[0] == ';' || !(v = strchr(r, '='))) continue;
        *v++ = 0;
        if (t && !stricmp(r, "pos")) pos = numero(v);
        else leggi_campo(p, t, r, v);
    }
    metti_tasto(p, t, pos);
    Close(f);
    aggiusta_righe(p);
    p->sporco = 0;
    return p;
}

/* nomi dei pannelli su disco: a chi li vuole vedere (F) uno per uno */
static int per_ogni_file(void (*f)(const char *nome, int avvio))
{
    struct FileInfoBlock *fib;
    BPTR l;
    int n = 0;

    if (!(fib = AllocDosObject(DOS_FIB, NULL))) return 0;
    if ((l = Lock((CONST_STRPTR)CARTELLA, ACCESS_READ))) {
        if (Examine(l, fib))
            while (ExNext(l, fib)) {
                int k = strlen(fib->fib_FileName), e = strlen(ESTENS), avvio = 0;
                char b[80], nome[32];
                BPTR h;

                if (fib->fib_DirEntryType >= 0 || k <= e || k - e > NOMEMAX ||
                    stricmp(fib->fib_FileName + k - e, ESTENS)) continue;
                copia(nome, fib->fib_FileName, k - e + 1);
                percorso(b, nome, ESTENS);
                if ((h = Open((CONST_STRPTR)b, MODE_OLDFILE))) {
                    /* l'opzione sta nelle prime righe, prima dei pulsanti */
                    while (FGets(h, (STRPTR)b, sizeof(b) - 1) && b[0] != '[')
                        if (!strncasecmp(b, "openwithdopus=", 14)) { avvio = numero(b + 14) != 0; break; }
                    Close(h);
                }
                n++;
                f(nome, avvio);
            }
        UnLock(l);
    }
    FreeDosObject(DOS_FIB, fib);
    return n;
}

static int env_quanti;
static void conta_avvio(const char *nome, int avvio) { (void)nome; if (avvio) env_quanti++; }

/* ENV:DOpusTasti = 1 se almeno un pannello si apre con DOpus: cosi' DOpus non
   avvia il modulo (e non legge il disco) quando non serve */
static void aggiorna_env(void)
{
    static const char *dove[2] = { "ENV:DOpusTasti", "ENVARC:DOpusTasti" };
    char v[4], b[2];
    int i;
    BPTR f;

    env_quanti = 0;
    per_ogni_file(conta_avvio);
    b[0] = env_quanti ? '1' : '0';
    if (GetVar((CONST_STRPTR)"DOpusTasti", (STRPTR)v, sizeof(v) - 1, GVF_GLOBAL_ONLY) > 0) {
        if (v[0] == b[0]) return;
    }
    else if (b[0] == '0') return;
    for (i = 0; i < 2; i++)
        if ((f = Open((CONST_STRPTR)dove[i], MODE_NEWFILE))) { Write(f, b, 1); Close(f); }
}

/* ------------------------------------------------- messaggi a DOpus */
struct Invio {
    struct DOpusMessage m;
    struct TastiBus b;
    struct Pannello *p;                 /* TB_ESPORTA: da dove */
    int    pezzo;                       /* TB_ESPORTA: gruppo di 42 */
    struct TastiAgente *ag;             /* TB_ESEGUI chiesto dall'agente: aspetta l'esito */
};
static struct Invio *volo = NULL;       /* uno alla volta */

static void libera_invio(struct Invio *v)
{
    if (v->b.tab) FreeVec(v->b.tab);
    if (v->b.buf) FreeVec(v->b.buf);
    FreeVec(v);
}

static struct Invio *nuovo_invio(int op)
{
    struct Invio *v;

    if (volo || !(v = AllocVec(sizeof(struct Invio), MEMF_PUBLIC | MEMF_CLEAR))) return NULL;
    v->m.msg.mn_Length = sizeof(struct DOpusMessage);
    v->m.msg.mn_ReplyPort = risp;
    v->m.command = DOPUSMSG_TASTI;
    v->m.data = &v->b;
    v->b.magia = TASTI_MAGIA;
    v->b.op = op;
    if (op == TB_BANCO || op == TB_ESPORTA)
        v->b.tab = AllocVec(sizeof(struct TastoDati) * TASTI_BANCO, MEMF_PUBLIC | MEMF_CLEAR);
    if (op == TB_COMANDI && (v->b.buf = AllocVec(4096, MEMF_PUBLIC | MEMF_CLEAR))) v->b.buflen = 4096;
    if ((op == TB_BANCO || op == TB_ESPORTA) && !v->b.tab) { FreeVec(v); return NULL; }
    if (op == TB_COMANDI && !v->b.buf) { FreeVec(v); return NULL; }
    return v;
}

/* il messaggio torna alla porta `risp`: qui non si aspetta mai */
static int spedisci(struct Invio *v)
{
    struct MsgPort *d;
    struct TastiAgente *ag = v->ag;

    DateStamp(&v->b.ora);
    Forbid();
    if ((d = FindPort((CONST_STRPTR)porta_dopus))) PutMsg(d, &v->m.msg);
    Permit();
    if (!d) {
        libera_invio(v);
        if (ag) copia(ag->out, "error: DOpus does not answer\n", ag->max);     /* chi chiama risponde */
        else avviso(S(VT_NODOPUS), "Ok", NULL);
        return 0;
    }
    volo = v;
    return 1;
}

static void suona(struct Window *w) { DisplayBeep(w ? w->WScreen : NULL); }

static void esegui(struct Pannello *p, int i, int lato, const char *file)
{
    struct Tasto *t = p->t[i];
    struct Invio *v;

    if (!t || !t->d[lato].func[0]) return;
    if (!(v = nuovo_invio(TB_ESEGUI))) { suona(p->win); return; }
    v->b.uno = t->d[lato];
    if (file) copia(v->b.file, file, sizeof(v->b.file));
    if (!v->b.uno.nome[0]) copia(v->b.uno.nome, t->d[0].nome, TASTO_NOME);
    spedisci(v);
}

/* ---------------------------------------------------------- disegno */
static int penna(int n)
{
    if (mie[n & 15] >= 0) return mie[n & 15];
    if (penne_ok) return penne[n & 15];
    return n & 3;
}

static int cella_x(struct Pannello *p, int c)
{
    struct Window *w = p->win;

    return w->BorderLeft + c * (w->Width - w->BorderLeft - w->BorderRight) / p->col;
}

static int cella_y(struct Pannello *p, int r)
{
    struct Window *w = p->win;

    return w->BorderTop + r * (w->Height - w->BorderTop - w->BorderBottom) / p->vis;
}

static void misure(struct Pannello *p)
{
    struct Window *w = p->win;

    p->vis = entro((w->Height - w->BorderTop - w->BorderBottom) / (fh + 6), 1, p->tot);
    p->scorr = entro(p->scorr, 0, p->tot - p->vis);
}

static void bordo(struct RastPort *rp, int x0, int y0, int x1, int y1, int giu)
{
    SetAPen(rp, giu ? p_shadow : p_shine);
    Move(rp, x0, y1); Draw(rp, x0, y0); Draw(rp, x1, y0);
    SetAPen(rp, giu ? p_shine : p_shadow);
    Move(rp, x1, y0 + 1); Draw(rp, x1, y1); Draw(rp, x0 + 1, y1);
}

/* quanto si distinguono due penne: 0 uguali ... 2550 bianco e nero */
static LONG stacco(LONG a, LONG b)
{
    ULONG x[3], y[3];
    LONG d[3];
    int i;

    GetRGB32(scr->ViewPort.ColorMap, a, 1, x);
    GetRGB32(scr->ViewPort.ColorMap, b, 1, y);
    for (i = 0; i < 3; i++) {
        d[i] = (LONG)(x[i] >> 24) - (LONG)(y[i] >> 24);
        if (d[i] < 0) d[i] = -d[i];
    }
    return 3 * d[0] + 6 * d[1] + d[2];
}

/* angolino: il colore scelto; in automatico lo sfondo del clic destro, se no
   quello del testo, se no il piu' diverso che c'e': deve vedersi sempre
   (idea dell'utente: testo nero su sfondo nero) */
static LONG penna_angolo(struct Tasto *t)
{
    LONG sf = penna(t->d[0].bpen), scelta, v, dif, max = -1;
    int i;

    if (t->d[0].angolo) return penna(t->d[0].angolo - 1);
    scelta = penna(t->d[1].bpen);
    if (stacco(scelta, sf) >= 500) return scelta;
    scelta = penna(t->d[0].fpen);
    if (stacco(scelta, sf) >= 900) return scelta;
    for (i = 0; i < 18; i++) {
        v = i < 16 ? penna(i) : i == 16 ? p_shine : p_shadow;
        dif = stacco(v, sf);
        if (dif > max) { max = dif; scelta = v; }
    }
    return scelta;
}

/* I = casella (non riga visibile) */
static void dis_cella(struct Pannello *p, int i)
{
    struct RastPort *rp;
    struct Tasto *t = p->t[i];
    struct TextExtent te;
    struct TastoDati *d = NULL;
    int c = i % p->col, r = i / p->col - p->scorr, x0, y0, x1, y1, n, l, giu, fg, bg;

    if (!p->win || r < 0 || r >= p->vis) return;
    rp = p->win->RPort;
    x0 = cella_x(p, c); x1 = cella_x(p, c + 1) - 1;
    y0 = cella_y(p, r); y1 = cella_y(p, r + 1) - 1;
    if (x1 < x0 + 4 || y1 < y0 + 4) return;
    giu = (p->premuto == i);
    /* finche' si tiene giu' il destro si vedono il suo nome e i suoi colori:
       spostandosi fuori prima di lasciarlo non parte niente */
    if (t) d = &t->d[giu && p->lato && t->d[1].func[0]];
    fg = d ? penna(d->fpen) : p_fg;
    bg = d ? penna(d->bpen) : p_bg;
    SetDrMd(rp, JAM1);
    SetAPen(rp, bg);
    RectFill(rp, x0 + 1, y0 + 1, x1 - 1, y1 - 1);
    bordo(rp, x0, y0, x1, y1, giu);
    if (!t) return;
    SetAPen(rp, fg);
    if (!d->nome[0]) d = &t->d[0];
    n = strlen(d->nome);
    if (n && x1 - x0 > 6) {
        n = TextFit(rp, (STRPTR)d->nome, n, &te, NULL, 1, x1 - x0 - 5, fh + 2);
        l = TextLength(rp, (STRPTR)d->nome, n);
        Move(rp, x0 + (x1 - x0 + 1 - l) / 2 + giu, y0 + (y1 - y0 + 1 - fh) / 2 + rp->TxBaseline + giu);
        Text(rp, (STRPTR)d->nome, n);
    }
    if (t->d[1].func[0] && !(giu && p->lato)) {     /* angolino: c'e' anche il clic destro */
        l = entro((y1 - y0) / 2, 3, 8);
        if (l > (x1 - x0) / 4) l = (x1 - x0) / 4;
        SetAPen(rp, penna_angolo(t));
        for (n = 0; n < l; n++) { Move(rp, x1 - 1 - l + n, y0 + 2 + n); Draw(rp, x1 - 2, y0 + 2 + n); }
    }
}

static void dis_tutto(struct Pannello *p)
{
    int i, n;

    if (!p->win) return;
    misure(p);
    n = (p->scorr + p->vis) * p->col;
    for (i = p->scorr * p->col; i < n && i < MAXT; i++) dis_cella(p, i);
}

static void barra_metti(struct Pannello *p)
{
    if (p->win && p->prop)
        SetGadgetAttrs(p->prop, p->win, NULL, PGA_Total, p->tot, PGA_Visible, p->vis,
                       PGA_Top, p->scorr, TAG_DONE);
}

static void scorri(struct Pannello *p, int a)
{
    a = entro(a, 0, p->tot - p->vis);
    if (a == p->scorr) return;
    p->scorr = a;
    dis_tutto(p);
}

static int quale(struct Pannello *p, int x, int y)
{
    struct Window *w = p->win;
    int c, r;

    if (x < w->BorderLeft || y < w->BorderTop || x >= w->Width - w->BorderRight ||
        y >= w->Height - w->BorderBottom) return -1;
    /* stesse divisioni del disegno */
    for (c = p->col - 1; c > 0 && x < cella_x(p, c); c--) ;
    for (r = p->vis - 1; r > 0 && y < cella_y(p, r); r--) ;
    c += (r + p->scorr) * p->col;
    return c < MAXT ? c : -1;
}

static void titolo(struct Pannello *p)
{
    char *t = p->titolo;                /* SetWindowTitles non copia */

    if (!p->win) return;
    copia(t, p->nome, sizeof(p->titolo));
    if (p->modifica) { acat(t, " - ", sizeof(p->titolo)); acat(t, S(VT_MODIFICA), sizeof(p->titolo)); }
    SetWindowTitles(p->win, (STRPTR)t, (STRPTR)~0UL);
}

/* ---------------------------------------------------------- finestre */
/* i colori di DOpus con penne nostre: quando DOpus diventa un'icona lascia le
   sue, e sul Workbench i numeri di penna del suo schermo non valgono */
static void colori_prendi(void)
{
    struct ColorMap *cm = scr->ViewPort.ColorMap;
    int i;

    for (i = 0; i < 16; i++) {
        if (penne_ok) GetRGB32(cm, penne[i], 1, rgb[i]);
        else if (!rgb_ok) continue;
        mie[i] = ObtainBestPen(cm, rgb[i][0], rgb[i][1], rgb[i][2],
            OBP_Precision, penne_ok ? PRECISION_EXACT : PRECISION_IMAGE, OBP_FailIfBad, penne_ok, TAG_DONE);
    }
    if (penne_ok) rgb_ok = 1;
}

static void colori_lascia(void)
{
    int i;

    for (i = 0; i < 16; i++) if (mie[i] >= 0) { ReleasePen(scr->ViewPort.ColorMap, mie[i]); mie[i] = -1; }
}

static int schermo_prendi(void)
{
    if (scr) return 1;
    if (icona && !su_wb) { penne_ok = 0; scr = LockPubScreen((CONST_STRPTR)"Workbench"); }
    else if (scr_nome[0]) scr = LockPubScreen((CONST_STRPTR)scr_nome);
    if (!scr) { penne_ok = 0; scr = LockPubScreen(NULL); }
    if (!scr) return 0;
    if (!(dri = GetScreenDrawInfo(scr)) || !(vi = GetVisualInfoA(scr, NULL))) {
        if (dri) FreeScreenDrawInfo(scr, dri);
        dri = NULL;
        UnlockPubScreen(NULL, scr);
        scr = NULL;
        return 0;
    }
    p_fg = dri->dri_Pens[TEXTPEN];     p_bg = dri->dri_Pens[BACKGROUNDPEN];
    p_shine = dri->dri_Pens[SHINEPEN]; p_shadow = dri->dri_Pens[SHADOWPEN];
    if (penne_ok) { p_fg = d_fg; p_bg = d_bg; p_shine = d_shine; p_shadow = d_shadow; }
    /* copia: GadTools la rilegge finche' i gadget sono vivi */
    copia(attr_nome, dri->dri_Font->tf_Message.mn_Node.ln_Name, sizeof(attr_nome));
    attr.ta_Name = (STRPTR)attr_nome;
    attr.ta_YSize = fh = dri->dri_Font->tf_YSize;
    attr.ta_Style = dri->dri_Font->tf_Style;
    attr.ta_Flags = dri->dri_Font->tf_Flags;
    {
        struct RastPort rp;

        InitRastPort(&rp);
        SetFont(&rp, dri->dri_Font);
        fw = (TextLength(&rp, (STRPTR)"abcdefgnopqrstuvABCDEn", 22) + 21) / 22;
    }
    colori_prendi();
    return 1;
}

static void schermo_lascia(void)
{
    if (!scr) return;
    colori_lascia();
    FreeVisualInfo(vi); vi = NULL;
    FreeScreenDrawInfo(scr, dri); dri = NULL;
    UnlockPubScreen(NULL, scr);
    scr = NULL;
}

enum { M_NUOVO = 1, M_APRI, M_IMPOSTA, M_RIGA, M_IMPORTA, M_ESPORTA, M_CHIUDI, M_MODIFICA, M_ICONA, M_FUORI, M_AVVIO };
#define UD(n) ((APTR)(ULONG)(n))

static struct Menu *menu_crea(struct Pannello *p)
{
    struct NewMenu nm[18];
    struct Menu *m;
    int n = 0;

    memset(nm, 0, sizeof(nm));
#define VOCE(tipo, testo, id) { nm[n].nm_Type = tipo; nm[n].nm_Label = (STRPTR)(testo); nm[n].nm_UserData = UD(id); n++; }
    VOCE(NM_TITLE, S(VT_M_PANNELLO), 0)
    VOCE(NM_ITEM, S(VT_M_NUOVO), M_NUOVO)
    VOCE(NM_ITEM, S(VT_M_APRI), M_APRI)
    VOCE(NM_ITEM, NM_BARLABEL, 0)
    VOCE(NM_ITEM, S(VT_M_IMPOSTA), M_IMPOSTA)
    VOCE(NM_ITEM, S(VT_M_RIGA), M_RIGA)
    VOCE(NM_ITEM, S(VT_M_MODIFICA), M_MODIFICA)
    nm[n - 1].nm_Flags = CHECKIT | MENUTOGGLE | (p->modifica ? CHECKED : 0);
    VOCE(NM_ITEM, NM_BARLABEL, 0)
    VOCE(NM_ITEM, S(VT_M_IMPORTA), M_IMPORTA)
    VOCE(NM_ITEM, S(VT_M_ESPORTA), M_ESPORTA)
    VOCE(NM_ITEM, NM_BARLABEL, 0)
    VOCE(NM_ITEM, S(VT_AVVIO), M_AVVIO)
    nm[n - 1].nm_Flags = CHECKIT | MENUTOGGLE | (p->avvio ? CHECKED : 0);
    VOCE(NM_ITEM, S(VT_FUORI), M_FUORI)
    nm[n - 1].nm_Flags = CHECKIT | MENUTOGGLE | (p->fuori ? CHECKED : 0);
    VOCE(NM_ITEM, S(VT_M_ICONA), M_ICONA)
    VOCE(NM_ITEM, S(VT_M_CHIUDI), M_CHIUDI)
    nm[n].nm_Type = NM_END;
    if (!(m = CreateMenusA(nm, NULL))) return NULL;
    if (!LayoutMenus(m, vi, GTMN_NewLookMenus, TRUE, TAG_DONE)) { FreeMenus(m); return NULL; }
    return m;
}

static void menu_togli(struct Pannello *p)
{
    if (!p->menu) return;
    ClearMenuStrip(p->win); FreeMenus(p->menu); p->menu = NULL;
}

static void menu_metti(struct Pannello *p)
{
    menu_togli(p);
    if ((p->menu = menu_crea(p))) SetMenuStrip(p->win, p->menu);
}

/* ------------------------------------------- il pulsantino "iconifica"
   Un'immagine BOOPSI nella barra del titolo. Lo sfondo non si riempie: si vede
   la barra com'e', anche coi temi di VisualPrefs. I punti disegnati sono
   sempre gli stessi, cambiano solo i colori, quindi non serve cancellare. */
static Class *ic_classe = NULL;
#ifndef ICONIFYIMAGE
#define ICONIFYIMAGE 0x16               /* sysiclass V47 */
#endif

static ULONG ic_disp(register Class *cl __asm("a0"), register Object *o __asm("a2"), register Msg m __asm("a1"))
{
    struct impDraw *d = (struct impDraw *)m;
    struct Image *im = (struct Image *)o;
    struct RastPort *rp;
    UWORD *pn;
    int x0, y0, x1, y1, giu, sx, sy, l, h;

    if (m->MethodID != IM_DRAW && m->MethodID != IM_DRAWFRAME) return DoSuperMethodA(cl, o, m);
    if (!d->imp_DrInfo) return 0;
    rp = d->imp_RPort;
    pn = d->imp_DrInfo->dri_Pens;
    giu = (d->imp_State == IDS_SELECTED || d->imp_State == IDS_INACTIVESELECTED);
    x0 = im->LeftEdge + d->imp_Offset.X; y0 = im->TopEdge + d->imp_Offset.Y;
    x1 = x0 + im->Width - 1; y1 = y0 + im->Height - 1;
    SetDrMd(rp, JAM1);
    SetAPen(rp, pn[giu ? SHADOWPEN : SHINEPEN]);
    Move(rp, x0, y1 - 1); Draw(rp, x0, y0); Draw(rp, x1 - 1, y0);
    SetAPen(rp, pn[giu ? SHINEPEN : SHADOWPEN]);
    Move(rp, x0, y1); Draw(rp, x1, y1); Draw(rp, x1, y0);
    /* il segno: una finestrella in rilievo, con dentro quella piccola */
    l = im->Width / 2; if (l < 7) l = 7;
    h = im->Height * 2 / 3; if (h < 6) h = 6;
    sx = x0 + (im->Width - l) / 2; sy = y0 + (im->Height - h) / 2;
    SetAPen(rp, pn[SHADOWPEN]);
    Move(rp, sx, sy + h - 1); Draw(rp, sx, sy); Draw(rp, sx + l - 1, sy);
    RectFill(rp, sx + 2, sy + h - 2 - h / 3, sx + 2 + l / 3, sy + h - 3);
    SetAPen(rp, pn[SHINEPEN]);
    Move(rp, sx + 1, sy + h - 1); Draw(rp, sx + l - 1, sy + h - 1); Draw(rp, sx + l - 1, sy + 1);
    return 0;
}

/* accanto ai pulsanti di sistema di destra, largo come loro */
static void ic_metti(struct Pannello *p, struct Window *win)
{
    struct Gadget *g;
    int sin = 0, larga = 0;

    for (g = win->FirstGadget; g; g = g->NextGadget) {
        int t = g->GadgetType & GTYP_SYSTYPEMASK;

        if (t != GTYP_WDEPTH && t != GTYP_WZOOM) continue;
        if ((g->Flags & GFLG_RELRIGHT) && g->LeftEdge < sin) sin = g->LeftEdge;
        if (!(g->Flags & GFLG_RELWIDTH) && g->Width > larga) larga = g->Width;
    }
    if (larga < 12 || larga > 60) larga = win->BorderTop * 3 / 2 + 2;
    /* OS 3.2: l'immagine del sistema, la stessa delle altre finestre (e dei
       temi). Se esce di un'altra misura, o sul 3.9, la disegniamo noi */
    if (IntuitionBase->LibNode.lib_Version >= 47) {
        p->icimg = NewObject(NULL, (CONST_STRPTR)"sysiclass", SYSIA_Which, ICONIFYIMAGE, SYSIA_DrawInfo, (ULONG)dri,
            IA_Width, larga, IA_Height, win->BorderTop, TAG_DONE);
        if (p->icimg && (p->icimg->Height > win->BorderTop || p->icimg->Height < win->BorderTop - 2 ||
                         p->icimg->Width < larga / 2 || p->icimg->Width > larga * 2)) {
            DisposeObject(p->icimg);
            p->icimg = NULL;
        }
    }
    if (!p->icimg) {
        if (!ic_classe) {
            if (!(ic_classe = MakeClass(NULL, (CONST_STRPTR)"imageclass", NULL, 0, 0))) return;
            ic_classe->cl_Dispatcher.h_Entry = (ULONG (*)())ic_disp;
        }
        if (!(p->icimg = NewObject(ic_classe, NULL, IA_Width, larga, IA_Height, win->BorderTop, TAG_DONE))) return;
    }
    larga = p->icimg->Width;
    p->icg = NewObject(NULL, (CONST_STRPTR)"buttongclass", GA_ID, 2, GA_RelRight, sin - larga + (sin ? 0 : 1),
        GA_Top, 0, GA_Width, larga, GA_Height, win->BorderTop, GA_TopBorder, TRUE,
        GA_Image, (ULONG)p->icimg, GA_RelVerify, TRUE, TAG_DONE);
    /* in testa alla lista: vince il primo che contiene il mouse, e la barra di
       trascinamento copre tutto il titolo (in coda non riceveva i clic) */
    if (p->icg) { AddGList(win, p->icg, 0, 1, NULL); RefreshGList(p->icg, win, NULL, 1); }
}

static void ic_togli(struct Pannello *p, struct Window *win)
{
    if (p->icg) { RemoveGList(win, p->icg, 1); DisposeObject(p->icg); p->icg = NULL; }
    if (p->icimg) { DisposeObject(p->icimg); p->icimg = NULL; }
}

/* ---------------------------------------- posizione e misura, sempre salvate
   Si ricorda solo cio' che ha cambiato l'utente: un pannello stretto per
   farlo stare in uno schermo piccolo non perde la misura vera. */
static void segna_posto(struct Pannello *p, struct Window *w)
{
    p->ax = w->LeftEdge; p->ay = w->TopEdge; p->aw = w->Width; p->ah = w->Height;
}

static void ricorda_posto(struct Pannello *p)
{
    struct Window *w = p->win ? p->win : p->barra;
    int mossa, larga;

    if (!w) return;
    mossa = p->ax != w->LeftEdge || p->ay != w->TopEdge;
    larga = p->aw != w->Width || p->ah != w->Height;
    if (p->barra) {
        if (mossa || p->bx < 0) { p->bx = w->LeftEdge; p->by = w->TopEdge; p->sporco = 1; }
    }
    else {
        if (mossa || (p->x < 0 && p->y < 0)) { p->x = w->LeftEdge; p->y = w->TopEdge; p->sporco = 1; }
        if (larga || !p->w || !p->h) {
            p->w = w->Width - w->BorderLeft - w->BorderRight;
            p->h = w->Height - w->BorderTop - w->BorderBottom;
            p->sporco = 1;
        }
    }
    segna_posto(p, w);
}

/* spostando arrivano molti avvisi: si scrive un secondo dopo l'ultimo. I
   battiti si chiedono solo in quel secondo: fermi non si consuma niente */
static void posto_dopo(struct Pannello *p, struct Window *w)
{
    p->attesa = 10;
    if (!(w->IDCMPFlags & IDCMP_INTUITICKS)) ModifyIDCMP(w, w->IDCMPFlags | IDCMP_INTUITICKS);
}

static void posto_adesso(struct Pannello *p, struct Window *w)
{
    p->attesa = 0;
    if (w->IDCMPFlags & IDCMP_INTUITICKS) ModifyIDCMP(w, w->IDCMPFlags & ~IDCMP_INTUITICKS);
    ricorda_posto(p);
    if (p->sporco) salva(p);
}

static void pan_chiudi(struct Pannello *p)
{
    if (!p->win) return;
    ricorda_posto(p);
    menu_togli(p);
    if (p->appwin) { RemoveAppWindow(p->appwin); p->appwin = NULL; }
    ic_togli(p, p->win);
    if (p->prop) { RemoveGList(p->win, p->prop, 1); DisposeObject(p->prop); p->prop = NULL; }
    CloseWindow(p->win);
    p->win = NULL;
    p->premuto = -1;
    p->attesa = 0;
}

/* --------------------------------------------------- pannello ridotto */
static void rid_chiudi(struct Pannello *p)
{
    if (p->barra) {
        ricorda_posto(p);
        ic_togli(p, p->barra);
        CloseWindow(p->barra);
        p->barra = NULL;
        p->attesa = 0;
    }
    if (p->appicon) { RemoveAppIcon(p->appicon); p->appicon = NULL; }
    if (p->dobj) { FreeDiskObject(p->dobj); p->dobj = NULL; }
}

static int rid_apri(struct Pannello *p)
{
    int h, w, x, y;
    struct RastPort rp;

    if (p->barra || p->appicon) return 1;
    if (p->comeicona && WorkbenchBase && IconBase && app) {
        p->dobj = GetDiskObject((CONST_STRPTR)"PROGDIR:Modules/DOpus_Tasti");
        if (!p->dobj) p->dobj = GetDefDiskObject(WBTOOL);
        if (p->dobj) {
            p->dobj->do_CurrentX = p->dobj->do_CurrentY = NO_ICON_POSITION;
            p->appicon = AddAppIconA(0, (ULONG)p, (CONST_STRPTR)p->nome, app, 0, p->dobj, NULL);
            if (p->appicon) return 1;
            FreeDiskObject(p->dobj); p->dobj = NULL;
        }
    }
    /* senza Workbench aperto: la barra */
    if (!schermo_prendi()) return 0;
    h = scr->WBorTop + scr->Font->ta_YSize + 1;
    InitRastPort(&rp);
    SetFont(&rp, dri->dri_Font);
    w = entro(TextLength(&rp, (STRPTR)p->nome, strlen(p->nome)) + h * 6, 80, scr->Width);
    x = p->bx; y = p->by;
    if (x < 0 && y < 0) { x = p->x; y = p->y; }         /* la prima volta: dov'era il pannello */
    x = entro(x, 0, scr->Width - w); y = entro(y, 0, scr->Height - h);
    p->barra = OpenWindowTags(NULL,
        WA_Left, x, WA_Top, y, WA_Width, w, WA_Height, h,
        WA_PubScreen, (ULONG)scr, WA_Title, (ULONG)p->nome,
        WA_DragBar, TRUE, WA_CloseGadget, TRUE, WA_DepthGadget, TRUE,
        WA_Activate, FALSE, WA_SmartRefresh, TRUE, WA_RMBTrap, TRUE,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_MOUSEBUTTONS | IDCMP_GADGETUP |
                  IDCMP_CHANGEWINDOW | IDCMP_INACTIVEWINDOW,
        TAG_DONE);
    if (!p->barra) return 0;
    segna_posto(p, p->barra);
    ic_metti(p, p->barra);
    return 1;
}

static void via_tutto(struct Pannello *p) { pan_chiudi(p); rid_chiudi(p); }

static int pan_apri(struct Pannello *p, int attiva)
{
    int bx, by, maxw, maxh, w, h, x, y;
    struct Window *win;

    if (p->win || !schermo_prendi()) return p->win != NULL;
    bx = scr->WBorLeft + 18; by = scr->WBorTop + scr->Font->ta_YSize + 1 + scr->WBorBottom;
    maxw = scr->Width - bx; maxh = scr->Height - by;
    w = p->w ? p->w : p->col * (fw * 11 + 8);
    h = p->h ? p->h : p->righe * (fh + 6);
    w = entro(w, 40, maxw); h = entro(h, fh + 6, maxh);
    x = p->x; y = p->y;
    if (x < 0 && y < 0) {               /* mai aperto: al centro, un po' sfalsato */
        static int passo = 0;

        x = (scr->Width - w - bx) / 2 + passo * 16; y = (scr->Height - h - by) / 2 + passo * 12;
        passo = (passo + 1) % 6;
    }
    x = entro(x, 0, scr->Width - w - bx); y = entro(y, 0, scr->Height - h - by);
    win = p->win = OpenWindowTags(NULL,
        WA_Left, x, WA_Top, y, WA_InnerWidth, w, WA_InnerHeight, h,
        WA_PubScreen, (ULONG)scr, WA_Title, (ULONG)p->nome,
        WA_DragBar, TRUE, WA_CloseGadget, TRUE, WA_DepthGadget, TRUE,
        WA_SizeGadget, TRUE, WA_SizeBRight, TRUE,
        WA_Activate, attiva, WA_SmartRefresh, TRUE, WA_ReportMouse, TRUE, WA_NewLookMenus, TRUE,
        WA_MaxWidth, ~0, WA_MaxHeight, ~0,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_MOUSEBUTTONS | IDCMP_MOUSEMOVE | IDCMP_RAWKEY |
                  IDCMP_REFRESHWINDOW | IDCMP_NEWSIZE | IDCMP_IDCMPUPDATE | IDCMP_MENUPICK |
                  IDCMP_ACTIVEWINDOW | IDCMP_INACTIVEWINDOW | IDCMP_CHANGEWINDOW | IDCMP_GADGETUP,
        TAG_DONE);
    if (!win) return 0;
    segna_posto(p, win);
    WindowLimits(win, win->BorderLeft + win->BorderRight + 40, win->BorderTop + win->BorderBottom + fh + 6, 0, 0);
    SetFont(win->RPort, dri->dri_Font);
    misure(p);
    p->prop = NewObject(NULL, (CONST_STRPTR)"propgclass",
        GA_ID, 1, GA_RelRight, 5 - win->BorderRight, GA_Top, win->BorderTop + 1,
        GA_Width, win->BorderRight - 8, GA_RelHeight, -(win->BorderTop + win->BorderBottom + 2),
        GA_RightBorder, TRUE, PGA_Freedom, FREEVERT, PGA_NewLook, TRUE, PGA_Borderless, TRUE,
        PGA_Total, p->tot, PGA_Visible, p->vis, PGA_Top, p->scorr,
        ICA_TARGET, ICTARGET_IDCMP, TAG_DONE);
    if (p->prop) { AddGList(win, p->prop, -1, 1, NULL); RefreshGList(p->prop, win, NULL, 1); }
    menu_metti(p);
    titolo(p);
    ic_metti(p, win);
    /* solo sul Workbench arrivano le icone; altrove non serve */
    if (WorkbenchBase && app) p->appwin = AddAppWindowA(0, (ULONG)p, win, app, NULL);
    dis_tutto(p);
    return 1;
}

/* come l'ha lasciato l'utente: intero o ridotto */
static int apri_giusto(struct Pannello *p, int attiva)
{
    if (p->ridotto && rid_apri(p)) return 1;
    p->ridotto = 0;
    return pan_apri(p, attiva);
}

/* =========================================== finestre di servizio (GadTools)
   Una per tipo. Struttura comune: si riempiono i gadget, si apre, si chiude. */
#define MAXG 40
struct Finestra {
    struct Window *win;
    struct Gadget *lista, *g[MAXG];
};
static struct Finestra fe, fi, fs;      /* modifica pulsante, impostazioni, scelta da un elenco */
static struct Gadget *ultimo;
static int fin_x = -1, fin_y;          /* posto della prossima finestra; -1 = accanto a quella attiva */

static struct Gadget *gad(struct Finestra *f, int id, ULONG tipo, int x, int y, int w, int h,
                          const char *testo, ULONG dove, ULONG tag1, ULONG v1, ULONG tag2, ULONG v2)
{
    struct NewGadget ng;
    struct TagItem t[5];

    memset(&ng, 0, sizeof(ng));
    ng.ng_LeftEdge = scr->WBorLeft + x;
    ng.ng_TopEdge = scr->WBorTop + scr->Font->ta_YSize + 1 + y;
    ng.ng_Width = w; ng.ng_Height = h;
    ng.ng_GadgetText = (STRPTR)testo;
    ng.ng_TextAttr = &attr;
    ng.ng_GadgetID = id;
    ng.ng_Flags = dove;
    ng.ng_VisualInfo = vi;
    t[0].ti_Tag = tag1 ? tag1 : TAG_IGNORE; t[0].ti_Data = v1;
    t[1].ti_Tag = tag2 ? tag2 : TAG_IGNORE; t[1].ti_Data = v2;
    t[2].ti_Tag = TAG_IGNORE; t[2].ti_Data = 0;
    if (tipo == STRING_KIND) { t[2].ti_Tag = GTST_EditHook; t[2].ti_Data = (ULONG)appunti_hook_campi(); }
    if (tipo == CHECKBOX_KIND) { t[2].ti_Tag = GTCB_Scaled; t[2].ti_Data = TRUE; }
    if (tipo == LISTVIEW_KIND) { t[2].ti_Tag = GTLV_ShowSelected; t[2].ti_Data = 0; }
    t[3].ti_Tag = TAG_DONE;
    ultimo = CreateGadgetA(tipo, ultimo, &ng, t);   /* NULL se il precedente e' fallito */
    if (id < MAXG) f->g[id] = ultimo;
    return ultimo;
}

static void fin_inizia(struct Finestra *f)
{
    memset(f, 0, sizeof(*f));
    ultimo = CreateContext(&f->lista);
}

static int fin_apri(struct Finestra *f, const char *tit, int w, int h)
{
    struct Window *vic = finestra_qualsiasi();
    int bw = scr->WBorLeft + scr->WBorRight, bh = scr->WBorTop + scr->Font->ta_YSize + 1 + scr->WBorBottom;

    if (ultimo) {
        int x = vic ? vic->LeftEdge + 20 : (scr->Width - w) / 2, y = vic ? vic->TopEdge + 20 : (scr->Height - h) / 2;

        if (fin_x >= 0) { x = fin_x; y = fin_y; }
        f->win = OpenWindowTags(NULL,
            WA_Left, entro(x, 0, scr->Width - w - bw), WA_Top, entro(y, 0, scr->Height - h - bh),
            WA_InnerWidth, w, WA_InnerHeight, h, WA_PubScreen, (ULONG)scr, WA_Title, (ULONG)tit,
            WA_Gadgets, (ULONG)f->lista, WA_DragBar, TRUE, WA_CloseGadget, TRUE, WA_DepthGadget, TRUE,
            WA_Activate, TRUE, WA_SmartRefresh, TRUE, WA_RMBTrap, TRUE,
            WA_IDCMP, BUTTONIDCMP | STRINGIDCMP | CHECKBOXIDCMP | CYCLEIDCMP | LISTVIEWIDCMP |
                      IDCMP_CLOSEWINDOW | IDCMP_REFRESHWINDOW | IDCMP_RAWKEY,
            TAG_DONE);
    }
    fin_x = -1;
    if (!f->win) {
        FreeGadgets(f->lista);
        memset(f, 0, sizeof(*f));
        avviso(S(VT_NOFIN), "Ok", NULL);
        return 0;
    }
    GT_RefreshWindow(f->win, NULL);
    genitore = f->win;
    return 1;
}

static void fin_chiudi(struct Finestra *f)
{
    if (!f->win) return;
    if (genitore == f->win) genitore = NULL;
    CloseWindow(f->win);
    FreeGadgets(f->lista);
    memset(f, 0, sizeof(*f));
}

static char *campo(struct Finestra *f, int id)
{
    return (char *)((struct StringInfo *)f->g[id]->SpecialInfo)->Buffer;
}

static void metti_campo(struct Finestra *f, int id, const char *v)
{
    struct StringInfo *si = (struct StringInfo *)f->g[id]->SpecialInfo;

    GT_SetGadgetAttrs(f->g[id], f->win, NULL, GTST_String, (ULONG)v, TAG_DONE);
    si->BufferPos = strlen((char *)si->Buffer);         /* il cursore in fondo: vedi ed_codice() */
}

/* ------------------------------------------------ scelta da un elenco */
enum { SC_COMANDO = 1, SC_PANNELLO, SC_CODICE };
enum { G_LISTA = 1, G_SCOK, G_SCNO, G_SCNUOVO, G_SCCAMBIA, G_SCCOPIA, G_SCCANC };
struct Voce { struct Node n; char nome[100]; };

/* comandi bottone: i codici che DOpus sostituisce quando esegue la funzione
   (parserunline() in custom.c). Idea dell'utente, 27/12/26 */
static const struct { char c[6]; UWORD s; } codici[] = {
    { "{f}", VT_C_01 }, { "{F}", VT_C_02 }, { "{o}", VT_C_03 }, { "{O}", VT_C_04 },
    { "{fu}", VT_C_05 }, { "{Fu}", VT_C_06 }, { "{ou}", VT_C_07 }, { "{Ou}", VT_C_08 },
    { "{s}", VT_C_09 }, { "{d}", VT_C_10 }, { "{sr}", VT_C_11 }, { "{dr}", VT_C_12 },
    { "{Sr}", VT_C_13 }, { "{Dr}", VT_C_14 }, { "{Rf}", VT_C_15 }, { "{RF}", VT_C_16 },
    { "{Rd}", VT_C_17 }, { "{Ro}", VT_C_18 }, { "{Rs}", VT_C_19 }, { "{RS}", VT_C_20 },
    { "{v}", VT_C_21 }, { "{Qs}", VT_C_22 }, { "{Qp}", VT_C_23 }, { "{Qr}", VT_C_24 } };
#define NCODICI ((int)(sizeof(codici) / sizeof(codici[0])))
static struct List sc_lista;
static int   sc_scopo, sc_scelta;
static ULONG sc_sec, sc_mic;

static void sc_svuota(void)
{
    struct Node *n;

    while ((n = RemHead(&sc_lista))) FreeVec(n);
}

static void sc_metti(const char *nome, int avvio)       /* in ordine alfabetico */
{
    struct Voce *v = AllocVec(sizeof(struct Voce), MEMF_CLEAR);
    struct Node *n, *prima = NULL;

    (void)avvio;
    if (!v) return;
    copia(v->nome, nome, sizeof(v->nome));
    v->n.ln_Name = v->nome;
    for (n = sc_lista.lh_Head; n->ln_Succ && stricmp(n->ln_Name, nome) < 0; n = n->ln_Succ) prima = n;
    Insert(&sc_lista, &v->n, prima);
}

static void sc_chiudi(void) { fin_chiudi(&fs); sc_svuota(); }

static void sc_apri(int scopo)          /* sc_lista gia' piena */
{
    int w = entro(fw * 30 + 16, 200, scr->Width - 40), rh = fh + 6, hl = entro(fh * 14 + 4, 60, scr->Height - 110), i;

    sc_scopo = scopo;
    sc_scelta = -1;
    fin_inizia(&fs);
    gad(&fs, G_LISTA, LISTVIEW_KIND, 6, 4, w - 12, hl, NULL, 0, GTLV_Labels, (ULONG)&sc_lista, GTLV_ScrollWidth, 18);
    if (scopo == SC_COMANDO) {
        gad(&fs, G_SCOK, BUTTON_KIND, 6, hl + 10, fw * 10 + 8, rh, S(VT_OK), PLACETEXT_IN, 0, 0, 0, 0);
        gad(&fs, G_SCNO, BUTTON_KIND, w - 14 - fw * 10, hl + 10, fw * 10 + 8, rh, S(VT_ANNULLA), PLACETEXT_IN, 0, 0, 0, 0);
        i = 1;
    }
    else {
        static const int s[6] = { VT_G_APRI, VT_G_NUOVO, VT_M_CHIUDI, VT_G_CAMBIA, VT_COPIA, VT_G_CANCELLA },
                         id[6] = { G_SCOK, G_SCNUOVO, G_SCNO, G_SCCAMBIA, G_SCCOPIA, G_SCCANC };
        int l = (w - 12 - 2 * 4) / 3;

        for (i = 0; i < 6; i++)
            gad(&fs, id[i], BUTTON_KIND, 6 + (i % 3) * (l + 4), hl + 10 + (i / 3) * (rh + 3), l, rh, S(s[i]), PLACETEXT_IN, 0, 0, 0, 0);
        i = 2;
    }
    if (!fin_apri(&fs, S(scopo == SC_COMANDO ? VT_T_COMANDI : VT_T_PANNELLI), w, hl + 13 + i * (rh + 3))) sc_svuota();
}

static int lt(const char *s)
{
    struct RastPort rp;

    InitRastPort(&rp);
    SetFont(&rp, dri->dri_Font);
    return TextLength(&rp, (STRPTR)s, strlen(s));
}

/* tutti i codici con la spiegazione, in vista insieme se lo schermo basta.
   Resta aperta: spesso ne servono due ({f} {d}) */
static void sc_codici(void)
{
    int i, w = 0, h, bw = scr->WBorLeft + scr->WBorRight, rh = fh + 6, col = lt("{Mm}  "), hl;

    sc_svuota();
    for (i = 0; i < NCODICI; i++) {
        struct Voce *v = AllocVec(sizeof(struct Voce), MEMF_CLEAR);

        if (!v) { sc_svuota(); suona(fe.win); return; }
        copia(v->nome, codici[i].c, sizeof(v->nome));
        while (lt(v->nome) + lt(" ") / 2 < col) acat(v->nome, " ", sizeof(v->nome));  /* in colonna anche coi caratteri proporzionali */
        acat(v->nome, S(codici[i].s), sizeof(v->nome));
        if (lt(v->nome) > w) w = lt(v->nome);
        v->n.ln_Name = v->nome;
        AddTail(&sc_lista, &v->n);
    }
    w = entro(w + 18 + 12 + 16, 200, scr->Width - bw);
    hl = entro(fh * NCODICI + 4, 60, scr->Height - 90);
    h = hl + 13 + rh + 3;
    sc_scopo = SC_CODICE;
    sc_scelta = -1;
    fin_inizia(&fs);
    gad(&fs, G_LISTA, LISTVIEW_KIND, 6, 4, w - 12, hl, NULL, 0, GTLV_Labels, (ULONG)&sc_lista, GTLV_ScrollWidth, 18);
    i = (w - 12 - 6) / 2;
    gad(&fs, G_SCOK, BUTTON_KIND, 6, hl + 10, i, rh, S(VT_C_METTI), PLACETEXT_IN, 0, 0, 0, 0);
    gad(&fs, G_SCNO, BUTTON_KIND, w - 6 - i, hl + 10, i, rh, S(VT_M_CHIUDI), PLACETEXT_IN, 0, 0, 0, 0);
    /* a fianco della finestra del pulsante, o sotto la riga della funzione */
    fin_y = fe.win->TopEdge;
    if (fe.win->LeftEdge + fe.win->Width + w + bw <= scr->Width) fin_x = fe.win->LeftEdge + fe.win->Width;
    else if (fe.win->LeftEdge >= w + bw) fin_x = fe.win->LeftEdge - w - bw;
    else { fin_x = fe.win->LeftEdge; fin_y += fe.win->BorderTop + 4 + 2 * (rh + 3); }
    if (!fin_apri(&fs, S(VT_T_CODICI), w, h)) sc_svuota();
}

/* ------------------------------------------------- modifica pulsante */
enum { E_NOME = 1, E_LATO, E_FUNC, E_COMANDI, E_FILE, E_TASTO, E_TPRENDI, E_TTOGLI,
       E_STACK, E_PRI, E_DELAY, E_OK, E_NO, E_VUOTA, E_COPIA, E_INCOLLA, E_CODICI, E_FLAG = 20 };

static const struct { ULONG f; int s; } flag[16] = {
    { FLAG_ICONIFY, VT_F_ICONA }, { FLAG_CDDEST, VT_F_CDDEST }, { FLAG_CDSOURCE, VT_F_CDSORG },
    { FLAG_DOPUSF, VT_F_DOPUSF }, { FLAG_DOALL, VT_F_TUTTI }, { FLAG_DOPUSUP, VT_F_DOPUSUP },
    { FLAG_SHELLUP, VT_F_SHELLUP }, { FLAG_NOQUOTE, VT_F_NOQUOTE }, { FLAG_OUTFILE, VT_F_OUTFILE },
    { FLAG_OUTWIND, VT_F_OUTWIN }, { FLAG_RECURSE, VT_F_RICORS }, { FLAG_RELOAD, VT_F_RICARICA },
    { FLAG_SCANDEST, VT_F_SCANDEST }, { FLAG_SCANSRCE, VT_F_SCANSORG }, { FLAG_ASYNC, VT_F_ASYNC },
    { FLAG_WB2F, VT_F_WBF } };

static struct Pannello *ed_p;
static struct Tasto ed, copiato;
static int  ed_i, ed_lato, ed_cattura, ed_xc, ed_yc[3], ed_wc, ed_hc, c_e_copiato = 0;
static char ed_tasto[40];
static const char *ed_lati[3];

static void nome_tasto(char *b, int key, int qual, int max)
{
    static const struct { UBYTE k; const char *n; } sp[] = {
        { 0x40, "Space" }, { 0x41, "Backspace" }, { 0x42, "Tab" }, { 0x43, "Enter" }, { 0x44, "Return" },
        { 0x45, "Esc" }, { 0x46, "Del" }, { 0x4C, "Up" }, { 0x4D, "Down" }, { 0x4E, "Right" },
        { 0x4F, "Left" }, { 0x5F, "Help" } };
    static const struct { UBYTE q; const char *n; } qu[] = {
        { IEQUALIFIER_CONTROL, "Ctrl " }, { IEQUALIFIER_LSHIFT, "LShift " }, { IEQUALIFIER_RSHIFT, "RShift " },
        { IEQUALIFIER_LALT, "LAlt " }, { IEQUALIFIER_RALT, "RAlt " },
        { IEQUALIFIER_LCOMMAND, "LAmiga " }, { IEQUALIFIER_RCOMMAND, "RAmiga " } };
    int i;

    b[0] = 0;
    if (key == 0xff) { copia(b, "-", max); return; }
    for (i = 0; i < 7; i++) if (qual & qu[i].q) acat(b, qu[i].n, max);
    for (i = 0; i < 12; i++) if (sp[i].k == key) { acat(b, sp[i].n, max); return; }
    if (key >= 0x50 && key <= 0x59) {
        char f[8];

        fmt(f, "F%ld", (LONG)(key - 0x4F));
        acat(b, f, max);
    }
    else {
        struct InputEvent ie;
        char c[4];

        memset(&ie, 0, sizeof(ie));
        ie.ie_Class = IECLASS_RAWKEY;
        ie.ie_Code = key;
        if (MapRawKey(&ie, (STRPTR)c, 3, NULL) == 1 && (UBYTE)c[0] > 32) {
            c[1] = 0;
            if (c[0] >= 'a' && c[0] <= 'z') c[0] -= 32;
            acat(b, c, max);
        }
        else { fmt(c, "%02lx", (LONG)key); acat(b, "$", max); acat(b, c, max); }
    }
}

static void ed_mostra_tasto(void)
{
    if (ed_cattura) copia(ed_tasto, S(VT_PREMI), sizeof(ed_tasto));
    else nome_tasto(ed_tasto, ed.d[ed_lato].key, ed.d[ed_lato].qual, sizeof(ed_tasto));
    GT_SetGadgetAttrs(fe.g[E_TASTO], fe.win, NULL, GTTX_Text, (ULONG)ed_tasto, TAG_DONE);
}

static void ed_colori(void)
{
    struct RastPort *rp = fe.win->RPort;
    int r, i;

    /* terza riga: l'angolino, e in fondo "A" = colore automatico */
    for (r = 0; r < 3; r++)
        for (i = 0; i < 16 + (r == 2); i++) {
            int x = ed_xc + i * ed_wc, y = ed_yc[r], x1 = x + ed_wc - 3, y1 = y + ed_hc - 1;
            int si = (r == 2 ? (ed.d[0].angolo ? ed.d[0].angolo - 1 : 16) : r ? ed.d[ed_lato].bpen : ed.d[ed_lato].fpen) == i;

            SetAPen(rp, i < 16 ? penna(i) : dri->dri_Pens[BACKGROUNDPEN]);
            RectFill(rp, x, y, x1, y1);
            if (i == 16) {
                SetFont(rp, dri->dri_Font);
                SetDrMd(rp, JAM1);
                SetAPen(rp, dri->dri_Pens[TEXTPEN]);
                Move(rp, x + (ed_wc - 2 - TextLength(rp, (STRPTR)"A", 1)) / 2, y + (ed_hc - fh) / 2 + rp->TxBaseline);
                Text(rp, (STRPTR)"A", 1);
            }
            bordo(rp, x, y, x1, y1, si);
            if (si) {                   /* scelto: doppia cornice, si vede su ogni colore */
                bordo(rp, x + 1, y + 1, x1 - 1, y1 - 1, 0);
                bordo(rp, x + 2, y + 2, x1 - 2, y1 - 2, 1);
            }
        }
}

/* dai campi ai dati */
static void ed_leggi(void)
{
    struct TastoDati *d = &ed.d[ed_lato];

    copia(d->nome, campo(&fe, E_NOME), TASTO_NOME);
    copia(d->func, campo(&fe, E_FUNC), TASTO_FUNC);
    d->stack = numero(campo(&fe, E_STACK));
    if (d->stack < 4000) d->stack = 4000;
    d->pri = entro(numero(campo(&fe, E_PRI)), -128, 127);
    d->delay = entro(numero(campo(&fe, E_DELAY)), -128, 127);
}

/* dai dati ai campi */
static void ed_scrivi(void)
{
    struct TastoDati *d = &ed.d[ed_lato];
    char b[16];
    int i;

    metti_campo(&fe, E_NOME, d->nome);
    metti_campo(&fe, E_FUNC, d->func);
    fmt(b, "%ld", d->stack); metti_campo(&fe, E_STACK, b);
    fmt(b, "%ld", (LONG)d->pri); metti_campo(&fe, E_PRI, b);
    fmt(b, "%ld", (LONG)d->delay); metti_campo(&fe, E_DELAY, b);
    for (i = 0; i < 16; i++)
        GT_SetGadgetAttrs(fe.g[E_FLAG + i], fe.win, NULL, GTCB_Checked, (d->which & flag[i].f) != 0, TAG_DONE);
    ed_mostra_tasto();
    ed_colori();
}

static void ed_chiudi(void)
{
    if (fs.win && sc_scopo != SC_PANNELLO) sc_chiudi();
    fin_chiudi(&fe);
    ed_p = NULL;
}

static void ed_apri(struct Pannello *p, int i, int lato)
{
    int rh = fh + 6, ch = fh + 3, y = 4, w, i2, le, wf, n, hc;
    static const int et[] = { VT_NOME, VT_FUNZIONE, VT_TASTO, VT_STACK, VT_TESTO, VT_SFONDO, VT_ANGOLO, 0 };

    if (fe.win) { WindowToFront(fe.win); ActivateWindow(fe.win); suona(fe.win); return; }
    if (p->t[i]) ed = *p->t[i];
    else { dati_vuoti(&ed.d[0]); dati_vuoti(&ed.d[1]); }
    ed_p = p; ed_i = i; ed_lato = lato; ed_cattura = 0;
    ed_lati[0] = S(VT_SINISTRO); ed_lati[1] = S(VT_DESTRO); ed_lati[2] = NULL;

    for (le = n = 0; et[n]; n++) if (lt(S(et[n])) > le) le = lt(S(et[n]));
    le += 14;                                           /* dove cominciano i campi */
    for (wf = n = 0; n < 16; n++) if (lt(S(flag[n].s)) > wf) wf = lt(S(flag[n].s));
    wf += 26 + 12;
    n = lt(S(VT_COMANDI));
    if (lt(S(VT_CODICI)) > n) n = lt(S(VT_CODICI));
    if (lt(S(VT_PROGRAMMA)) > n) n = lt(S(VT_PROGRAMMA));
    n = le + 18 + 3 * (n + 12);
    if (n < le + fw * 46) n = le + fw * 46;
    w = entro(wf * 2 + 12, n, scr->Width - 16);

    fin_inizia(&fe);
    i2 = lt(ed_lati[0]); if (lt(ed_lati[1]) > i2) i2 = lt(ed_lati[1]);
    i2 += 40;
    gad(&fe, E_NOME, STRING_KIND, le, y, w - le - i2 - 12, rh, S(VT_NOME), PLACETEXT_LEFT, GTST_MaxChars, TASTO_NOME - 1, 0, 0);
    gad(&fe, E_LATO, CYCLE_KIND, w - 6 - i2, y, i2, rh, NULL, 0, GTCY_Labels, (ULONG)ed_lati, GTCY_Active, lato);
    y += rh + 3;
    gad(&fe, E_FUNC, STRING_KIND, le, y, w - le - 6, rh, S(VT_FUNZIONE), PLACETEXT_LEFT, GTST_MaxChars, TASTO_FUNC - 1, 0, 0);
    y += rh + 3;
    n = (w - le - 6 - 12) / 3;
    gad(&fe, E_COMANDI, BUTTON_KIND, le, y, n, rh, S(VT_COMANDI), PLACETEXT_IN, 0, 0, 0, 0);
    gad(&fe, E_CODICI, BUTTON_KIND, le + n + 6, y, n, rh, S(VT_CODICI), PLACETEXT_IN, 0, 0, 0, 0);
    gad(&fe, E_FILE, BUTTON_KIND, le + 2 * n + 12, y, n, rh, S(VT_PROGRAMMA), PLACETEXT_IN, 0, 0, 0, 0);
    y += rh + 3;
    n = (w - le - 6 - 12) / 3;
    gad(&fe, E_TASTO, TEXT_KIND, le, y, n, rh, S(VT_TASTO), PLACETEXT_LEFT, GTTX_Border, TRUE, 0, 0);
    gad(&fe, E_TPRENDI, BUTTON_KIND, le + n + 6, y, n, rh, S(VT_TPRENDI), PLACETEXT_IN, 0, 0, 0, 0);
    gad(&fe, E_TTOGLI, BUTTON_KIND, le + 2 * n + 12, y, n, rh, S(VT_TTOGLI), PLACETEXT_IN, 0, 0, 0, 0);
    y += rh + 4;
    for (n = 0; n < 16; n++)
        gad(&fe, E_FLAG + n, CHECKBOX_KIND, 8 + (n / 8) * (w / 2), y + (n % 8) * ch, 22, fh + 1,
            S(flag[n].s), PLACETEXT_RIGHT, 0, 0, 0, 0);
    y += 8 * ch + 3;
    gad(&fe, E_STACK, STRING_KIND, le, y, fw * 8 + 12, rh, S(VT_STACK), PLACETEXT_LEFT, GTST_MaxChars, 8, 0, 0);
    n = w - 6 - fw * 5 - 12;
    gad(&fe, E_DELAY, STRING_KIND, n, y, fw * 5 + 12, rh, S(VT_RITARDO), PLACETEXT_LEFT, GTST_MaxChars, 5, 0, 0);
    n = (le + fw * 8 + 12 + n - lt(S(VT_RITARDO)) - 8) / 2 + (lt(S(VT_PRI)) + 8 - fw * 5 - 12) / 2;
    gad(&fe, E_PRI, STRING_KIND, n, y, fw * 5 + 12, rh, S(VT_PRI), PLACETEXT_LEFT, GTST_MaxChars, 5, 0, 0);
    y += rh + 4;
    hc = fh + 4;
    ed_xc = scr->WBorLeft + le; ed_wc = (w - le - 6) / 17; ed_hc = hc;
    ed_yc[0] = scr->WBorTop + scr->Font->ta_YSize + 1 + y;
    ed_yc[1] = ed_yc[0] + hc + 3;
    ed_yc[2] = ed_yc[1] + hc + 3;
    gad(&fe, MAXG, TEXT_KIND, le, y, 1, hc, S(VT_TESTO), PLACETEXT_LEFT, 0, 0, 0, 0);
    gad(&fe, MAXG, TEXT_KIND, le, y + hc + 3, 1, hc, S(VT_SFONDO), PLACETEXT_LEFT, 0, 0, 0, 0);
    gad(&fe, MAXG, TEXT_KIND, le, y + 2 * (hc + 3), 1, hc, S(VT_ANGOLO), PLACETEXT_LEFT, 0, 0, 0, 0);
    y += 3 * hc + 12;
    n = (w - 12 - 4 * 4) / 5;
    for (i2 = 0; i2 < 5; i2++) {
        static const int s[5] = { VT_OK, VT_COPIA, VT_INCOLLA, VT_VUOTA, VT_ANNULLA },
                         id[5] = { E_OK, E_COPIA, E_INCOLLA, E_VUOTA, E_NO };

        gad(&fe, id[i2], BUTTON_KIND, 6 + i2 * (n + 4), y, n, rh, S(s[i2]), PLACETEXT_IN, 0, 0, 0, 0);
    }
    y += rh + 5;
    if (!fin_apri(&fe, S(VT_T_PULSANTE), w, y)) { ed_p = NULL; return; }
    ModifyIDCMP(fe.win, fe.win->IDCMPFlags | IDCMP_MOUSEBUTTONS);
    ed_scrivi();
    ActivateGadget(fe.g[E_NOME], fe.win, NULL);
}

static void ed_ok(void)
{
    struct Pannello *p = ed_p;

    ed_leggi();
    if (tasto_vuoto(&ed)) {
        if (p->t[ed_i]) { FreeVec(p->t[ed_i]); p->t[ed_i] = NULL; }
    }
    else {
        if (!p->t[ed_i]) p->t[ed_i] = nuovo_tasto();
        if (!p->t[ed_i]) { suona(fe.win); return; }
        *p->t[ed_i] = ed;
    }
    dis_cella(p, ed_i);
    ed_chiudi();
    salva(p);
}

/* aggiunge in fondo alla funzione: "vecchia||nuova", come in DOpus */
static void ed_aggiungi(const char *cosa)
{
    static char b[TASTO_FUNC];

    ed_leggi();
    copia(b, ed.d[ed_lato].func, TASTO_FUNC);
    if ((int)(strlen(b) + strlen(cosa) + 2) >= TASTO_FUNC) { suona(fe.win); return; }
    if (b[0]) acat(b, "||", TASTO_FUNC);
    acat(b, cosa, TASTO_FUNC);
    copia(ed.d[ed_lato].func, b, TASTO_FUNC);
    metti_campo(&fe, E_FUNC, b);
}

/* mette un codice dov'e' il cursore, con gli spazi che servono: fuori dalle
   virgolette va staccato da quello che ha vicino, dentro e' un pezzo di nome */
static void ed_codice(int n)
{
    static char b[TASTO_FUNC];
    struct StringInfo *si = (struct StringInfo *)fe.g[E_FUNC]->SpecialInfo;
    const char *c = codici[n].c;
    char *f = ed.d[ed_lato].func;
    int pos, i, dentro = 0, prima = 0, dopo;

    ed_leggi();
    pos = entro(si->BufferPos, 0, strlen(f));
    for (i = 0; i < pos; i++) if (f[i] == '"') dentro = !dentro;
    if (pos && !dentro) {
        prima = !strchr(" |=:/", f[pos - 1]);
        /* {d}{o}: il nome dentro il cassetto, tutto attaccato */
        if (pos >= 3 && (c[1] == 'o' || c[1] == 'O') &&
            (!strncmp(f + pos - 3, "{s}", 3) || !strncmp(f + pos - 3, "{d}", 3))) prima = 0;
    }
    dopo = f[pos] && !dentro && !strchr(" |/", f[pos]);
    if ((int)(strlen(f) + strlen(c)) + prima + dopo >= TASTO_FUNC) { suona(fs.win); return; }
    copia(b, f, pos + 1);
    if (prima) acat(b, " ", TASTO_FUNC);
    acat(b, c, TASTO_FUNC);
    i = strlen(b);
    if (dopo) acat(b, " ", TASTO_FUNC);
    acat(b, f + pos, TASTO_FUNC);
    copia(f, b, TASTO_FUNC);
    metti_campo(&fe, E_FUNC, b);
    si->BufferPos = i;
    if (c[1] == 'v') {                  /* {v}: il nome della variabile si scrive prima della graffa */
        si->BufferPos = i - 1;
        ActivateWindow(fe.win);
        ActivateGadget(fe.g[E_FUNC], fe.win, NULL);
    }
}

static void ed_programma(void)
{
    struct FileRequester *fr;
    char b[TASTO_FUNC], c[TASTO_FUNC];

    if (!AslBase) { suona(fe.win); return; }
    if (!(fr = (struct FileRequester *)AllocAslRequestTags(ASL_FileRequest,
            ASLFR_Window, (ULONG)fe.win, ASLFR_SleepWindow, TRUE, ASLFR_TitleText, (ULONG)S(VT_T_PROGRAMMA),
            ASLFR_InitialDrawer, (ULONG)"C:", ASLFR_RejectIcons, TRUE, TAG_DONE))) return;
    if (AslRequest(fr, NULL) && fr->fr_File[0]) {
        copia(b, (char *)fr->fr_Drawer, sizeof(b) - 8);
        if (AddPart((STRPTR)b, fr->fr_File, sizeof(b) - 8)) {
            c[0] = 0;
            if (strchr(b, ' ')) { copia(c, "\"", sizeof(c)); acat(c, b, sizeof(c)); acat(c, "\"", sizeof(c)); }
            else copia(c, b, sizeof(c));
            ed_aggiungi(c);
        }
    }
    FreeAslRequest(fr);
}

static void eventi_modifica(void)
{
    struct IntuiMessage *im;

    while (fe.win && (im = GT_GetIMsg(fe.win->UserPort))) {
        ULONG cl = im->Class;
        UWORD co = im->Code, q = im->Qualifier;
        int x = im->MouseX, y = im->MouseY, id;
        struct Gadget *g = (struct Gadget *)im->IAddress;
        struct Invio *v;

        GT_ReplyIMsg(im);
        switch (cl) {
            case IDCMP_REFRESHWINDOW: GT_BeginRefresh(fe.win); ed_colori(); GT_EndRefresh(fe.win, TRUE); break;
            case IDCMP_CLOSEWINDOW: ed_chiudi(); break;
            case IDCMP_RAWKEY:
                if (ed_cattura) {
                    if (co >= 0x60) break;                  /* rilasci e tasti modificatori */
                    ed.d[ed_lato].key = co;
                    ed.d[ed_lato].qual = q & QUALI;
                    ed_cattura = 0;
                    ed_mostra_tasto();
                }
                else if (co == 0x45) ed_chiudi();
                break;
            case IDCMP_MOUSEBUTTONS:
                if (co != SELECTDOWN) break;
                for (id = 0; id < 3; id++)
                    if (x >= ed_xc && x < ed_xc + (16 + (id == 2)) * ed_wc && y >= ed_yc[id] && y < ed_yc[id] + ed_hc) {
                        int n = (x - ed_xc) / ed_wc;

                        if (id == 2) ed.d[0].angolo = n < 16 ? n + 1 : 0;
                        else {
                            struct TastoDati *d = &ed.d[ed_lato];
                            /* finche' il destro e' vuoto segue il sinistro */
                            int segue = !ed_lato && !ed.d[1].func[0] &&
                                (id ? ed.d[1].bpen == d->bpen : ed.d[1].fpen == d->fpen);

                            if (id) d->bpen = n; else d->fpen = n;
                            if (segue) { if (id) ed.d[1].bpen = n; else ed.d[1].fpen = n; }
                        }
                        ed_colori();
                    }
                break;
            case IDCMP_GADGETUP:
                id = g->GadgetID;
                if (ed_cattura) { ed_cattura = 0; if (id != E_TPRENDI) ed_mostra_tasto(); }
                if (id >= E_FLAG && id < E_FLAG + 16) {
                    if (g->Flags & GFLG_SELECTED) ed.d[ed_lato].which |= flag[id - E_FLAG].f;
                    else ed.d[ed_lato].which &= ~flag[id - E_FLAG].f;
                    break;
                }
                switch (id) {
                    case E_LATO: ed_leggi(); ed_lato = co ? 1 : 0; ed_scrivi(); break;
                    case E_CODICI:
                        if (fs.win && sc_scopo == SC_PANNELLO) { suona(fe.win); break; }
                        if (fs.win) sc_chiudi();
                        ed_leggi();
                        sc_codici();
                        break;
                    case E_COMANDI:
                        if (fs.win && sc_scopo == SC_CODICE) sc_chiudi();
                        if (fs.win || !(v = nuovo_invio(TB_COMANDI))) suona(fe.win);
                        else spedisci(v);
                        break;
                    case E_FILE: ed_programma(); break;
                    case E_TPRENDI: ed_cattura = 1; ed_mostra_tasto(); break;
                    case E_TTOGLI: ed.d[ed_lato].key = 0xff; ed.d[ed_lato].qual = 0; ed_mostra_tasto(); break;
                    case E_COPIA: ed_leggi(); copiato = ed; c_e_copiato = 1; break;
                    case E_INCOLLA: if (c_e_copiato) { ed = copiato; ed_scrivi(); } else suona(fe.win); break;
                    case E_VUOTA: dati_vuoti(&ed.d[0]); dati_vuoti(&ed.d[1]); ed_scrivi(); break;
                    case E_OK: ed_ok(); break;
                    case E_NO: ed_chiudi(); break;
                }
                break;
        }
    }
}

/* -------------------------------------------- impostazioni pannello */
enum { I_NOME = 1, I_GRIGLIA, I_COL, I_RIGHE, I_AVVIO, I_FUORI, I_COME, I_OK, I_NO };
static struct Pannello *im_p;           /* NULL = nuovo pannello */
static int im_avvio, im_fuori, im_come;
static const char *im_modi[3];
static const char *im_griglie[5];
static const UBYTE im_misure[3][2] = { { 4, 4 }, { 8, 8 }, { 2, 10 } };

static int im_quale(int c, int r)
{
    int i;

    for (i = 0; i < 3 && (im_misure[i][0] != c || im_misure[i][1] != r); i++) ;
    return i;
}

static void im_apri(struct Pannello *p)
{
    int rh = fh + 6, le, y = 4, w, n;
    char b[16];

    if (fi.win) { WindowToFront(fi.win); ActivateWindow(fi.win); suona(fi.win); return; }
    if (!schermo_prendi()) return;
    im_p = p;
    im_avvio = p ? p->avvio : 0;
    im_fuori = p ? p->fuori : 0;
    im_come = p ? p->comeicona : 0;
    im_modi[0] = S(VT_R_BARRA); im_modi[1] = S(VT_R_ICONA); im_modi[2] = NULL;
    im_griglie[0] = "4 x 4"; im_griglie[1] = "8 x 8"; im_griglie[2] = "2 x 10";
    im_griglie[3] = S(VT_LIBERA); im_griglie[4] = NULL;
    le = lt(S(VT_NOME));
    if ((n = lt(S(VT_GRIGLIA))) > le) le = n;
    if ((n = lt(S(VT_COLONNE))) > le) le = n;
    if ((n = lt(S(VT_RIDOTTO))) > le) le = n;
    le += 14;
    w = le + fw * 26 + 20;
    if ((n = lt(S(VT_AVVIO)) + 26 + 20) > w) w = n;
    if ((n = lt(S(VT_FUORI)) + 26 + 20) > w) w = n;
    if ((n = le + lt(S(VT_R_ICONA)) + 50) > w) w = n;
    fin_inizia(&fi);
    gad(&fi, I_NOME, STRING_KIND, le, y, w - le - 6, rh, S(VT_NOME), PLACETEXT_LEFT, GTST_MaxChars, NOMEMAX, GTST_String,
        (ULONG)(p ? p->nome : ""));
    y += rh + 3;
    gad(&fi, I_GRIGLIA, CYCLE_KIND, le, y, w - le - 6, rh, S(VT_GRIGLIA), PLACETEXT_LEFT, GTCY_Labels, (ULONG)im_griglie,
        GTCY_Active, p ? im_quale(p->col, p->righe) : 0);
    y += rh + 3;
    fmt(b, "%ld", (LONG)(p ? p->col : 4));
    gad(&fi, I_COL, STRING_KIND, le, y, fw * 4 + 12, rh, S(VT_COLONNE), PLACETEXT_LEFT, GTST_MaxChars, 3, GTST_String, (ULONG)b);
    fmt(b, "%ld", (LONG)(p ? p->righe : 4));
    gad(&fi, I_RIGHE, STRING_KIND, w - 6 - fw * 4 - 12, y, fw * 4 + 12, rh, S(VT_RIGHE), PLACETEXT_LEFT, GTST_MaxChars, 3,
        GTST_String, (ULONG)b);
    y += rh + 3;
    gad(&fi, I_COME, CYCLE_KIND, le, y, w - le - 6, rh, S(VT_RIDOTTO), PLACETEXT_LEFT, GTCY_Labels, (ULONG)im_modi,
        GTCY_Active, im_come);
    y += rh + 4;
    gad(&fi, I_AVVIO, CHECKBOX_KIND, 8, y, 22, fh + 1, S(VT_AVVIO), PLACETEXT_RIGHT, GTCB_Checked, im_avvio, 0, 0);
    y += fh + 4;
    gad(&fi, I_FUORI, CHECKBOX_KIND, 8, y, 22, fh + 1, S(VT_FUORI), PLACETEXT_RIGHT, GTCB_Checked, im_fuori, 0, 0);
    y += fh + 7;
    gad(&fi, I_OK, BUTTON_KIND, 6, y, fw * 10 + 8, rh, S(VT_OK), PLACETEXT_IN, 0, 0, 0, 0);
    gad(&fi, I_NO, BUTTON_KIND, w - 14 - fw * 10, y, fw * 10 + 8, rh, S(VT_ANNULLA), PLACETEXT_IN, 0, 0, 0, 0);
    y += rh + 5;
    if (fin_apri(&fi, S(p ? VT_T_IMPOSTA : VT_T_NUOVO), w, y)) ActivateGadget(fi.g[I_NOME], fi.win, NULL);
}

static int rinomina(struct Pannello *p, const char *nome)
{
    char a[80], b[80];

    if (!strcmp(nome, p->nome)) return 1;
    percorso(a, p->nome, ESTENS); percorso(b, nome, ESTENS);
    /* mai salvato: non c'e' niente da rinominare */
    if (esiste(p->nome) && !Rename((CONST_STRPTR)a, (CONST_STRPTR)b)) return 0;
    copia(p->nome, nome, sizeof(p->nome));
    return 1;
}

static void im_ok(void)
{
    struct Pannello *p = im_p;
    char nome[32];
    int i, col, righe, cambia, apri = 1;

    copia(nome, campo(&fi, I_NOME), NOMEMAX + 1);
    for (i = 0; nome[i]; i++) if (nome[i] == '/' || nome[i] == ':' || nome[i] == '"' || (UBYTE)nome[i] < 32) nome[i] = '-';
    while (i && nome[i - 1] == ' ') nome[--i] = 0;
    if (!nome[0]) { ActivateGadget(fi.g[I_NOME], fi.win, NULL); suona(fi.win); return; }
    col = entro(numero(campo(&fi, I_COL)), 1, MAXCOL);
    righe = entro(numero(campo(&fi, I_RIGHE)), 1, MAXT / col);
    if (!p || stricmp(nome, p->nome)) {
        struct Pannello *altro = cerca(nome);

        if ((altro && altro != p) || esiste(nome)) { avviso(S(VT_ESISTE), "Ok", nome); return; }
    }
    if (p) {
        if (!rinomina(p, nome)) { avviso(S(VT_NOSALVA), "Ok", nome); return; }
        cambia = (p->col != col || p->righe != righe);
        apri = p->mostra;               /* dalla lista si puo' cambiare anche uno chiuso */
    }
    else {
        if (!(p = nuovo_pannello(nome, col, righe))) { suona(fi.win); return; }
        cambia = 0;
    }
    p->avvio = im_avvio; p->fuori = im_fuori; p->comeicona = im_come;
    if (cambia) {
        pan_chiudi(p);
        p->col = col; p->righe = righe;
        p->w = p->h = 0;                /* la finestra si rifa' su misura */
        p->tot = 1;
        aggiusta_righe(p);
    }
    fin_chiudi(&fi);
    if (apri) {
        p->mostra = 1;
        rid_chiudi(p); p->ridotto = 0;
        if (p->win) menu_metti(p);      /* le spunte del menu */
        else if (visibili || icona) pan_apri(p, 1);
    }
    titolo(p);
    if (salva(p)) aggiorna_env();
}

static void eventi_impostazioni(void)
{
    struct IntuiMessage *im;
    char b[8];

    while (fi.win && (im = GT_GetIMsg(fi.win->UserPort))) {
        ULONG cl = im->Class;
        UWORD co = im->Code;
        struct Gadget *g = (struct Gadget *)im->IAddress;

        GT_ReplyIMsg(im);
        if (cl == IDCMP_REFRESHWINDOW) { GT_BeginRefresh(fi.win); GT_EndRefresh(fi.win, TRUE); }
        else if (cl == IDCMP_CLOSEWINDOW || (cl == IDCMP_RAWKEY && co == 0x45)) fin_chiudi(&fi);
        else if (cl == IDCMP_GADGETUP) switch (g->GadgetID) {
            case I_GRIGLIA:
                if (co < 3) {
                    fmt(b, "%ld", (LONG)im_misure[co][0]); metti_campo(&fi, I_COL, b);
                    fmt(b, "%ld", (LONG)im_misure[co][1]); metti_campo(&fi, I_RIGHE, b);
                }
                break;
            case I_COL: case I_RIGHE:
                GT_SetGadgetAttrs(fi.g[I_GRIGLIA], fi.win, NULL, GTCY_Active,
                    im_quale(numero(campo(&fi, I_COL)), numero(campo(&fi, I_RIGHE))), TAG_DONE);
                break;
            case I_AVVIO: im_avvio = (g->Flags & GFLG_SELECTED) != 0; break;
            case I_FUORI: im_fuori = (g->Flags & GFLG_SELECTED) != 0; break;
            case I_COME: im_come = co; break;
            case I_OK: im_ok(); break;
            case I_NO: fin_chiudi(&fi); break;
        }
    }
}

/* -------------------------------------------------------- pannelli */
static void mostra_pannello(struct Pannello *p, int attiva)
{
    p->mostra = 1;
    if (!visibili && !icona) return;
    if (p->win) { WindowToFront(p->win); if (attiva) ActivateWindow(p->win); return; }
    if (attiva && p->ridotto) { rid_chiudi(p); p->ridotto = 0; p->sporco = 1; }     /* l'ha chiesto l'utente */
    apri_giusto(p, attiva);
    if (p->win && p->sporco) salva(p);
}

static struct Pannello *prendi(const char *nome)
{
    struct Pannello *p = cerca(nome);

    return p ? p : carica(nome);
}

static void chiudi_pannello(struct Pannello *p)         /* lo chiede l'utente */
{
    if (ed_p == p) ed_chiudi();
    if (im_p == p && fi.win) fin_chiudi(&fi);
    via_tutto(p);
    p->mostra = 0;
    if (p->sporco) salva(p);
}

static void riduci(struct Pannello *p)
{
    if (ed_p == p) ed_chiudi();
    if (im_p == p && fi.win) fin_chiudi(&fi);
    pan_chiudi(p);
    p->ridotto = 1;
    apri_giusto(p, 1);                  /* se non ci riesce torna intero */
    salva(p);
}

static void ripristina(struct Pannello *p)
{
    rid_chiudi(p);
    p->ridotto = 0;
    pan_apri(p, 1);
    salva(p);
}

static void scegli_pannello(void)
{
    if (fs.win) { WindowToFront(fs.win); ActivateWindow(fs.win); suona(fs.win); return; }
    if (!schermo_prendi()) return;
    sc_svuota();
    if (per_ogni_file(sc_metti)) sc_apri(SC_PANNELLO);
    else im_apri(NULL);
}

static void sc_rifai(void)              /* la lista e' cambiata */
{
    GT_SetGadgetAttrs(fs.g[G_LISTA], fs.win, NULL, GTLV_Labels, ~0UL, TAG_DONE);
    sc_svuota();
    per_ogni_file(sc_metti);
    sc_scelta = -1;
    GT_SetGadgetAttrs(fs.g[G_LISTA], fs.win, NULL, GTLV_Labels, (ULONG)&sc_lista, GTLV_Selected, ~0UL, TAG_DONE);
}

/* "Prova" -> "Prova 2": stessi pulsanti, chiuso, non parte con DOpus */
static void duplica(struct Pannello *p)
{
    struct Pannello *q;
    char base[32], nome[32];
    int i;

    copia(base, p->nome, NOMEMAX - 3);
    for (i = 2; i < 1000; i++) {
        fmt(nome, "%s %ld", (LONG)base, (LONG)i);
        if (!cerca(nome) && !esiste(nome)) break;
    }
    if (i == 1000 || !(q = nuovo_pannello(nome, p->col, p->righe))) { suona(fs.win); return; }
    q->tot = p->tot; q->w = p->w; q->h = p->h;
    q->fuori = p->fuori; q->comeicona = p->comeicona;
    if (p->x >= 0) { q->x = p->x + 20; q->y = p->y + 20; }
    for (i = 0; i < MAXT; i++) if (p->t[i] && (q->t[i] = nuovo_tasto())) *q->t[i] = *p->t[i];
    salva(q);
}

static int cancella_davvero(const char *nome)
{
    struct Pannello *p = cerca(nome);
    char b[80];

    percorso(b, nome, ESTENS);
    if (esiste(nome) && !DeleteFile((CONST_STRPTR)b)) return 0;
    if (p) {
        if (ed_p == p) ed_chiudi();
        if (im_p == p && fi.win) fin_chiudi(&fi);
        via_tutto(p);
        libera_pannello(p);
    }
    aggiorna_env();
    return 1;
}

static void cancella(const char *nome)
{
    struct Pannello *p = cerca(nome);

    if (p && volo && volo->p == p) { suona(fs.win); return; }      /* lo sta copiando in DOpus */
    if (avviso(S(VT_G_SICURO), S(VT_G_SCELTA), nome) != 1) return;
    if (!cancella_davvero(nome)) avviso(S(VT_G_NOCANC), "Ok", nome);
}

static void eventi_scelta(void)
{
    struct IntuiMessage *im;

    while (fs.win && (im = GT_GetIMsg(fs.win->UserPort))) {
        ULONG cl = im->Class, sec = im->Seconds, mic = im->Micros;
        UWORD co = im->Code;
        struct Gadget *g = (struct Gadget *)im->IAddress;
        int fatto = 0;                  /* cosa fare della voce scelta: G_SC... */

        GT_ReplyIMsg(im);
        if (cl == IDCMP_REFRESHWINDOW) { GT_BeginRefresh(fs.win); GT_EndRefresh(fs.win, TRUE); }
        else if (cl == IDCMP_CLOSEWINDOW || (cl == IDCMP_RAWKEY && co == 0x45)) sc_chiudi();
        else if (cl == IDCMP_RAWKEY && co == 0x44) fatto = G_SCOK;
        else if (cl == IDCMP_GADGETUP) switch (g->GadgetID) {
            case G_LISTA:
                if (sc_scelta == co && DoubleClick(sc_sec, sc_mic, sec, mic)) fatto = G_SCOK;
                sc_scelta = co; sc_sec = sec; sc_mic = mic;
                break;
            case G_SCOK: case G_SCCAMBIA: case G_SCCOPIA: case G_SCCANC: fatto = g->GadgetID; break;
            case G_SCNUOVO: sc_chiudi(); im_apri(NULL); break;
            case G_SCNO: sc_chiudi(); break;
        }
        if (fatto) {
            struct Node *n = sc_lista.lh_Head;
            char nome[44];
            int i;

            if (sc_scelta < 0) { suona(fs.win); continue; }
            if (sc_scopo == SC_CODICE) { if (fe.win && sc_scelta < NCODICI) ed_codice(sc_scelta); continue; }
            for (i = 0; i < sc_scelta && n->ln_Succ; i++) n = n->ln_Succ;
            if (!n->ln_Succ) continue;
            copia(nome + 1, n->ln_Name, sizeof(nome) - 1);
            if (fatto == G_SCCANC) { cancella(nome + 1); sc_rifai(); continue; }
            if (fatto == G_SCCOPIA) {
                struct Pannello *p = prendi(nome + 1);

                if (p) { duplica(p); sc_rifai(); }
                else avviso(S(VT_NOLEGGE), "Ok", nome + 1);
                continue;
            }
            sc_chiudi();
            if (sc_scopo == SC_COMANDO) { nome[0] = '*'; if (fe.win) ed_aggiungi(nome); }
            else {
                struct Pannello *p = prendi(nome + 1);

                if (!p) avviso(S(VT_NOLEGGE), "Ok", nome + 1);
                else if (fatto == G_SCCAMBIA) im_apri(p);
                else mostra_pannello(p, 1);
            }
        }
    }
}

/* esporta il gruppo PEZZO (42 caselle) in una bancata di DOpus. 0 = finito */
static int esporta(struct Pannello *p, int pezzo)
{
    struct Invio *v;
    int i, n = 0;

    while (pezzo * (TASTI_BANCO / 2) < MAXT) {
        for (i = n = 0; i < TASTI_BANCO / 2 && pezzo * (TASTI_BANCO / 2) + i < MAXT; i++)
            if (p->t[pezzo * (TASTI_BANCO / 2) + i]) n++;
        if (n) break;
        pezzo++;
    }
    if (!n) return 0;
    if (!(v = nuovo_invio(TB_ESPORTA))) { suona(p->win); return 0; }
    for (i = 0; i < TASTI_BANCO; i++) dati_vuoti(&v->b.tab[i]);
    for (i = 0; i < TASTI_BANCO / 2 && pezzo * (TASTI_BANCO / 2) + i < MAXT; i++) {
        struct Tasto *t = p->t[pezzo * (TASTI_BANCO / 2) + i];

        if (t) { v->b.tab[i] = t->d[0]; v->b.tab[i + TASTI_BANCO / 2] = t->d[1]; }
    }
    v->p = p; v->pezzo = pezzo;
    return spedisci(v);
}

static void importa(struct TastoDati *tab)
{
    struct Pannello *p;
    char nome[32];
    int i;

    copia(nome, "DOpus", sizeof(nome));
    for (i = 2; cerca(nome) || esiste(nome); i++) fmt(nome, "DOpus %ld", (LONG)i);
    if (!(p = nuovo_pannello(nome, 7, 6))) return;
    for (i = 0; i < TASTI_BANCO / 2; i++) {
        struct Tasto *t = nuovo_tasto();

        if (!t) break;
        t->d[0] = tab[i]; t->d[1] = tab[i + TASTI_BANCO / 2];
        if (tasto_vuoto(t)) FreeVec(t); else p->t[i] = t;
    }
    mostra_pannello(p, 1);
    salva(p);
}

/* l'esito di un pulsante premuto dall'agente (vedi agente()) */
static void ag_esito(struct Invio *v)
{
    copia(v->ag->out, v->b.esito == TB_FATTO ? "ok: queued in DOpus\n" :
        v->b.esito == TB_OCCUPATO ? "error: DOpus is busy, try again\n" : "error: refused by DOpus\n", v->ag->max);
    ReplyMsg(&v->ag->m);
}

static void risposta(struct Invio *v)
{
    struct Window *w = finestra_qualsiasi();
    char *a, *b;

    volo = NULL;
    if (v->ag) ag_esito(v);
    else if (v->b.esito != TB_FATTO) {
        if (v->b.op == TB_ESEGUI || !w) suona(w);
        else avviso(S(VT_OCCUPATO), "Ok", NULL);
    }
    else switch (v->b.op) {
        case TB_BANCO: importa(v->b.tab); break;
        case TB_COMANDI:
            if (!fe.win || fs.win) break;
            sc_svuota();
            for (a = v->b.buf; *a; a = b + 1) {
                if (!(b = strchr(a, '\n'))) break;
                *b = 0;
                sc_metti(a, 0);
            }
            sc_apri(SC_COMANDO);
            break;
        case TB_ESPORTA:
            if (!esporta(v->p, v->pezzo + 1)) avviso(S(VT_ESPORTATO), "Ok", v->p->nome);
            break;
    }
    libera_invio(v);
}

/* ritorna 0 se la finestra di P non c'e' piu' */
static int comando_menu(struct Pannello *p, int id)
{
    struct Invio *v;

    switch (id) {
        case M_NUOVO: im_apri(NULL); break;
        case M_APRI: scegli_pannello(); break;
        case M_IMPOSTA: im_apri(p); break;
        case M_RIGA:
            if ((p->tot + 1) * p->col > MAXT) { suona(p->win); break; }
            p->tot++;
            misure(p);
            p->scorr = p->tot - p->vis;
            barra_metti(p);
            dis_tutto(p);
            salva(p);
            break;
        case M_MODIFICA: p->modifica = !p->modifica; titolo(p); break;
        case M_IMPORTA: if ((v = nuovo_invio(TB_BANCO))) spedisci(v); else suona(p->win); break;
        case M_ESPORTA:
            if (volo) { suona(p->win); break; }
            if (avviso(S(VT_E_SICURO), S(VT_E_SCELTA), p->nome) != 1) break;
            if (!esporta(p, 0) && !volo) suona(p->win);
            break;
        case M_CHIUDI: chiudi_pannello(p); break;
        case M_ICONA: riduci(p); break;
        /* con le Impostazioni aperte sullo stesso pannello si aggiornano anche
           li', se no il loro Ok rimetterebbe il valore di prima */
        case M_FUORI:
            p->fuori = !p->fuori;
            if (fi.win && im_p == p) {
                im_fuori = p->fuori;
                GT_SetGadgetAttrs(fi.g[I_FUORI], fi.win, NULL, GTCB_Checked, im_fuori, TAG_DONE);
            }
            salva(p);
            break;
        case M_AVVIO:
            p->avvio = !p->avvio;
            if (fi.win && im_p == p) {
                im_avvio = p->avvio;
                GT_SetGadgetAttrs(fi.g[I_AVVIO], fi.win, NULL, GTCB_Checked, im_avvio, TAG_DONE);
            }
            if (salva(p)) aggiorna_env();
            break;
    }
    return p->win != NULL;
}

/* il destro sui pulsanti e' la seconda funzione, altrove apre il menu */
static void trappola(struct Pannello *p, int x, int y)
{
    int si = quale(p, x, y) >= 0;

    if (si == ((p->win->Flags & WFLG_RMBTRAP) != 0)) return;
    Forbid();
    if (si) p->win->Flags |= WFLG_RMBTRAP; else p->win->Flags &= ~WFLG_RMBTRAP;
    Permit();
}

static void tasto_premuto(struct Pannello *p, int key, int qual)
{
    int i, l;

    for (i = 0; i < MAXT; i++) if (p->t[i])
        for (l = 0; l < 2; l++) {
            struct TastoDati *d = &p->t[i]->d[l];

            if (d->key == key && d->key != 0xff && d->qual == qual && d->func[0]) { esegui(p, i, l, NULL); return; }
        }
}

static void eventi_pannello(struct Pannello *p)
{
    struct IntuiMessage *im;

    while (p->win && (im = (struct IntuiMessage *)GetMsg(p->win->UserPort))) {
        ULONG cl = im->Class;
        UWORD co = im->Code, q = im->Qualifier;
        int x = im->MouseX, y = im->MouseY, i, giu, lato;
        ULONG posto = 0;

        /* la lista dei tag e' valida solo prima della risposta */
        if (cl == IDCMP_IDCMPUPDATE && p->prop) GetAttr(PGA_Top, p->prop, &posto);
        ReplyMsg((struct Message *)im);
        switch (cl) {
            case IDCMP_CLOSEWINDOW: chiudi_pannello(p); break;
            case IDCMP_REFRESHWINDOW: BeginRefresh(p->win); dis_tutto(p); EndRefresh(p->win, TRUE); break;
            case IDCMP_NEWSIZE:
                misure(p);
                dis_tutto(p);
                barra_metti(p);
                posto_dopo(p, p->win);
                break;
            case IDCMP_CHANGEWINDOW: posto_dopo(p, p->win); break;
            case IDCMP_INTUITICKS: if (p->attesa && --p->attesa == 0) posto_adesso(p, p->win); break;
            case IDCMP_GADGETUP: riduci(p); break;
            case IDCMP_IDCMPUPDATE: scorri(p, (int)posto); break;
            case IDCMP_ACTIVEWINDOW:
                trappola(p, p->win->MouseX, p->win->MouseY);
                break;
            case IDCMP_INACTIVEWINDOW:
                /* fuori da questa finestra i battiti non arrivano: subito */
                posto_adesso(p, p->win);
                break;
            case IDCMP_MOUSEMOVE: trappola(p, x, y); break;
            case IDCMP_RAWKEY:
                if (co == 0x7A || co == 0x7B) {             /* rotella */
                    scorri(p, p->scorr + (co == 0x7A ? -1 : 1));
                    barra_metti(p);
                }
                else if (co < 0x60 && !(q & IEQUALIFIER_REPEAT)) tasto_premuto(p, co, q & QUALI);
                break;
            case IDCMP_MOUSEBUTTONS:
                lato = (co & ~IECODE_UP_PREFIX) == IECODE_RBUTTON;
                giu = !(co & IECODE_UP_PREFIX);
                if (!lato && (co & ~IECODE_UP_PREFIX) != IECODE_LBUTTON) break;
                i = quale(p, x, y);
                if (giu) {
                    if (p->premuto >= 0) break;             /* l'altro bottone e' ancora giu' */
                    p->premuto = i; p->lato = lato;
                    p->maiusc = (q & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT)) != 0;
                    if (i >= 0) dis_cella(p, i);
                }
                else if (p->premuto >= 0 && p->lato == lato) {
                    int era = p->premuto;

                    p->premuto = -1;
                    dis_cella(p, era);
                    if (i != era) break;
                    if (p->modifica || (!lato && !p->t[i]) || p->maiusc ||
                        q & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT))
                        ed_apri(p, i, lato);
                    else esegui(p, i, lato, NULL);
                }
                break;
            case IDCMP_MENUPICK:
                while (co != MENUNULL) {
                    struct MenuItem *it = ItemAddress(p->menu, co);

                    if (!it) break;
                    co = it->NextSelect;
                    if (!comando_menu(p, (int)(ULONG)GTMENUITEM_USERDATA(it))) break;
                }
                break;
        }
    }
}

/* pannello ridotto a barra: il pulsantino o il destro lo riaprono */
static void eventi_barra(struct Pannello *p)
{
    struct IntuiMessage *im;

    while (p->barra && (im = (struct IntuiMessage *)GetMsg(p->barra->UserPort))) {
        ULONG cl = im->Class;
        UWORD co = im->Code;
        int x = im->MouseX, y = im->MouseY;

        ReplyMsg((struct Message *)im);
        switch (cl) {
            case IDCMP_CLOSEWINDOW: chiudi_pannello(p); break;
            case IDCMP_GADGETUP: ripristina(p); break;
            case IDCMP_MOUSEBUTTONS:
                if (co == IECODE_RBUTTON && x >= 0 && y >= 0 && x < p->barra->Width && y < p->barra->Height) ripristina(p);
                break;
            case IDCMP_CHANGEWINDOW: posto_dopo(p, p->barra); break;
            case IDCMP_INTUITICKS: if (p->attesa && --p->attesa == 0) posto_adesso(p, p->barra); break;
            case IDCMP_INACTIVEWINDOW: posto_adesso(p, p->barra); break;
        }
    }
}

/* ------------------------------------ file lasciati sui pulsanti */
static int finisce(const char *s, const char *f)
{
    int n = strlen(s), m = strlen(f);

    return n > m && !stricmp(s + n - m, f);
}

/* che pulsante diventa FILE: cassetto = lo apre in lista; programma = si
   lancia (dal Workbench se ha l'icona da programma); script e ARexx = si
   eseguono; il resto = come un doppio clic in DOpus. 0 = non si puo' */
static int riconosci(char *file, struct TastoDati *d)
{
    struct FileInfoBlock *fib;
    struct DiskObject *ob;
    char *n;
    ULONG testa = 0;
    BPTR l, f;
    int tipo = 0, script = 0;

    if (finisce(file, ".info")) {       /* l'icona vale per il suo file, se c'e' */
        n = file + strlen(file) - 5;
        *n = 0;
        if ((l = Lock((CONST_STRPTR)file, ACCESS_READ))) UnLock(l); else *n = '.';
    }
    if (!(l = Lock((CONST_STRPTR)file, ACCESS_READ))) return 0;
    if ((fib = AllocDosObject(DOS_FIB, NULL))) {
        if (Examine(l, fib)) { tipo = fib->fib_DirEntryType; script = (fib->fib_Protection & FIBF_SCRIPT) != 0; }
        FreeDosObject(DOS_FIB, fib);
    }
    UnLock(l);
    /* il comando intero deve stare nel pulsante, senza virgolette dentro */
    if (!tipo || strlen(file) > TASTO_FUNC - 16 || strchr(file, '"') || strchr(file, '{')) return 0;

    d->which = FLAG_ASYNC;
    d->stack = 4000;
    if (tipo > 0) fmt(d->func, "*ScanDir \"%s\"", (LONG)file);
    else {
        if ((f = Open((CONST_STRPTR)file, MODE_OLDFILE))) { Read(f, &testa, 4); Close(f); }
        if (testa == 0x3F3) {
            ob = IconBase ? GetDiskObject((CONST_STRPTR)file) : NULL;
            if (ob && ob->do_Type == WBTOOL) {
                fmt(d->func, "%%\"%s\"", (LONG)file);
                if (ob->do_StackSize > d->stack) d->stack = ob->do_StackSize;
            }
            else fmt(d->func, "\"%s\"", (LONG)file);
            if (ob) FreeDiskObject(ob);
        }
        else if (finisce(file, ".rexx") || finisce(file, ".rx")) fmt(d->func, "&\"%s\"", (LONG)file);
        else if (script) fmt(d->func, "$\"%s\"", (LONG)file);
        else fmt(d->func, "*OpenFile \"%s\"", (LONG)file);
    }
    copia(d->nome, (char *)FilePart((CONST_STRPTR)file), TASTO_NOME);
    if (!d->nome[0]) {                  /* un disco: "Lavoro:" */
        copia(d->nome, file, TASTO_NOME);
        if ((n = strchr(d->nome, ':'))) *n = 0;
    }
    return 1;
}

static int occupato(struct Pannello *p, int i) { return p->t[i] && p->t[i]->d[0].func[0]; }

/* MOLTI: nella prima casella vuota da I in poi, senza chiedere niente */
static void lasciato(struct Pannello *p, int i, char *file, int molti)
{
    struct TastoDati d, *v;
    int fine = p->tot * p->col;

    if (fine > MAXT) fine = MAXT;
    if (molti) for (; i >= 0 && i < fine && (occupato(p, i) || (fe.win && ed_p == p && ed_i == i)); i++) ;
    /* fuori dai pulsanti, pannello pieno, o pulsante aperto nell'editor */
    if (i < 0 || i >= fine || (fe.win && ed_p == p && ed_i == i)) { suona(p->win); return; }
    if (!molti && occupato(p, i)) {
        int r = avviso(S(VT_L_USATO), S(VT_L_SCELTA), p->t[i]->d[0].nome);

        if (r == 2) esegui(p, i, 0, file);
        if (r != 1) return;
    }
    dati_vuoti(&d);
    if (!riconosci(file, &d) || (!p->t[i] && !(p->t[i] = nuovo_tasto()))) { suona(p->win); return; }
    /* colori, tasto rapido e clic destro restano quelli della casella; il
       nome solo se era una scritta senza funzione */
    v = &p->t[i]->d[0];
    if (v->nome[0] && !v->func[0]) copia(d.nome, v->nome, TASTO_NOME);
    d.fpen = v->fpen; d.bpen = v->bpen; d.angolo = v->angolo; d.key = v->key; d.qual = v->qual;
    *v = d;
    dis_cella(p, i);
    salva(p);
}

/* icone dal Workbench: doppio clic sull'icona di un pannello, o file lasciati
   su un pannello. Il messaggio puo' essere vecchio: si controlla che il
   pannello ci sia ancora */
static void eventi_icone(void)
{
    struct AppMessage *am;
    struct Pannello *p;
    char file[256];
    int i, a, n, x, y;

    while (app && (am = (struct AppMessage *)GetMsg(app))) {
        for (p = primo; p && (uscita || (ULONG)p != am->am_UserData); p = p->next) ;
        n = am->am_NumArgs; x = am->am_MouseX; y = am->am_MouseY;
        if (p && am->am_Type == AMTYPE_APPICON) {
            if (!p->appicon) p = NULL;
            i = 0;
        }
        else {
            if (p && !p->win) p = NULL;
            i = p ? quale(p, x, y) : -1;
        }
        file[0] = 0;
        for (a = 0; p && a < n; a++) {
            struct WBArg *w = &am->am_ArgList[a];

            if (!w->wa_Lock || !NameFromLock(w->wa_Lock, (STRPTR)file, sizeof(file)) ||
                (w->wa_Name && w->wa_Name[0] && !AddPart((STRPTR)file, (CONST_STRPTR)w->wa_Name, sizeof(file)))) {
                file[0] = 0;
                suona(p->win);
            }
            else if (n > 1 || p->appicon) lasciato(p, i, file, 1);
        }
        ReplyMsg((struct Message *)am);
        if (!p) continue;
        if (!n) { if (p->appicon) ripristina(p); }
        /* uno solo: puo' fare una domanda, quindi dopo la risposta al Workbench */
        else if (n == 1 && !p->appicon && file[0]) lasciato(p, i, file, 0);
    }
}

static int qualcosa_aperto(void)
{
    struct Pannello *p;

    if (fe.win || fi.win || fs.win) return 1;
    for (p = primo; p; p = p->next) if (p->win || p->barra) return 1;
    return 0;
}

/* ------------------------------------------------- messaggi di DOpus */
static void nascondi(void)
{
    struct Pannello *p;

    visibili = icona = 0;
    if (fs.win) sc_chiudi();
    if (fe.win) ed_chiudi();
    if (fi.win) fin_chiudi(&fi);
    for (p = primo; p; p = p->next) via_tutto(p);
    schermo_lascia();
}

/* DOpus diventa un'icona: chi deve restare resta (o passa sul Workbench, se
   DOpus aveva uno schermo suo che ora si chiude) */
static void dopus_icona(void)
{
    struct Pannello *p;

    if (!su_wb) nascondi();
    else {
        if (fe.win && !ed_p->fuori) { if (fs.win) sc_chiudi(); ed_chiudi(); }
        if (fi.win && im_p && !im_p->fuori) fin_chiudi(&fi);
        for (p = primo; p; p = p->next) if (!p->fuori) via_tutto(p);
    }
    visibili = 0;
    icona = 1;
    for (p = primo; p; p = p->next) if (p->mostra && p->fuori && !p->win) apri_giusto(p, 0);
}

/* ============================================== comandi dell'agente IA
   DOpusCmd panels / panel <nome> <azione> ... (idea dell'utente, 26/12/26).
   Regola: leggere si puo' sempre; cambiare e premere solo col bus acceso
   (ENV:DOpusAgent, come in agent.c); togliere o sostituire qualcosa che c'e'
   gia' lo decide l'utente, con una domanda che fa QUESTO programma (se non
   l'ha spenta lui in AgenteIA: ENV:DOpusAgentAsk = 0). */
static char *ag_o;
static ULONG ag_max;

static void ag_put(const char *t) { acat(ag_o, t, ag_max); }
static void ag_riga(const char *k, const char *v) { ag_put(k); ag_put("="); ag_put(v); ag_put("\n"); }
static void ag_num(const char *k, LONG v) { char b[16]; fmt(b, "%ld", v); ag_riga(k, b); }
static int  ag_no(const char *t) { ag_put("error: "); ag_put(t); ag_put("\n"); return 1; }

/* niente aperto: senza questo il modulo uscirebbe prima del comando */
static void ag_aspetta(void)
{
    int i;

    for (i = 0; i < 50 && !porta->mp_MsgList.lh_Head->ln_Succ && !qualcosa_aperto(); i++) Delay(5);
}

static int ag_permesso(void)
{
    char b[8];

    return GetVar((CONST_STRPTR)"DOpusAgent", (STRPTR)b, sizeof(b) - 1, 0) > 0 && b[0] != '0';
}

static int ag_chiedi(int testo, const char *a, const char *b)
{
    char t[300], v[8];
    struct Screen *s;

    /* spunta "Conferme" di AgenteIA: solo uno 0 scritto dall'utente la toglie */
    if (GetVar((CONST_STRPTR)"DOpusAgentAsk", (STRPTR)v, sizeof(v) - 1, 0) > 0 && v[0] == '0') return 1;
    fmt(t, S(testo), (LONG)a, (LONG)b);
    /* senza nostre finestre la domanda esce sullo schermo pubblico: davanti */
    if (!finestra_qualsiasi() && (s = LockPubScreen(NULL))) { ScreenToFront(s); UnlockPubScreen(NULL, s); }
    return avviso("%s", S(VT_AG_SCELTA), t) == 1;
}

static int ag_nome_ok(const char *n)
{
    int i;

    for (i = 0; n[i]; i++) if (n[i] == '/' || n[i] == ':' || n[i] == '"' || (UBYTE)n[i] < 32) return 0;
    return i > 0 && i <= NOMEMAX && n[i - 1] != ' ';
}

static void ag_elenco(const char *nome, int avvio)
{
    struct Pannello *p = cerca(nome);

    ag_put("panel="); ag_put(nome);
    ag_put(p && (p->win || p->barra || p->appicon) ? (p->win ? " | open" : " | iconified") : " | closed");
    ag_put(avvio ? " | opens with DOpus\n" : "\n");
}

/* "#3" = casella 3; altrimenti il nome sul pulsante; un numero da solo vale
   come casella se nessun pulsante si chiama cosi' */
static int ag_quale(struct Pannello *p, const char *s)
{
    int i;

    if (s[0] != '#')
        for (i = 0; i < MAXT; i++) if (p->t[i] && p->t[i]->d[0].nome[0] && !stricmp(p->t[i]->d[0].nome, s)) return i;
    if (s[0] == '#') s++;
    if (*s < '1' || *s > '9') return -1;
    i = numero(s) - 1;
    return i < (MAXT / p->col) * p->col ? i : -1;
}

static int ag_vuota(struct Pannello *p)         /* prima casella vuota, anche in una riga nuova */
{
    int i;

    for (i = 0; i < (MAXT / p->col) * p->col; i++) if (!p->t[i]) return i;
    return -1;
}

static int ag_fatto(struct Pannello *p)
{
    int ok;

    aggiusta_righe(p);
    if (p->win) { misure(p); dis_tutto(p); barra_metti(p); }
    ok = salva(p);
    if (fs.win && sc_scopo == SC_PANNELLO) sc_rifai();
    ag_put(ok ? "ok\n" : "error: changed, but the file was not saved\n");
    return 1;
}

static int ag_pulsanti(struct Pannello *p)
{
    int i, n = 0;

    for (i = 0; i < MAXT; i++) if (p->t[i]) n++;
    ag_riga("panel", p->nome);
    ag_num("columns", p->col); ag_num("rows", p->tot); ag_num("visible_rows", p->righe);
    ag_riga("state", p->win ? "open" : (p->barra || p->appicon) ? "iconified" : "closed");
    ag_num("startup", p->avvio); ag_num("stay", p->fuori);
    ag_num("buttons", n);
    for (i = 0; i < MAXT; i++) if (p->t[i]) {
        ag_num("button", i + 1);
        ag_riga("  label", p->t[i]->d[0].nome);
        ag_riga("  function", p->t[i]->d[0].func);
        if (p->t[i]->d[1].func[0]) {
            if (p->t[i]->d[1].nome[0]) ag_riga("  right_label", p->t[i]->d[1].nome);
            ag_riga("  right", p->t[i]->d[1].func);
        }
    }
    return 1;
}

/* 1 = rispondere subito; 0 = la risposta la da' ag_esito() */
static int agente(struct TastiAgente *m)
{
    char *a[8], file[256];
    struct Pannello *p;
    struct Tasto *t;
    struct TastoDati d;
    const char *nome, *che;
    int i, j, n = m->n, lato;

    for (i = 0; i < 8; i++) {
        a[i] = i < n && m->arg[i] ? m->arg[i] : (char *)"";
        /* un a capo romperebbe le righe del file del pannello */
        for (j = 0; a[i][j]; j++) if ((UBYTE)a[i][j] < 32) a[i][j] = ' ';
    }
    ag_o = m->out; ag_max = m->max;
    ag_o[0] = 0;
    if (!stricmp(a[0], "panels")) {
        i = per_ogni_file(ag_elenco);
        ag_num("panels", i);
        return 1;
    }
    nome = a[1]; che = a[2];
    if (!ag_nome_ok(nome)) return ag_no("bad panel name (1-24 characters, no / : \")");
    p = prendi(nome);
    if (!che[0] || !stricmp(che, "buttons")) return p ? ag_pulsanti(p) : ag_no("no such panel (see: panels)");
    if (!ag_permesso()) return ag_no("the agent bus is off (AgenteIA module, or ENV:DOpusAgent)");

    if (!stricmp(che, "new")) {
        int c = n > 3 ? numero(a[3]) : 4, r = n > 4 ? numero(a[4]) : 4;

        if (p || esiste(nome)) return ag_no("this panel already exists");
        if (c < 1 || c > MAXCOL || r < 1 || r > MAXT / c) return ag_no("bad size");
        if (!(p = nuovo_pannello(nome, c, r))) return ag_no("out of memory");
        return ag_fatto(p);
    }
    if (!p) return ag_no("no such panel (see: panels)");
    /* l'utente ci sta lavorando a mano: le sue modifiche vengono prima */
    if ((fe.win && ed_p == p) || (fi.win && im_p == p) || (volo && volo->p == p))
        return ag_no("the user is editing this panel right now");

    if (!stricmp(che, "open")) {
        if (!visibili && !icona) return ag_no("DOpus has no window now");
        mostra_pannello(p, 1);
        ag_put(p->win ? "ok\n" : "error: cannot open the window\n");
        return 1;
    }
    if (!stricmp(che, "close")) { chiudi_pannello(p); ag_put("ok\n"); return 1; }
    if (!stricmp(che, "iconify")) {
        if (!p->win) return ag_no("the panel is not open");
        riduci(p);
        ag_put("ok\n");
        return 1;
    }
    if (!stricmp(che, "delete")) {
        if (!ag_chiedi(VT_AG_CANC, p->nome, "")) return ag_no("the user said no");
        if (!cancella_davvero(nome)) return ag_no("cannot delete the file");
        if (fs.win && sc_scopo == SC_PANNELLO) sc_rifai();
        ag_put("ok\n");
        return 1;
    }
    if (!stricmp(che, "rename")) {
        if (!ag_nome_ok(a[3])) return ag_no("bad new name (1-24 characters, no / : \")");
        if (stricmp(a[3], p->nome) && (cerca(a[3]) || esiste(a[3]))) return ag_no("a panel with the new name exists");
        if (!rinomina(p, a[3])) return ag_no("cannot rename the file");
        titolo(p);
        return ag_fatto(p);
    }
    if (!stricmp(che, "option")) {
        int si = !stricmp(a[4], "on");

        if (!si && stricmp(a[4], "off")) return ag_no("usage: panel <panel> option startup|stay on|off");
        if (!stricmp(a[3], "startup")) p->avvio = si;
        else if (!stricmp(a[3], "stay")) p->fuori = si;
        else return ag_no("usage: panel <panel> option startup|stay on|off");
        if (p->win) menu_metti(p);
        ag_fatto(p);
        aggiorna_env();
        return 1;
    }

    /* da qui in poi: un pulsante */
    if (!stricmp(che, "add")) {
        if (!a[3][0] || strlen(a[3]) >= sizeof(file)) return ag_no("usage: panel <panel> add <path> [label]");
        copia(file, a[3], sizeof(file));
        dati_vuoti(&d);
        if (!riconosci(file, &d)) return ag_no("file not found, or path not usable");
        if (a[4][0]) copia(d.nome, a[4], TASTO_NOME);
        if ((i = ag_vuota(p)) < 0) return ag_no("the panel is full");
        if (!(p->t[i] = nuovo_tasto())) return ag_no("out of memory");
        p->t[i]->d[0] = d;
        ag_num("button", i + 1);
        ag_riga("function", d.func);
        return ag_fatto(p);
    }
    if (!stricmp(che, "set")) {
        lato = !stricmp(a[6], "right");
        if (n < 6 || !a[5][0]) return ag_no("usage: panel <panel> set <button|+> <label> <function> [right]");
        if (strlen(a[4]) >= TASTO_NOME || strlen(a[5]) >= TASTO_FUNC) return ag_no("label (39) or function (255) too long");
        i = !strcmp(a[3], "+") ? ag_vuota(p) : ag_quale(p, a[3]);
        if (i < 0) return ag_no("no such button, or panel full");
        t = p->t[i];
        if (t && t->d[lato].func[0] && !ag_chiedi(VT_AG_SOST, t->d[0].nome, p->nome)) return ag_no("the user said no");
        if (!t && !(t = p->t[i] = nuovo_tasto())) return ag_no("out of memory");
        if (a[4][0]) copia(t->d[lato].nome, a[4], TASTO_NOME);
        /* sul pulsante si legge il nome del sinistro: vuoto non dice niente */
        if (!t->d[0].nome[0]) copia(t->d[0].nome, a[4], TASTO_NOME);
        copia(t->d[lato].func, a[5], TASTO_FUNC);
        /* i programmi non devono fermare DOpus finche' girano */
        t->d[lato].which = a[5][0] == '*' ? 0 : FLAG_ASYNC;
        ag_num("button", i + 1);
        return ag_fatto(p);
    }
    if ((i = ag_quale(p, a[3])) < 0) return ag_no(a[3][0] ? "no such button, or unknown action" : "unknown action, or button missing");
    t = p->t[i];
    if (!t) return ag_no("that place is empty");
    if (!stricmp(che, "press")) {
        struct Invio *v;

        lato = !stricmp(a[4], "right");
        if (!t->d[lato].func[0]) return ag_no("no function on that side");
        if (!(v = nuovo_invio(TB_ESEGUI))) return ag_no("DOpus is busy, try again");
        v->b.uno = t->d[lato];
        if (!v->b.uno.nome[0]) copia(v->b.uno.nome, t->d[0].nome, TASTO_NOME);
        v->ag = m;
        return !spedisci(v);
    }
    if (!stricmp(che, "clear")) {
        if (!ag_chiedi(VT_AG_TOGLI, t->d[0].nome, p->nome)) return ag_no("the user said no");
        FreeVec(t);
        p->t[i] = NULL;
        return ag_fatto(p);
    }
    if (!stricmp(che, "move")) {            /* se c'e' gia' un pulsante si scambiano */
        if ((j = ag_quale(p, a[4])) < 0) return ag_no("usage: panel <panel> move <button> <place>");
        p->t[i] = p->t[j];
        p->t[j] = t;
        return ag_fatto(p);
    }
    if (!stricmp(che, "color")) {
        if (n < 6 || a[4][0] < '0' || a[4][0] > '9' || a[5][0] < '0' || a[5][0] > '9' || numero(a[4]) > 15 || numero(a[5]) > 15)
            return ag_no("usage: panel <panel> color <button> <text 0-15> <background 0-15> [right]");
        lato = !stricmp(a[6], "right");
        t->d[1].fpen = numero(a[4]);
        t->d[1].bpen = numero(a[5]);
        if (!lato) { t->d[0].fpen = t->d[1].fpen; t->d[0].bpen = t->d[1].bpen; }    /* senza "right": tutti e due */
        return ag_fatto(p);
    }
    return ag_no("unknown action");
}

static char  av_nomi[16][32];
static int   av_n;
static void avvio_metti(const char *nome, int avvio)
{
    if (avvio && av_n < 16) copia(av_nomi[av_n++], nome, 32);
}

static char  uno_nome[32];
static void  uno_metti(const char *nome, int avvio) { (void)avvio; copia(uno_nome, nome, 32); }

static void messaggio(struct TastiMsg *m)
{
    struct Pannello *p;
    int i, n;

    if (m->magia != TASTI_MAGIA) return;
    if (m->cmd == TASTI_ESCI) { nascondi(); uscita = 1; return; }
    if (m->cmd == TASTI_NASCONDI) { nascondi(); return; }
    if (m->cmd == TASTI_ICONA) { dopus_icona(); return; }

    if (m->cmd == TASTI_LASCIA) {
        /* anche se una barra: un pannello ridotto prende il file lo stesso */
        for (p = primo; p; p = p->next) {
            if (p->barra && p->barra == m->win) { lasciato(p, 0, m->file, 1); break; }
            if (!p->win || p->win != m->win) continue;
            lasciato(p, quale(p, m->x - p->win->LeftEdge, m->y - p->win->TopEdge), m->file, m->molti);
            break;
        }
        return;
    }

    copia(porta_dopus, m->porta, sizeof(porta_dopus));
    if (m->cmd == TASTI_RESTA && !m->schermo[0]) {      /* DOpus e' un'icona */
        if (!visibili) icona = 1;
        ag_aspetta();
        return;
    }
    /* schermo o colori cambiati, o pannelli in visita sul Workbench: si
       riapre tutto da capo */
    if ((icona && !su_wb) || strcmp(scr_nome, m->schermo) || memcmp(penne, m->penne, 16) ||
        d_fg != m->fg || d_bg != m->bg || d_shine != m->shine || d_shadow != m->shadow) {
        nascondi();
        copia(scr_nome, m->schermo, sizeof(scr_nome));
        memcpy(penne, m->penne, 16);
        d_fg = m->fg; d_bg = m->bg; d_shine = m->shine; d_shadow = m->shadow;
    }
    if (!scr) penne_ok = scr_nome[0] != 0;
    su_wb = !stricmp(scr_nome, "Workbench");
    visibili = 1;
    icona = 0;
    for (p = primo; p; p = p->next) if (p->mostra && !p->win) apri_giusto(p, 0);

    if (m->cmd == TASTI_RESTA) { ag_aspetta(); return; }
    if (m->cmd == TASTI_AVVIO) {
        av_n = 0;
        per_ogni_file(avvio_metti);
        for (i = 0; i < av_n; i++) if ((p = prendi(av_nomi[i]))) mostra_pannello(p, 0);
    }
    else if (m->cmd == TASTI_APRI) {
        if (m->nome[0]) {
            for (i = 0; m->nome[i]; i++) if (m->nome[i] == '/' || m->nome[i] == ':') m->nome[i] = '-';
            if ((p = prendi(m->nome))) mostra_pannello(p, 1);
            else avviso(S(VT_NOLEGGE), "Ok", m->nome);
            return;
        }
        /* senza nome: se ce n'e' uno solo quello, altrimenti si sceglie */
        n = per_ogni_file(uno_metti);
        if (n == 1 && (p = prendi(uno_nome)) && !p->win) mostra_pannello(p, 1);
        else scegli_pannello();
    }
}

static int da_fare(void)                /* c'e' ancora un motivo per restare? */
{
    struct Pannello *p;

    if (volo || fe.win || fi.win || fs.win) return 1;
    for (p = primo; p; p = p->next) if (p->mostra) return 1;
    return 0;
}

int main(void)
{
    struct TastiMsg *m;
    struct Pannello *p, *q;
    struct Process *io = (struct Process *)FindTask(NULL);
    APTR vecchio = io->pr_WindowPtr;
    char *a;
    int i, n = 0;                       /* il primo DOpus aperto e' lo 0 (DOPUS.1) */

    NewList(&sc_lista);
    IntuitionBase = (struct IntuitionBase *)OpenLibrary((CONST_STRPTR)"intuition.library", 39);
    GfxBase       = (struct GfxBase *)OpenLibrary((CONST_STRPTR)"graphics.library", 39);
    GadToolsBase  = OpenLibrary((CONST_STRPTR)"gadtools.library", 39);
    KeymapBase    = OpenLibrary((CONST_STRPTR)"keymap.library", 37);
    AslBase       = OpenLibrary((CONST_STRPTR)"asl.library", 38);
    WorkbenchBase = OpenLibrary((CONST_STRPTR)"workbench.library", 37);
    IconBase      = OpenLibrary((CONST_STRPTR)"icon.library", 37);
    if (!IntuitionBase || !GfxBase || !GadToolsBase || !KeymapBase) goto via;

    TraceInit("dopus_tasti");
    io->pr_WindowPtr = (APTR)-1;        /* niente richieste di dischi */
    if ((a = (char *)GetArgStr())) {
        while (*a == ' ') a++;
        if (*a >= '0' && *a <= '9') n = numero(a);
    }
    fmt(nome_porta, "%s%ld", (LONG)TASTI_PORTA, (LONG)n);

    if (!(risp = CreateMsgPort()) || !(porta = CreateMsgPort())) goto via;
    app = CreateMsgPort();              /* senza: niente icone, solo barre */
    Forbid();
    if (FindPort((CONST_STRPTR)nome_porta)) { Permit(); DeleteMsgPort(porta); porta = NULL; goto via; }
    porta->mp_Node.ln_Name = nome_porta;
    AddPort(porta);
    Permit();

    /* il primo messaggio arriva subito; se nessuno scrive (avviato a mano) si esce */
    for (i = 0; i < 50 && !porta->mp_MsgList.lh_Head->ln_Succ; i++) Delay(5);
    if (i == 50) { avviso(S(VT_AMANO), "Ok", NULL); uscita = 1; }

    for (;;) {
        while ((m = (struct TastiMsg *)GetMsg(porta))) {
            /* questo non e' nostro: si risponde, subito o in risposta() */
            if (m->magia == TASTI_MAGIA && m->cmd == TASTI_AGENTE) {
                if (agente((struct TastiAgente *)m)) ReplyMsg(&m->m);
                continue;
            }
            messaggio(m);
            FreeVec(m);
        }
        while (volo && GetMsg(risp)) risposta(volo);
        if (fe.win) eventi_modifica();
        if (fi.win) eventi_impostazioni();
        if (fs.win) eventi_scelta();
        for (p = primo; p; p = p->next) if (p->win) eventi_pannello(p);
        for (p = primo; p; p = p->next) if (p->barra) eventi_barra(p);
        eventi_icone();
        /* senza finestre lo schermo si lascia: se no il Workbench non si chiude */
        if (scr && !qualcosa_aperto()) schermo_lascia();
        if (!da_fare()) uscita = 1;
        if (uscita) {
            /* un "apri" arrivato proprio ora non deve andare perso */
            Forbid();
            if (porta->mp_MsgList.lh_Head->ln_Succ) { Permit(); uscita = 0; continue; }
            RemPort(porta);
            Permit();
            break;
        }
        {
            ULONG seg = (1UL << porta->mp_SigBit) | (1UL << risp->mp_SigBit) | SIGBREAKF_CTRL_C;

            if (fe.win) seg |= 1UL << fe.win->UserPort->mp_SigBit;
            if (fi.win) seg |= 1UL << fi.win->UserPort->mp_SigBit;
            if (fs.win) seg |= 1UL << fs.win->UserPort->mp_SigBit;
            if (app) seg |= 1UL << app->mp_SigBit;
            for (p = primo; p; p = p->next) {
                if (p->win) seg |= 1UL << p->win->UserPort->mp_SigBit;
                if (p->barra) seg |= 1UL << p->barra->UserPort->mp_SigBit;
            }
            if (Wait(seg) & SIGBREAKF_CTRL_C) { nascondi(); uscita = 1; for (p = primo; p; p = p->next) p->mostra = 0; }
        }
    }
via:
    nascondi();
    /* DOpus risponde sempre, anche uscendo (main20.c): non si libera un
       messaggio che ha ancora lui */
    if (volo) { WaitPort(risp); GetMsg(risp); if (volo->ag) ag_esito(volo); libera_invio(volo); volo = NULL; }
    for (p = primo; p; p = q) { q = p->next; if (p->sporco) salva(p); libera_pannello(p); }
    if (porta) DeleteMsgPort(porta);
    if (risp) DeleteMsgPort(risp);
    if (app) { uscita = 1; eventi_icone(); DeleteMsgPort(app); }
    if (ic_classe) FreeClass(ic_classe);
    appunti_ferma();
    vloc_chiudi();
    io->pr_WindowPtr = vecchio;
    if (IconBase) CloseLibrary(IconBase);
    if (WorkbenchBase) CloseLibrary(WorkbenchBase);
    if (AslBase) CloseLibrary(AslBase);
    if (KeymapBase) CloseLibrary(KeymapBase);
    if (GadToolsBase) CloseLibrary(GadToolsBase);
    if (GfxBase) CloseLibrary((struct Library *)GfxBase);
    if (IntuitionBase) CloseLibrary((struct Library *)IntuitionBase);
    return 0;
}
