/* DOpusCmd.c - PORT ADDITION (11/11/26)
 *
 * "Occhi" su Directory Opus 4, dalla shell: manda un struct DOpusMessage alla
 * porta ARexx di DOpus e stampa la risposta. Lato DOpus il messaggio e' servito
 * in rexx_dispatch() (Program/rexx.c) NEL SUO TASK: nessuna rientranza, nessun
 * polling, e i comandi si serializzano da soli col resto di DOpus.
 *
 * Uso:
 *      DOpusCmd [-p PORTA] status
 *      DOpusCmd [-p PORTA] list [0|1] [sel]
 *      DOpusCmd func "<funzione>" [-w]      -w = aspetta che sia FINITA
 *      DOpusCmd cd <0|1> <percorso> [-w]   legge una cartella in un pannello
 *      DOpusCmd active <0|1> [-w]          rende attivo un pannello
 *      DOpusCmd windows                     finestre aperte (tutti gli schermi)
 *      DOpusCmd gadgets "<titolo>"          pulsanti di una finestra, a coordinate
 *      DOpusCmd click "<titolo>" <n>        preme il pulsante n di quella finestra
 *      DOpusCmd key "<titolo>" <tasto>      un tasto (lettera, esc, return, tab)
 *      DOpusCmd waitwin "<titolo>" [ms] [gone]  aspetta che compaia (o sparisca)
 *      DOpusCmd panels | panel "<nome>" ... pannelli di pulsanti (1.1.5)
 *
 * PORT (12/11/26): bus v2. I comandi func/cd/active entrano in una CODA
 * ordinata dentro DOpus e ricevono un numero (seq); "-w" aspetta che quel
 * numero risulti finito. windows/gadgets/click/key/waitwin non passano da
 * DOpus: guardano le finestre di Intuition (con LockIBase, copiando i dati e
 * stampando DOPO il rilascio) e premono pulsanti/tasti con input.device,
 * come farebbe l'utente. Servono a chiudere i requester senza clic alla cieca.
 *
 * ATTENZIONE (trappola del crt0 di questo port): argv dalla shell non e'
 * affidabile (argc giusto, argv[1] = NULL). La riga di comando si legge con
 * GetArgStr() e si spezza a mano, come in Program/main.c e DOpusRT.
 *
 * Niente stdio: con l'NDK di questa toolchain stdio.h va in conflitto con le
 * proto di dos.library. Si scrive con Write(Output(),...).
 */
#include <exec/types.h>
#include <stdlib.h>   /* atol */
#include <exec/memory.h>
#include <exec/ports.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <string.h>
#include <intuition/intuition.h>
#include <intuition/intuitionbase.h>
#include <devices/input.h>
#include <devices/inputevent.h>
#include <proto/intuition.h>
#include <proto/keymap.h>
#include "amigent.h"   /* PORT 1.1: amigentd 1.5.0 (facoltativo) */

struct IntuitionBase *IntuitionBase = NULL;
struct Library *KeymapBase = NULL;

/* dopusmessage.h usa FILEBUF_SIZE: valore di dopus/dopusbase.h */
#ifndef FILEBUF_SIZE
#define FILEBUF_SIZE 108
#endif

#include <dopus/dopusmessage.h>
#include <dopus/agent.h>
#include "tastiporta.h"
/* PORT 1.1 (26/11/26): numero di versione per il comando Version */
static const char vamp_ver[] __attribute__((used)) = "$VER: DOpusCmd 1.3 (26.12.2026)";


#define MAXARGS 8

static char  argbuf[1024];
static int   argofs;
static char *args[MAXARGS];
static int   nargs;

static void put(const char *s)
{
    if (s && s[0]) Write(Output(), (APTR)s, strlen(s));
}

static void putn(long v)
{
    char b[24], o[26];
    int i = 0, j = 0;
    ULONG u;
    int neg = (v < 0);

    u = neg ? (ULONG)(-v) : (ULONG)v;
    do { b[i++] = (char)('0' + (u % 10)); u /= 10; } while (u);
    if (neg) o[j++] = '-';
    while (i) o[j++] = b[--i];
    o[j] = 0;
    put(o);
}

static void read_args(void)
{
    char *p;

    nargs = 0;
    argofs = 0;
    if (!(p = (char *)GetArgStr())) return;

    while (*p && nargs < MAXARGS) {
        int start;

        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
        if (!*p) break;

        start = argofs;
        if (*p == '"') {
            ++p;
            /* 1.3: *" = virgolette dentro il testo, come in AmigaDOS. Ma "*" da
               solo resta l'asterisco (select 0 "*"). */
            while (*p && *p != '"' && argofs < (int)sizeof(argbuf) - 2) {
                if (p[0] == '*' && p[1] == '"' &&
                    !(argofs == start && (!p[2] || p[2] == ' ' || p[2] == '\t' || p[2] == '\r' || p[2] == '\n'))) ++p;
                argbuf[argofs++] = *p++;
            }
            if (*p == '"') ++p;
        }
        else if (*p == '\'') {              /* 1.3: 'Mio "nome"'. Attenzione: la Shell vede lo stesso > < e ; qui dentro */
            ++p;
            while (*p && *p != '\'' && *p != '\n' && argofs < (int)sizeof(argbuf) - 2)
                argbuf[argofs++] = *p++;
            if (*p == '\'') ++p;
        }
        else while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n' && argofs < (int)sizeof(argbuf) - 2)
            argbuf[argofs++] = *p++;
        argbuf[argofs++] = 0;

        args[nargs++] = &argbuf[start];
    }
}

/* PORT (11/11/26): la porta si cerca e si usa DENTRO Forbid(). Prima si
   teneva il puntatore preso all'avvio: se DOpus usciva nel frattempo, il
   messaggio finiva su una porta gia' liberata (crash). */
#include "../DOpus/src/port/busporta.h"
static const char *g_portname = "";

static int ask(struct MsgPort *port, int command, APTR data)
{
    struct DOpusMessage msg;
    struct MsgPort *reply;
    struct Message *got;

    if (!(reply = CreateMsgPort())) return 0;

    msg.msg.mn_Node.ln_Type = NT_MESSAGE;
    msg.msg.mn_Node.ln_Name = NULL;
    msg.msg.mn_ReplyPort    = reply;
    msg.msg.mn_Length       = (UWORD)sizeof(struct DOpusMessage);
    msg.command = command;
    msg.data    = data;

    (void)port;
    Forbid();
    if (!(port = FindPort((CONST_STRPTR)g_portname))) {
        Permit();
        DeleteMsgPort(reply);
        return 0;
    }
    PutMsg(port, (struct Message *)&msg);
    Permit();

    /* Nessun timeout di proposito: se scadesse e uscissimo, DOpus risponderebbe
       a una porta morta (crash). Se resta appeso, DOpus e' occupato. */
    WaitPort(reply);
    got = GetMsg(reply);
    DeleteMsgPort(reply);

    return got ? 1 : 0;
}

static void do_status(struct MsgPort *port)
{
    static struct AgentStatus st;
    int w;

    if (!ask(port, DOPUSMSG_AGENT_STATUS, &st)) { put("no answer\n"); return; }

    put("version=");        putn(st.version);       put("\n");
    put("active_window=");  putn(st.active_window); put("\n");
    put("busy=");           putn(st.busy);          put("\n");
    put("requester=");      putn(st.requester);     put("\n");
    put("iconified=");      putn(st.iconified);     put("\n");
    put("queued=");         putn(st.queued);        put("\n");
    put("seq_done=");       putn((long)st.seq_done); put("\n");
    put("seq_last=");       putn((long)st.seq_last); put("\n");
    if (st.lastfunc[0]) { put("last_function="); put(st.lastfunc); put("\n"); }
    for (w = 0; w < 2; w++) {
        put("win"); putn(w); put(": dir=\""); put(st.dir[w]); put("\"");
        put(" entries=");  putn(st.entries[w]);
        put(" selected="); putn(st.filesel[w]);
        put(" bytes=");    putn(st.bytestot[w]);
        put("\n");
    }
}

static void do_list(struct MsgPort *port, int win, int onlysel)
{
    struct AgentList al;
    char *buf;

    if (!(buf = AllocMem(65536, MEMF_PUBLIC | MEMF_CLEAR))) { put("out of memory\n"); return; }

    al.win = win;
    al.only_selected = onlysel;
    al.buflen = 65536;
    al.buf = buf;
    al.count = 0;
    al.truncated = 0;

    if (!ask(port, DOPUSMSG_AGENT_LIST, &al)) {
        put("no answer\n");
        FreeMem(buf, 65536);
        return;
    }

    put(buf);
    put("-- entries: "); putn(al.count);
    if (al.truncated) put(" (truncated)");
    put("\n");

    FreeMem(buf, 65536);
}

/* attesa dell'inattivita' di DOpus, LATO CLIENTE: si chiede STATUS finche'
   busy==0. Ogni risposta e' gia' la prova che DOpus e' vivo (il dispatcher
   risponde solo nel suo ciclo); qui si aspetta solo che non abbia una funzione
   in corso. */
static void do_waitidle(struct MsgPort *port, long maxms)
{
    static struct AgentStatus st;
    long atteso = 0;

    if (maxms <= 0) maxms = 10000;

    for (;;) {
        st.busy = 1;
        st.lastfunc[0] = 0;
        if (ask(port, DOPUSMSG_AGENT_STATUS, &st) && st.busy == 0) {
            put("idle after "); putn(atteso); put(" ms");
            if (st.lastfunc[0]) { put("  (last: "); put(st.lastfunc); put(")"); }
            put("\n");
            return;
        }
        if (atteso >= maxms) { put("still busy after "); putn(atteso); put(" ms\n"); return; }
        Delay(5);            /* 5 tick = 100 ms */
        atteso += 100;
    }
}

static void do_select(struct MsgPort *port, int win, const char *name, int deselect)
{
    static struct AgentSelect as;

    as.win = win;
    as.deselect = deselect;
    as.all = (name && name[0] == '*' && name[1] == 0) ? 1 : 0;
    as.count = 0;
    {
        int i = 0;
        while (name && name[i] && i < 63) { as.name[i] = name[i]; ++i; }
        as.name[i] = 0;
    }

    if (!ask(port, DOPUSMSG_AGENT_SELECT, &as)) { put("no answer\n"); return; }

    put("changed: "); putn(as.count); put("\n");
}

static void do_closeviewers(struct MsgPort *port)
{
    static struct AgentClose ac;

    ac.closed = 0;
    if (!ask(port, DOPUSMSG_AGENT_CLOSEVIEWERS, &ac)) { put("no answer\n"); return; }
    put("viewers closed: "); putn(ac.closed); put("\n");
}

static int ha_w(void);
static int wait_seq(struct MsgPort *port, ULONG seq, long maxms);
static void do_func(struct MsgPort *port, const char *f)
{
    static struct AgentFunc af;
    int i = 0;

    while (f && f[i] && i < 95) { af.func[i] = f[i]; ++i; }
    af.func[i] = 0;
    af.started = 0;

    if (!ask(port, DOPUSMSG_AGENT_FUNC, &af)) { put("no answer\n"); return; }

    put(af.started ? "queued seq " : "NOT queued: ");
    if (af.started) { putn((long)af.seq); put(": "); }
    put(af.func); put("\n");
    if (af.started && ha_w()) wait_seq(port, af.seq, 30000);
}

/* ======================================================================
 * PORT (12/11/26): bus v2 - attesa di un comando in coda
 * ====================================================================== */
static int wait_seq(struct MsgPort *port, ULONG seq, long maxms)
{
    static struct AgentStatus st;
    long atteso = 0;

    if (maxms <= 0) maxms = 30000;
    for (;;) {
        st.busy = 1; st.seq_done = 0; st.queued = 0;
        if (ask(port, DOPUSMSG_AGENT_STATUS, &st) &&
            (LONG)(st.seq_done - seq) >= 0 && st.busy == 0) {
            put("done seq "); putn((long)seq); put(" after "); putn(atteso); put(" ms\n");
            return 1;
        }
        if (atteso >= maxms) {
            put("timeout: seq "); putn((long)seq); put(" not finished after "); putn(atteso);
            put(" ms (queued "); putn(st.queued); put(")\n");
            return 0;
        }
        Delay(5);
        atteso += 100;
    }
}

static void do_cd(struct MsgPort *port, int win, const char *path, int w)
{
    static struct AgentCd ac;
    int i = 0;

    ac.win = win;
    while (path && path[i] && i < (int)sizeof(ac.path) - 1) { ac.path[i] = path[i]; ++i; }
    ac.path[i] = 0;
    ac.seq = 0;
    if (!ask(port, DOPUSMSG_AGENT_CD, &ac)) { put("no answer\n"); return; }
    if (!ac.seq) { put("refused (queue full, bus off or bad panel)\n"); return; }
    put("queued seq "); putn((long)ac.seq); put("\n");
    if (w) wait_seq(port, ac.seq, 30000);
}

static void do_active(struct MsgPort *port, int win, int w)
{
    static struct AgentActive aa;

    aa.win = win;
    aa.seq = 0;
    if (!ask(port, DOPUSMSG_AGENT_ACTIVE, &aa)) { put("no answer\n"); return; }
    if (!aa.seq) { put("refused (queue full, bus off or bad panel)\n"); return; }
    put("queued seq "); putn((long)aa.seq); put("\n");
    if (w) wait_seq(port, aa.seq, 30000);
}

/* ======================================================================
 * PORT (12/11/26): finestre e pulsanti di Intuition
 * ====================================================================== */
#define MAXW 48
#define MAXG 64

struct winfo {
    struct Window *w;
    struct Screen *scr;
    char  title[80], screen[40];
    WORD  x, y, wd, ht;
    int   active;
};

struct ginfo {
    WORD  x, y, wd, ht;     /* coordinate sullo SCHERMO */
    UWORD id;
    int   selected, disabled, toggle;
    char  text[40];
};

static char lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }

/* contiene `ago` ignorando maiuscole/minuscole */
static int contiene(const char *pagliaio, const char *ago)
{
    int i, j;

    if (!pagliaio || !ago) return 0;
    for (i = 0; pagliaio[i]; i++) {
        for (j = 0; ago[j] && pagliaio[i + j] && lower(pagliaio[i + j]) == lower(ago[j]); j++) ;
        if (!ago[j]) return 1;
    }
    return !ago[0];
}

static void copia(char *d, const char *s, int max)
{
    int i = 0;
    while (s && s[i] && i < max - 1) { d[i] = s[i]; ++i; }
    d[i] = 0;
}

/* tutte le finestre, sotto LockIBase; si stampa dopo */
static int raccogli_finestre(struct winfo *out, int max)
{
    struct Screen *scr;
    struct Window *w;
    ULONG lock;
    int n = 0;

    lock = LockIBase(0);
    for (scr = IntuitionBase->FirstScreen; scr && n < max; scr = scr->NextScreen) {
        for (w = scr->FirstWindow; w && n < max; w = w->NextWindow) {
            out[n].w = w;
            out[n].scr = scr;
            copia(out[n].title, (char *)w->Title, sizeof(out[n].title));
            copia(out[n].screen, (char *)scr->Title, sizeof(out[n].screen));
            out[n].x = w->LeftEdge; out[n].y = w->TopEdge;
            out[n].wd = w->Width;   out[n].ht = w->Height;
            out[n].active = (w == IntuitionBase->ActiveWindow);
            n++;
        }
    }
    UnlockIBase(lock);
    return n;
}

static void do_windows(void)
{
    static struct winfo wi[MAXW];
    int n = raccogli_finestre(wi, MAXW), i;

    for (i = 0; i < n; i++) {
        put(wi[i].active ? "* " : "  ");
        put("\""); put(wi[i].title); put("\" ");
        putn(wi[i].x); put(","); putn(wi[i].y); put(" ");
        putn(wi[i].wd); put("x"); putn(wi[i].ht);
        put("  screen \""); put(wi[i].screen); put("\"\n");
    }
    put("-- windows: "); putn(n); put("\n");
}

/* trova una finestra per titolo (parte del titolo) e ne copia i pulsanti
   NON di sistema, in coordinate dello schermo. Ritorna il numero di pulsanti,
   -1 se la finestra non c'e'. */
static int raccogli_gadget(const char *titolo, struct ginfo *g, int max,
                           struct winfo *wout)
{
    struct Screen *scr;
    struct Window *w, *trovata = NULL;
    struct Gadget *gad;
    ULONG lock;
    int n = 0;

    lock = LockIBase(0);
    for (scr = IntuitionBase->FirstScreen; scr && !trovata; scr = scr->NextScreen)
        for (w = scr->FirstWindow; w; w = w->NextWindow)
            if (w->Title && contiene((char *)w->Title, titolo)) { trovata = w; break; }
    if (!trovata) { UnlockIBase(lock); return -1; }

    if (wout) {
        wout->w = trovata; wout->scr = trovata->WScreen;
        copia(wout->title, (char *)trovata->Title, sizeof(wout->title));
        wout->x = trovata->LeftEdge; wout->y = trovata->TopEdge;
        wout->wd = trovata->Width;   wout->ht = trovata->Height;
    }
    for (gad = trovata->FirstGadget; gad && n < max; gad = gad->NextGadget) {
        WORD x = gad->LeftEdge, y = gad->TopEdge, wd = gad->Width, ht = gad->Height;

        if (gad->GadgetType & GTYP_SYSGADGET) continue;
        if (gad->Flags & GFLG_RELRIGHT)  x  = (WORD)(trovata->Width  + gad->LeftEdge - 1);
        if (gad->Flags & GFLG_RELBOTTOM) y  = (WORD)(trovata->Height + gad->TopEdge - 1);
        if (gad->Flags & GFLG_RELWIDTH)  wd = (WORD)(trovata->Width  + gad->Width);
        if (gad->Flags & GFLG_RELHEIGHT) ht = (WORD)(trovata->Height + gad->Height);
        g[n].x = (WORD)(trovata->LeftEdge + x);
        g[n].y = (WORD)(trovata->TopEdge + y);
        g[n].wd = wd; g[n].ht = ht;
        g[n].id = gad->GadgetID;
        g[n].selected = (gad->Flags & GFLG_SELECTED) ? 1 : 0;
        g[n].disabled = (gad->Flags & GFLG_DISABLED) ? 1 : 0;
        g[n].toggle = (gad->Activation & GACT_TOGGLESELECT) ? 1 : 0;
        g[n].text[0] = 0;
        if (gad->GadgetText && gad->GadgetText->IText)
            copia(g[n].text, (char *)gad->GadgetText->IText, sizeof(g[n].text));
        n++;
    }
    UnlockIBase(lock);
    return n;
}

static void do_gadgets(const char *titolo)
{
    static struct ginfo g[MAXG];
    static struct winfo wi;
    int n = raccogli_gadget(titolo, g, MAXG, &wi), i;

    if (n < 0) { put("window not found: "); put(titolo); put("\n"); return; }
    put("window \""); put(wi.title); put("\" ");
    putn(wi.x); put(","); putn(wi.y); put(" "); putn(wi.wd); put("x"); putn(wi.ht); put("\n");
    for (i = 0; i < n; i++) {
        putn(i); put(": id "); putn(g[i].id);
        put("  center "); putn(g[i].x + g[i].wd / 2); put(","); putn(g[i].y + g[i].ht / 2);
        put("  box "); putn(g[i].x); put(","); putn(g[i].y); put(" ");
        putn(g[i].wd); put("x"); putn(g[i].ht);
        if (g[i].toggle)   put(g[i].selected ? "  [x]" : "  [ ]");
        if (g[i].disabled) put("  disabled");
        if (g[i].text[0]) { put("  \""); put(g[i].text); put("\""); }
        put("\n");
    }
    put("-- gadgets: "); putn(n); put("\n");
}

/* ------------------------------------------------- input.device */
static struct MsgPort *in_port = NULL;
static struct IOStdReq *in_req = NULL;

static int input_apri(void)
{
    if (in_req) return 1;
    if (!(in_port = CreateMsgPort())) return 0;
    if (!(in_req = (struct IOStdReq *)CreateIORequest(in_port, sizeof(struct IOStdReq)))) {
        DeleteMsgPort(in_port); in_port = NULL; return 0;
    }
    if (OpenDevice((CONST_STRPTR)"input.device", 0, (struct IORequest *)in_req, 0)) {
        DeleteIORequest((struct IORequest *)in_req); in_req = NULL;
        DeleteMsgPort(in_port); in_port = NULL; return 0;
    }
    return 1;
}

static void input_chiudi(void)
{
    if (!in_req) return;
    CloseDevice((struct IORequest *)in_req);
    DeleteIORequest((struct IORequest *)in_req); in_req = NULL;
    DeleteMsgPort(in_port); in_port = NULL;
}

static void evento(struct InputEvent *ie)
{
    ie->ie_NextEvent = NULL;
    in_req->io_Command = IND_WRITEEVENT;
    in_req->io_Data    = (APTR)ie;
    in_req->io_Length  = sizeof(struct InputEvent);
    in_req->io_Flags   = 0;
    DoIO((struct IORequest *)in_req);
}

/* clic sinistro nel punto (x,y) dello schermo `scr` */
static void clicca(struct Screen *scr, WORD x, WORD y)
{
    static struct InputEvent ie;
    static struct IEPointerPixel pp;

    memset(&ie, 0, sizeof(ie));
    pp.iepp_Screen = scr;
    pp.iepp_Position.X = x;
    pp.iepp_Position.Y = y;
    ie.ie_Class = IECLASS_NEWPOINTERPOS;
    ie.ie_SubClass = IESUBCLASS_PIXEL;
    ie.ie_EventAddress = (APTR)&pp;
    evento(&ie);
    Delay(2);

    memset(&ie, 0, sizeof(ie));
    ie.ie_Class = IECLASS_RAWMOUSE;
    ie.ie_Code = IECODE_LBUTTON;
    ie.ie_Qualifier = IEQUALIFIER_RELATIVEMOUSE;
    evento(&ie);
    Delay(2);
    ie.ie_Code = IECODE_LBUTTON | IECODE_UP_PREFIX;
    evento(&ie);
}

static void do_click(const char *titolo, int idx)
{
    static struct ginfo g[MAXG];
    static struct winfo wi;
    int n = raccogli_gadget(titolo, g, MAXG, &wi);

    if (n < 0) { put("window not found: "); put(titolo); put("\n"); return; }
    if (idx < 0 || idx >= n) { put("no gadget "); putn(idx); put(" (gadgets: "); putn(n); put(")\n"); return; }
    if (g[idx].disabled) { put("gadget "); putn(idx); put(" is disabled\n"); return; }
    /* PORT 1.1: se amigentd 1.5 dice che un menu o un popup tiene Intuition,
       un clic adesso andrebbe nel posto sbagliato: si aspetta fino a 2 s */
    if (!amigent_aspetta_libero(20)) { put("intuition busy (menu or popup open)\n"); return; }
    if (!input_apri()) { put("input.device not available\n"); return; }
    clicca(wi.scr, (WORD)(g[idx].x + g[idx].wd / 2), (WORD)(g[idx].y + g[idx].ht / 2));
    input_chiudi();
    put("clicked "); putn(idx); put(" in \""); put(wi.title); put("\"\n");
}

/* un tasto nella finestra: la si attiva, poi tasto premuto e rilasciato */
static void do_key(const char *titolo, const char *tasto)
{
    static struct winfo wi;
    static struct InputEvent ie;
    static struct ginfo g[1];
    UWORD code = 0xFFFF, qual = 0;

    if (raccogli_gadget(titolo, g, 0, &wi) < 0) { put("window not found: "); put(titolo); put("\n"); return; }

    if (!strcmp(tasto, "esc"))         code = 0x45;
    else if (!strcmp(tasto, "return")) code = 0x44;
    else if (!strcmp(tasto, "tab"))    code = 0x42;
    else if (!strcmp(tasto, "del"))    code = 0x46;
    else if (!strcmp(tasto, "space"))  code = 0x40;
    else if (tasto[0] && !tasto[1] && KeymapBase) {
        UBYTE buf[4];

        /* dal carattere al tasto fisico con la keymap dell'utente */
        if (MapANSI((STRPTR)tasto, 1, (STRPTR)buf, 2, NULL) == 1) {
            code = buf[0];
            qual = buf[1];
        }
    }
    if (code == 0xFFFF) { put("unknown key: "); put(tasto); put("\n"); return; }
    if (!amigent_aspetta_libero(20)) { put("intuition busy (menu or popup open)\n"); return; }   /* PORT 1.1 */
    if (!input_apri()) { put("input.device not available\n"); return; }

    ActivateWindow(wi.w);
    Delay(5);
    memset(&ie, 0, sizeof(ie));
    ie.ie_Class = IECLASS_RAWKEY;
    ie.ie_Code = code;
    ie.ie_Qualifier = qual;
    evento(&ie);
    Delay(1);
    ie.ie_Code = code | IECODE_UP_PREFIX;
    evento(&ie);
    input_chiudi();
    put("key \""); put(tasto); put("\" to \""); put(wi.title); put("\"\n");
}

static void do_waitwin(const char *titolo, long maxms, int sparire)
{
    static struct winfo wi;
    static struct ginfo g[1];
    long atteso = 0;

    if (maxms <= 0) maxms = 10000;
    for (;;) {
        int c = (raccogli_gadget(titolo, g, 0, &wi) >= 0);

        if (c != sparire) {
            put(sparire ? "gone after " : "found \"");
            if (!sparire) { put(wi.title); put("\" after "); }
            putn(atteso); put(" ms\n");
            return;
        }
        if (atteso >= maxms) { put("timeout after "); putn(atteso); put(" ms\n"); return; }
        Delay(5);
        atteso += 100;
    }
}

/* ---------------------------------------------- PORT 1.1.5 (26/12/26)
 * panels | panel <nome> [azione ...]: li serve il modulo DOpus_Tasti, alla sua
 * porta. Se non gira lo fa partire DOpus ("ButtonPanel *"). */
static int do_panel(struct MsgPort *port)
{
    static struct TastiAgente ta;
    static struct AgentFunc af;
    static char pn[32], out[32768];
    struct MsgPort *reply, *p = NULL;
    int i, g;

    strcpy(pn, TASTI_PORTA);
    i = strlen(pn);
    pn[i] = (char)(g_portname[strlen(g_portname) - 1] - 1);     /* DOPUS.1 -> DOpus_Tasti.0 */
    pn[i + 1] = 0;
    if (!(reply = CreateMsgPort())) { put("out of memory\n"); return 20; }
    ta.m.mn_Node.ln_Type = NT_MESSAGE;
    ta.m.mn_ReplyPort = reply;
    ta.m.mn_Length = sizeof(ta);
    ta.magia = TASTI_MAGIA;
    ta.cmd = TASTI_AGENTE;
    for (i = 0; i < nargs && i < 8; i++) ta.arg[i] = args[i];
    ta.n = i;
    ta.out = out; ta.max = sizeof(out);
    for (g = 0; g < 80 && !p; g++) {
        Forbid();
        if ((p = FindPort((CONST_STRPTR)pn))) PutMsg(p, &ta.m);
        Permit();
        if (p) break;
        if (!g) {
            strcpy(af.func, "*ButtonPanel *");
            af.started = 0;
            if (!ask(port, DOPUSMSG_AGENT_FUNC, &af) || !af.started) {
                put("error: panels are not running and DOpus did not start them (agent bus off?)\n");
                break;
            }
        }
        Delay(5);
    }
    if (p) {
        /* senza limite: puo' esserci una domanda per l'utente */
        WaitPort(reply);
        GetMsg(reply);
        put(out);
    }
    else if (g == 80) put("error: the panel module does not answer\n");
    DeleteMsgPort(reply);
    return (!p || !strncmp(out, "error", 5)) ? 5 : 0;
}

static int ha_w(void)
{
    int i;
    for (i = 1; i < nargs; i++) if (args[i] && !strcmp(args[i], "-w")) return 1;
    return 0;
}

/* ---------------------------------------------- PORT 1.1 (26/11/26)
 * Comandi che lavorano SOLO con DOS, senza DOpus e senza requester:
 *   inuse <percorso>                 -> inuse=0|1 oppure error=<codice DOS>
 *   copy|move <src> <dst> [fail|over|skip]
 *        file singolo; se dst e' una cartella ci va dentro col suo nome.
 *        Esiste gia': fail (predefinito) -> error=203, over -> sostituisce,
 *        skip -> skipped=1. Copia: protezioni, commento e data. Move: Rename,
 *        fra volumi diversi copia + cancella. Risposta ok=1 o error=<codice>.
 *        I pannelli di DOpus non si aggiornano da soli: "func Rescan". */
static void put_err(LONG e) { put("error="); putn((long)e); put("\n"); }

static void do_inuse(const char *p)
{
    BPTR l = Lock((CONST_STRPTR)p, EXCLUSIVE_LOCK);
    LONG e;

    if (l) { UnLock(l); put("inuse=0\n"); return; }
    e = IoErr();
    if (e == ERROR_OBJECT_IN_USE) put("inuse=1\n");
    else put_err(e);
}

static LONG copia_file(const char *src, const char *dst, struct FileInfoBlock *fib)
{
    BPTR in, out;
    UBYTE *buf;
    LONG n, e = 0;

    if (!(buf = AllocVec(65536, MEMF_ANY))) return ERROR_NO_FREE_STORE;
    if (!(in = Open((CONST_STRPTR)src, MODE_OLDFILE))) { e = IoErr(); FreeVec(buf); return e; }
    if (!(out = Open((CONST_STRPTR)dst, MODE_NEWFILE))) { e = IoErr(); Close(in); FreeVec(buf); return e; }
    while ((n = Read(in, buf, 65536)) > 0)
        if (Write(out, buf, n) != n) { e = IoErr(); break; }
    if (n < 0) e = IoErr();
    Close(out); Close(in); FreeVec(buf);
    if (e) { DeleteFile((CONST_STRPTR)dst); return e; }
    SetProtection((CONST_STRPTR)dst, fib->fib_Protection & ~FIBF_ARCHIVE);
    if (fib->fib_Comment[0]) SetComment((CONST_STRPTR)dst, (CONST_STRPTR)fib->fib_Comment);
    SetFileDate((CONST_STRPTR)dst, &fib->fib_Date);
    return 0;
}

static void do_copymove(int sposta, const char *src, const char *dst0, const char *modo)
{
    static struct FileInfoBlock fib, fd;
    char dst[512];
    BPTR l;
    LONG e;
    int esiste = 0;

    if (!(l = Lock((CONST_STRPTR)src, ACCESS_READ))) { put_err(IoErr()); return; }
    Examine(l, &fib); UnLock(l);
    if (fib.fib_DirEntryType > 0) { put_err(ERROR_OBJECT_WRONG_TYPE); return; }   /* solo file */

    strncpy(dst, dst0, sizeof(dst) - 1); dst[sizeof(dst) - 1] = 0;
    if ((l = Lock((CONST_STRPTR)dst, ACCESS_READ))) {
        Examine(l, &fd); UnLock(l);
        if (fd.fib_DirEntryType > 0) {                       /* cartella: ci va dentro */
            AddPart((STRPTR)dst, FilePart((CONST_STRPTR)src), sizeof(dst));
            if ((l = Lock((CONST_STRPTR)dst, ACCESS_READ))) { UnLock(l); esiste = 1; }
        }
        else esiste = 1;
    }
    if (esiste) {
        if (modo && !strcmp(modo, "skip")) { put("skipped=1\n"); return; }
        if (!modo || strcmp(modo, "over")) { put_err(ERROR_OBJECT_EXISTS); return; }
    }

    if (sposta) {
        if (esiste) DeleteFile((CONST_STRPTR)dst);
        if (Rename((CONST_STRPTR)src, (CONST_STRPTR)dst)) { put("ok=1\n"); return; }
        if ((e = IoErr()) != ERROR_RENAME_ACROSS_DEVICES) { put_err(e); return; }
    }
    if ((e = copia_file(src, dst, &fib))) { put_err(e); return; }
    if (sposta && !DeleteFile((CONST_STRPTR)src)) { put("ok=1\nwarning=source not deleted\nerror="); putn(IoErr()); put("\n"); return; }
    put("ok=1\n");
}

int main(void)
{
    struct MsgPort *port;
    static char trovata[8];
    char *portname = NULL;         /* PORT 1.1.2: NULL = la cerca da solo */
    char *cmd;
    int win = -1, onlysel = 0;

    read_args();

    if (nargs >= 2 && args[0] && args[0][0] == '-' && args[0][1] == 'p') {
        int i;

        if (args[1] && args[1][0]) portname = args[1];
        for (i = 0; i + 2 < nargs; i++) args[i] = args[i + 2];
        nargs -= 2;
    }

    if (nargs < 1 || !args[0]) {
        put("usage: DOpusCmd [-p PORT] status | list [0|1] [sel] | select <0|1> <name|*> [off] |\n"
            "     func <function> [-w] | cd <0|1> <path> [-w] | active <0|1> [-w] |\n"
            "     waitidle [ms] | closeviewers | windows | gadgets <title> |\n"
            "     click <title> <n> | key <title> <key> | waitwin <title> [ms] [gone] |\n"
            "     panels | panel <name> [buttons | press | add | set | move | color | clear |\n"
            "     new | open | close | iconify | rename | option | delete] |\n"
            "     amigent | inuse <path> | copy|move <src> <dst> [fail|over|skip] | help\n");
        return(10);
    }

    cmd = args[0];

    /* PORT 1.1 (26/11/26): comandi solo DOS, non serve DOpus */
    if (strcmp(cmd, "inuse") == 0 && nargs > 1) { do_inuse(args[1]); return(0); }
    if ((strcmp(cmd, "copy") == 0 || strcmp(cmd, "move") == 0) && nargs > 2) {
        do_copymove(cmd[0] == 'm', args[1], args[2], (nargs > 3) ? args[3] : NULL);
        return(0);
    }
    if (strcmp(cmd, "help") == 0 || strcmp(cmd, "caps") == 0) {
        put("DOpusCmd 1.3 bus=2\ncommands=status list select func cd active waitidle closeviewers "
            "windows gadgets click key waitwin amigent inuse copy move panels panel help\n");
        return(0);
    }

    /* PORT (12/11/26): comandi che guardano Intuition e non DOpus */
    if (!(IntuitionBase = (struct IntuitionBase *)OpenLibrary((CONST_STRPTR)"intuition.library", 39))) {
        put("intuition.library 39 needed\n");
        return(20);
    }
    KeymapBase = OpenLibrary((CONST_STRPTR)"keymap.library", 37);
    {
        int fatto = 1;

        if (strcmp(cmd, "windows") == 0) do_windows();
        else if (strcmp(cmd, "gadgets") == 0 && nargs > 1) do_gadgets(args[1]);
        else if (strcmp(cmd, "click") == 0 && nargs > 2) do_click(args[1], atol(args[2]));
        else if (strcmp(cmd, "key") == 0 && nargs > 2) do_key(args[1], args[2]);
        else if (strcmp(cmd, "amigent") == 0) {
            /* PORT 1.1: stato di amigentd, chiave=valore come gli altri */
            char v[24], ind[48];
            int n;
            if (!amigent_presente()) put("amigent=0\n");
            else {
                amigent_versione(v, sizeof(v));
                n = amigent_agenti(ind, sizeof(ind));
                put("amigent=1\nversion="); put(v);
                put("\nagents="); putn(n);
                if (n) { put("\nagent="); put(ind); }
                put("\nbusy="); putn(amigent_occupato()); put("\n");
            }
        }
        else if (strcmp(cmd, "waitwin") == 0 && nargs > 1)
            do_waitwin(args[1], (nargs > 2) ? atol(args[2]) : 0,
                       (nargs > 3 && args[3] && !strcmp(args[3], "gone")) ||
                       (nargs > 2 && args[2] && !strcmp(args[2], "gone")));
        else fatto = 0;
        if (fatto) {
            if (KeymapBase) CloseLibrary(KeymapBase);
            CloseLibrary((struct Library *)IntuitionBase);
            return(0);
        }
    }

    if (nargs > 1 && args[1] && args[1][0]) {
        if (args[1][0] == '0' && args[1][1] == 0) win = 0;
        else if (args[1][0] == '1' && args[1][1] == 0) win = 1;
        else if (strcmp(args[1], "sel") == 0) onlysel = 1;
    }
    if (nargs > 2 && args[2] && strcmp(args[2], "sel") == 0) onlysel = 1;

    if (!portname) {
        int r = bus_trova_porta(trovata);

        if (r != 1) {
            put((r < 0) ? "a DOPUS port is there, but it is not DOpus4 Vampire 1.1.2 or newer (DOpus 5?): use -p PORT\n"
                        : "DOpus4 Vampire is not running\n");
            return(10);
        }
        portname = trovata;
    }
    g_portname = portname;
    if (!(port = FindPort((CONST_STRPTR)portname))) {
        put("port not found: "); put(portname); put("\n");
        return(10);
    }

    if (strcmp(cmd, "panels") == 0 || (strcmp(cmd, "panel") == 0 && nargs > 1)) return(do_panel(port));

    if (win < 0) {
        static struct AgentStatus st;

        win = 0;
        if (ask(port, DOPUSMSG_AGENT_STATUS, &st)) {
            if (st.active_window >= 0 && st.active_window <= 1) win = st.active_window;
        }
    }

    if (strcmp(cmd, "status") == 0) {
        do_status(port);
        return(0);
    }
    if (strcmp(cmd, "list") == 0) {
        do_list(port, win, onlysel);
        return(0);
    }
    if (strcmp(cmd, "select") == 0) {
        int w = 0;

        if (nargs > 1 && args[1] && args[1][0] == '1') w = 1;
        do_select(port, w, (nargs > 2) ? args[2] : (char *)"*",
                  (nargs > 3 && args[3] && strcmp(args[3], "off") == 0));
        return(0);
    }
    if (strcmp(cmd, "waitidle") == 0) {
        long ms = 0;

        if (nargs > 1 && args[1] && args[1][0]) ms = atol(args[1]);
        do_waitidle(port, ms);
        return(0);
    }
    if (strcmp(cmd, "closeviewers") == 0) {
        do_closeviewers(port);
        return(0);
    }
    if (strcmp(cmd, "cd") == 0) {
        if (nargs < 3 || !args[2]) { put("usage: cd <0|1> <path> [-w]\n"); return(10); }
        do_cd(port, (args[1][0] == '1') ? 1 : 0, args[2], ha_w());
        return(0);
    }
    if (strcmp(cmd, "active") == 0) {
        if (nargs < 2) { put("usage: active <0|1> [-w]\n"); return(10); }
        do_active(port, (args[1][0] == '1') ? 1 : 0, ha_w());
        return(0);
    }
    if (strcmp(cmd, "func") == 0) {
        if (nargs < 2 || !args[1]) { put("a function is needed, e.g. \"*Read\"\n"); return(10); }
        do_func(port, args[1]);
        return(0);
    }

    put("unknown command: "); put(cmd); put("\n");
    put("usage: DOpusCmd [-p PORT] status | list [0|1] [sel] | select <0|1> <name|*> [off] |\n"
        "     func <function> [-w] | cd <0|1> <path> [-w] | active <0|1> [-w] |\n"
        "     waitidle [ms] | closeviewers | windows | gadgets <title> |\n"
        "     click <title> <n> | key <title> <key> | waitwin <title> [ms] [gone]\n");
    return(10);
}
