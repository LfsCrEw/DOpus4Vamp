/*
 * appunti.c - PORT 1.1 (26/11/26): copia/incolla nei campi di testo.
 *
 * Gancio di modifica (StringExtend.EditHook) per i gadget stringa di
 * DirectoryOpus e ConfigOpus. Tasti (con Amiga destro o sinistro):
 *   C = copia tutto il campo negli appunti (clipboard.device, unita' 0)
 *   X = taglia (copia e svuota)
 *   V = incolla SOSTITUENDO tutto il campo
 * Sul 3.x i campi di Intuition non hanno selezione: C e X lavorano sul
 * campo intero. Il gancio gira nel task di input.device, che NON e' un
 * processo: clipboard.device scrive in CLIPS: con DOS nel task di chi
 * chiama -> due allarmi gialli e SAD (provato 26/11/26). Per questo gli
 * appunti li legge/scrive il processo "DOpus_appunti"; il gancio gli
 * manda un messaggio e aspetta (solo exec).
 * Testi negli appunti: FORM FTXT con un chunk CHRS (standard IFF).
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/io.h>
#include <devices/clipboard.h>
#include <devices/inputevent.h>
#include <intuition/intuition.h>
#include <intuition/sghooks.h>
#include <utility/hooks.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <dos/dostags.h>
#include <string.h>

#define RK_X 0x32
#define RK_C 0x33
#define RK_V 0x34
#define MAXCLIP 1024

extern ULONG HookEntry();          /* amiga.lib: argomenti dai registri allo stack */

static UBYTE clip_buf[MAXCLIP + 32];

/* PORT 1.1.1 (30/11/26): i due campi del percorso di DOpus, impostati da
   DirectoryOpus (main.c). In ConfigOpus restano NULL: Esc non cambia nulla. */
struct StringInfo *appunti_campi_esc[2] = { NULL, NULL };

static struct IOClipReq *clip_apri(struct MsgPort **pp)
{
    struct MsgPort *p;
    struct IOClipReq *io;

    if (!(p = CreateMsgPort())) return NULL;
    if (!(io = (struct IOClipReq *)CreateIORequest(p, sizeof(struct IOClipReq)))) {
        DeleteMsgPort(p); return NULL;
    }
    if (OpenDevice((CONST_STRPTR)"clipboard.device", 0, (struct IORequest *)io, 0)) {
        DeleteIORequest((struct IORequest *)io); DeleteMsgPort(p); return NULL;
    }
    *pp = p;
    return io;
}

static void clip_chiudi(struct IOClipReq *io, struct MsgPort *p)
{
    CloseDevice((struct IORequest *)io);
    DeleteIORequest((struct IORequest *)io);
    DeleteMsgPort(p);
}

static void metti_l(UBYTE *d, ULONG v)
{
    d[0] = (UBYTE)(v >> 24); d[1] = (UBYTE)(v >> 16); d[2] = (UBYTE)(v >> 8); d[3] = (UBYTE)v;
}

static ULONG leggi_l(const UBYTE *d)
{
    return ((ULONG)d[0] << 24) | ((ULONG)d[1] << 16) | ((ULONG)d[2] << 8) | d[3];
}

static void appunti_scrivi(const UBYTE *s, ULONG n)
{
    struct MsgPort *p;
    struct IOClipReq *io;
    ULONG pari = (n + 1) & ~1UL, tot = 12 + 8 + pari;

    if (n > MAXCLIP || !(io = clip_apri(&p))) return;
    memcpy(clip_buf, "FORM", 4);  metti_l(clip_buf + 4, tot - 8);
    memcpy(clip_buf + 8, "FTXT", 4);
    memcpy(clip_buf + 12, "CHRS", 4); metti_l(clip_buf + 16, n);
    memcpy(clip_buf + 20, s, n);
    if (pari != n) clip_buf[20 + n] = 0;

    io->io_Offset = 0; io->io_Error = 0; io->io_ClipID = 0;
    io->io_Command = CMD_WRITE; io->io_Data = (STRPTR)clip_buf; io->io_Length = tot;
    DoIO((struct IORequest *)io);
    io->io_Command = CMD_UPDATE;
    DoIO((struct IORequest *)io);
    clip_chiudi(io, p);
}

/* legge il primo CHRS degli appunti; ritorna i byte copiati in d */
static ULONG appunti_leggi(UBYTE *d, ULONG max)
{
    struct MsgPort *p;
    struct IOClipReq *io;
    ULONG letti, i, n = 0;

    if (!(io = clip_apri(&p))) return 0;
    io->io_Offset = 0; io->io_Error = 0; io->io_ClipID = 0;
    io->io_Command = CMD_READ; io->io_Data = (STRPTR)clip_buf; io->io_Length = sizeof(clip_buf);
    DoIO((struct IORequest *)io);
    letti = io->io_Actual;
    /* leggere fino in fondo chiude la lettura per clipboard.device */
    while (io->io_Actual) {
        static UBYTE scarto[64];
        io->io_Command = CMD_READ; io->io_Data = (STRPTR)scarto; io->io_Length = sizeof(scarto);
        if (DoIO((struct IORequest *)io)) break;
    }
    clip_chiudi(io, p);

    if (letti < 20 || memcmp(clip_buf, "FORM", 4) || memcmp(clip_buf + 8, "FTXT", 4)) return 0;
    for (i = 12; i + 8 <= letti; ) {
        ULONG len = leggi_l(clip_buf + i + 4);
        if (!memcmp(clip_buf + i, "CHRS", 4)) {
            n = len;
            if (n > letti - i - 8) n = letti - i - 8;
            if (n > max) n = max;
            memcpy(d, clip_buf + i + 8, n);
            break;
        }
        i += 8 + ((len + 1) & ~1UL);
    }
    /* niente a capo o caratteri di controllo dentro un campo di una riga.
       27/11/26: dalla Shell la selezione spesso comincia con un a capo o
       spazi (prima si incollava il niente): si saltano quelli in testa, si
       tiene la prima riga e si tolgono gli spazi in coda. */
    {
        ULONG a = 0, b;
        while (a < n && d[a] <= 32) a++;
        for (b = a; b < n && d[b] >= 32; b++) ;
        while (b > a && d[b - 1] == ' ') b--;
        if (a) memmove(d, d + a, b - a);
        n = b - a;
    }
    return n;
}

/* ---------------------------------------------- processo DOpus_appunti */
struct AppMsg { struct Message m; LONG cmd; UBYTE *dati; ULONG n; };   /* cmd 0 fine, 1 scrivi, 2 leggi */

static struct MsgPort *app_porta = NULL;
static struct Task *app_padre = NULL;

static void app_processo(void)
{
    struct MsgPort *p = CreateMsgPort();
    struct AppMsg *m;
    int fine = 0;

    app_porta = p;
    Signal(app_padre, SIGBREAKF_CTRL_F);
    if (!p) return;
    while (!fine) {
        WaitPort(p);
        while ((m = (struct AppMsg *)GetMsg(p))) {
            if (m->cmd == 1) appunti_scrivi(m->dati, m->n);
            else if (m->cmd == 2) m->n = appunti_leggi(m->dati, m->n);
            else fine = 1;
            if (fine) { Forbid(); app_porta = NULL; DeleteMsgPort(p); ReplyMsg(&m->m); return; }
            ReplyMsg(&m->m);
        }
    }
}

static void app_avvia(void)
{
    if (app_porta) return;
    app_padre = FindTask(NULL);
    SetSignal(0, SIGBREAKF_CTRL_F);
    if (CreateNewProcTags(NP_Entry, (ULONG)app_processo, NP_Name, (ULONG)"DOpus_appunti",
                          NP_StackSize, 8192, NP_Priority, 1,
                          NP_WindowPtr, (ULONG)-1,   /* 1.1.2: non ereditare la finestra, si puo' chiudere */
                          TAG_DONE))
        Wait(SIGBREAKF_CTRL_F);
}

/* manda un comando e aspetta (si puo' chiamare da input.device: solo exec) */
static ULONG app_chiedi(LONG cmd, UBYTE *dati, ULONG n)
{
    struct MsgPort *r;
    struct AppMsg m;

    if (!app_porta || !(r = CreateMsgPort())) return 0;
    memset(&m, 0, sizeof(m));
    m.m.mn_ReplyPort = r; m.m.mn_Length = sizeof(m);
    m.cmd = cmd; m.dati = dati; m.n = n;
    PutMsg(app_porta, &m.m);
    WaitPort(r); GetMsg(r);
    DeleteMsgPort(r);
    return m.n;
}

void appunti_ferma(void)
{
    if (app_porta) app_chiedi(0, NULL, 0);
}

/* 27/11/26: diagnostica sul cavo seriale, accesa da ENV:DOpusTraceDove con la
   S (come la traccia), letta in appunti_hook_campi() dal programma: nel
   gancio (input.device) niente DOS. Spenta = costa un confronto. */
static int app_debug = 0;

static void RawPutChar(char c)   /* exec LVO -516, come port/trace.c */
{
    register struct ExecBase *a6 __asm("a6") = SysBase;
    register LONG d0 __asm("d0") = (UBYTE)c;
    __asm volatile ("jsr -516(%%a6)" : "+r"(d0) : "r"(a6) : "d1", "a0", "a1", "cc", "memory");
}

static ULONG appunti_gancio(struct Hook *h, struct SGWork *sg, ULONG *cmd)
{
    struct InputEvent *ie;
    struct StringInfo *si;
    UWORD tasto;
    LONG vecchi, max, n, cur;
    static UBYTE orig[MAXCLIP + 1];        /* non sullo stack di input.device */

    (void)h;
    if (app_debug) {     /* cosa arriva al gancio (cavo seriale) */
        static const char hx[] = "0123456789ABCDEF";
        ULONG v[6]; int i, k;
        struct InputEvent *e = sg->IEvent;
        v[0] = *cmd; v[1] = sg->EditOp; v[2] = e ? e->ie_Class : 0xFF;
        v[3] = e ? e->ie_Code : 0xFFFF; v[4] = e ? e->ie_Qualifier : 0xFFFF; v[5] = sg->NumChars;
        RawPutChar('A'); RawPutChar('P'); RawPutChar(':');
        for (i = 0; i < 6; i++) { RawPutChar(' '); for (k = 12; k >= 0; k -= 4) RawPutChar(hx[(v[i] >> k) & 15]); }
        RawPutChar(' '); for (i = 0; i < sg->NumChars && i < 30; i++) RawPutChar(sg->WorkBuffer[i]);
        RawPutChar('\n');
    }
    if (*cmd != SGH_KEY) return 0;
    ie = sg->IEvent;
    if (!ie || ie->ie_Class != IECLASS_RAWKEY) return ~0UL;
    /* PORT 1.1.1 (30/11/26, idea di DOpus 4.20): Intuition si mangia Esc nei
       campi. Qui (solo campi del percorso, gli unici con questo gancio) Esc
       chiude il campo con codice 0x45 senza usare il testo; doidcmp.c poi
       rimette la cartella vera (cursore_path_esc). */
    if (ie->ie_Code == 0x45 &&
        sg->StringInfo && (sg->StringInfo == appunti_campi_esc[0] || sg->StringInfo == appunti_campi_esc[1])) {
        sg->Code = 0x45;
        sg->Actions = SGA_END;
        return ~0UL;
    }
    if (!(ie->ie_Qualifier & (IEQUALIFIER_RCOMMAND | IEQUALIFIER_LCOMMAND))) return ~0UL;
    tasto = ie->ie_Code;
    if (tasto != RK_C && tasto != RK_V && tasto != RK_X) return ~0UL;

    /* PORT 1.1 (26/11/26): quando il gancio viene chiamato Intuition ha GIA'
       inserito la lettera (op=EO_INSERTCHAR) e in DOpus PrevBuffer, Buffer e
       WorkBuffer mostrano lo stesso testo (letto col debug: "RAM:c"). Il
       testo vero si ricostruisce togliendo il carattere prima del cursore. */
    si = sg->StringInfo;
    max = si->MaxChars - 1;
    vecchi = sg->NumChars;
    if (vecchi > MAXCLIP) vecchi = MAXCLIP;
    memcpy(orig, sg->WorkBuffer, vecchi);
    if (sg->EditOp == EO_INSERTCHAR && sg->BufferPos > 0 && sg->BufferPos <= vecchi) {
        LONG p = sg->BufferPos - 1;
        memmove(orig + p, orig + p + 1, vecchi - p - 1);
        vecchi--;
        cur = p;
    }
    else cur = sg->BufferPos;
    orig[vecchi] = 0;
    if (cur > vecchi) cur = vecchi;

    if (tasto == RK_C || tasto == RK_X) {
        app_chiedi(1, orig, (ULONG)vecchi);
        if (tasto == RK_C) {
            memcpy(sg->WorkBuffer, orig, vecchi + 1);
            sg->NumChars = vecchi;
            sg->BufferPos = cur;
        }
        else {
            sg->WorkBuffer[0] = 0; sg->NumChars = 0; sg->BufferPos = 0;
        }
    }
    else {
        /* Amiga+V SOSTITUISCE tutto il campo (richiesta utente: niente
           selezione su 3.x, cosi' il campo resta pulito) */
        static UBYTE in[MAXCLIP];          /* non sullo stack di input.device */

        n = (LONG)app_chiedi(2, in, MAXCLIP);
        if (n > max) n = max;
        if (n <= 0) {                      /* appunti vuoti: campo com'era */
            memcpy(sg->WorkBuffer, orig, vecchi + 1);
            sg->NumChars = vecchi; sg->BufferPos = cur;
        }
        else {
            memcpy(sg->WorkBuffer, in, n);
            sg->WorkBuffer[n] = 0;
            sg->NumChars = n; sg->BufferPos = n;
        }
    }
    sg->EditOp = EO_BIGCHANGE;
    sg->Actions |= SGA_USE | SGA_REDISPLAY;
    sg->Actions &= ~(SGA_BEEP | SGA_END);
    return ~0UL;
}

static struct Hook appunti_hook = { {NULL, NULL}, (ULONG (*)())HookEntry, (ULONG (*)())appunti_gancio, NULL };

struct Hook *appunti_hook_campi(void)    /* chiamata dal programma, mai da input.device */
{
    char v[16];
    int i;

    app_debug = 0;
    if (GetVar((STRPTR)"DOpusTraceDove", (STRPTR)v, sizeof(v), 0) > 0)
        for (i = 0; v[i]; i++) if (v[i] == 'S' || v[i] == 's') app_debug = 1;
    app_avvia();
    return &appunti_hook;
}

/* PORT 1.1 (27/11/26): testo di qualunque lunghezza negli appunti (unita' 0),
   FORM FTXT + CHRS. Solo da un PROCESSO (visore, ConfigOpus): usa DOS-free
   clipboard.device direttamente, non il processo DOpus_appunti (limite 1 KB).
   Ritorna 1 se scritto. */
int appunti_scrivi_testo(const char *t, ULONG n)
{
    struct MsgPort *p;
    struct IOClipReq *io;
    UBYTE h[20];
    static UBYTE zero = 0;
    int ok;

    if (!t || !n) return 0;
    if (!(io = clip_apri(&p))) return 0;
    memcpy(h, "FORM", 4); metti_l(h + 4, 12 + n + (n & 1));
    memcpy(h + 8, "FTXT", 4);
    memcpy(h + 12, "CHRS", 4); metti_l(h + 16, n);
    io->io_Offset = 0; io->io_Error = 0; io->io_ClipID = 0;
    io->io_Command = CMD_WRITE; io->io_Data = (STRPTR)h; io->io_Length = 20;
    DoIO((struct IORequest *)io);
    io->io_Command = CMD_WRITE; io->io_Data = (STRPTR)t; io->io_Length = n;
    DoIO((struct IORequest *)io);
    if (n & 1) {
        io->io_Command = CMD_WRITE; io->io_Data = (STRPTR)&zero; io->io_Length = 1;
        DoIO((struct IORequest *)io);
    }
    ok = (io->io_Error == 0);
    io->io_Command = CMD_UPDATE; io->io_Length = 0;
    DoIO((struct IORequest *)io);
    clip_chiudi(io, p);
    return ok;
}
