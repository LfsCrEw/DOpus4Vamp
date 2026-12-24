/* trace.c - PORT ADDITION (non e' codice originale)
 *
 * Traccia unica, SPENTA di default. Vedi trace.h.
 *
 * Perche' cosi':
 *  - spenta: in un pacchetto installato non si scrive niente su disco;
 *  - accesa a comando (ENV:DOpusTrace): se un utente trova un difetto mette
 *    "2", riproduce, e manda il file .trace insieme al rapporto;
 *  - apre/scrive/chiude a ogni riga: un blocco di sistema non porta via il
 *    file (le scritture gia' fatte restano), ed e' leggibile da un altro
 *    processo mentre DOpus gira;
 *  - i file stanno in T: (RAM), non nella cartella di sviluppo.
 *
 * Solo Open/Seek/FWrite/Flush/Close di dos.library: nessuna libc, cosi'
 * funziona anche dentro la libreria condivisa.
 */
#include <exec/types.h>
#include <dos/dos.h>
#include <dos/datetime.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <exec/execbase.h>
#include <exec/ports.h>
#include <exec/semaphores.h>
#include "trace.h"

extern struct ExecBase *SysBase;

static int   level = 0;
static char  tname[40] = "";
static char  tfile[110] = "";

/* PORT 1.1 (25/11/26): DOVE scrivere, da ENV:DOpusTraceDove (lettere, anche
   insieme): F = file (default), S = cavo seriale (RawPutChar, letto sul Mac
   dal cavo FTDI anche se l'Amiga si pianta), G = scatola nera di Guardia
   (memoria che sopravvive al riavvio a caldo). Esempio: "FSG". */
static int   dove_file = 1, dove_ser = 0, dove_gua = 0;

/* ---------------------------------------------------------------- ambiente */

/* legge un intero da ENV: e, se non c'e', dal file ENVARC: (chi parte da
   Workbench puo' non ereditare le variabili del padre). */
static int env_int(const char *name, int dflt)
{
    char buf[16];
    LONG n;
    int  i, v = 0;

    n = GetVar((CONST_STRPTR)name, (STRPTR)buf, sizeof(buf)-1, 0);
    if (n < 0) {
        char path[48];
        BPTR f;
        int k = 0;

        i = 0;
        while ("ENVARC:"[i]) { path[k++] = "ENVARC:"[i]; i++; }
        i = 0;
        while (name[i] && k < 46) path[k++] = name[i++];
        path[k] = 0;

        n = 0;
        if ((f = Open((CONST_STRPTR)path, MODE_OLDFILE))) {
            n = Read(f, buf, sizeof(buf)-1);
            Close(f);
        }
        if (n < 0) n = 0;
    }
    buf[n] = 0;

    for (i = 0; i < n; i++) {
        if (buf[i] < '0' || buf[i] > '9') break;
        v = v*10 + (buf[i] - '0');
    }
    if (n == 0) return dflt;
    return v;
}

static void env_str(const char *name, char *dst, int max, const char *dflt)
{
    LONG n;
    int  i;

    n = GetVar((CONST_STRPTR)name, (STRPTR)dst, max-1, 0);
    if (n < 0) {
        char path[48];
        BPTR f;
        int k = 0;

        i = 0;
        while ("ENVARC:"[i]) { path[k++] = "ENVARC:"[i]; i++; }
        i = 0;
        while (name[i] && k < 46) path[k++] = name[i++];
        path[k] = 0;

        n = 0;
        if ((f = Open((CONST_STRPTR)path, MODE_OLDFILE))) {
            n = Read(f, dst, max-1);
            Close(f);
        }
        if (n < 0) n = 0;
    }
    dst[n] = 0;
    while (n > 0 && (dst[n-1] == '\n' || dst[n-1] == '\r' || dst[n-1] == ' '))
        dst[--n] = 0;

    if (n == 0) {
        i = 0;
        while (dflt[i] && i < max-1) { dst[i] = dflt[i]; i++; }
        dst[i] = 0;
    }
}

/* ---------------------------------------------------------------- scrittura */

static long slen(const char *s)
{
    long n = 0;

    while (s[n]) n++;
    return n;
}

/* PORT (13/11/26): la traccia non deve MAI far comparire "inserire il volume
   ...": se ENV:DOpusTracePath punta a un volume che non c'e' (configurazione
   copiata da un'altra macchina), il file semplicemente non si scrive. */
static BPTR apri_senza_requester(const char *nome, LONG modo)
{
    struct Process *me = (struct Process *)FindTask(NULL);
    APTR vecchio = me->pr_WindowPtr;
    BPTR f;

    me->pr_WindowPtr = (APTR)-1;
    f = Open((CONST_STRPTR)nome, modo);
    me->pr_WindowPtr = vecchio;
    return f;
}

/* ---- cavo seriale: RawPutChar di exec (LVO -516), come kprintf. Va diretto
   all'hardware seriale, senza serial.device: funziona anche a sistema
   fermo. Lento (aspetta ogni carattere): usarlo solo per i blocchi. */
static void ser_putc(char c)
{
    register struct ExecBase *a6 __asm("a6") = SysBase;
    register LONG d0 __asm("d0") = (UBYTE)c;
    __asm volatile ("jsr -516(%%a6)" : "+r"(d0) : "r"(a6) : "d1", "a0", "a1", "cc", "memory");
}

static void ser_write(const char *msg, long n)
{
    long i;
    for (i = 0; i < n; i++) {
        if (msg[i] == '\n') ser_putc('\r');
        ser_putc(msg[i]);
    }
}

/* ---- scatola nera di Guardia (stesso formato di Plumage/src/scatola.h:
   righe da 32 byte, 12 caratteri di testo). chi = 4 = DOpus; cosa = numero
   del pezzo di riga; a = numero di riga della traccia; b = lunghezza. */
#define SC_MAGIC  0x53434154UL
#define SC_NREC   32768
#define SC_DOPUS  4
struct ScRec { ULONG seq; APTR task; UBYTE chi, cosa; UWORD pad; ULONG a, b; char txt[12]; };
struct Scatola { ULONG magic; ULONG dim; volatile ULONG seq; ULONG fine_magic; struct ScRec r[SC_NREC]; };
struct ScPorta { struct MsgPort p; struct Scatola *s; };
static struct Scatola *sc_s;
static ULONG sc_tent, sc_riga;

static void gua_write(const char *msg, long n)
{
    struct Scatola *s;
    struct ScRec *r;
    ULONG i;
    long k, pezzo = 0;

    if (!(s = sc_s)) {
        struct MsgPort *p;
        if ((sc_tent++ & 255) != 0) return;     /* Guardia cercata ogni 256 righe */
        Forbid();
        p = FindPort((STRPTR)"Guardia.scatola");
        if (p && ((struct ScPorta *)p)->s && ((struct ScPorta *)p)->s->magic == SC_MAGIC)
            sc_s = ((struct ScPorta *)p)->s;
        Permit();
        if (!(s = sc_s)) return;
    }
    sc_riga++;
    while (n > 0 && (msg[n-1] == '\n' || msg[n-1] == '\r')) n--;
    do {
        Disable();
        i = s->seq++;
        Enable();
        r = &s->r[i & (SC_NREC - 1)];
        r->seq = 0;
        r->task = SysBase->ThisTask;
        r->chi = SC_DOPUS; r->cosa = (UBYTE)pezzo;
        r->a = sc_riga; r->b = (ULONG)n;
        for (k = 0; k < 12; k++) r->txt[k] = (k < n) ? msg[k] : 0;
        r->seq = i + 1;
        msg += 12; n -= 12; pezzo++;
    } while (n > 0 && pezzo < 8);
}

/* PORT 1.1.3 (23/12/26): DOpus e i processi dei visori scrivono nello stesso
   file: senza turno due Seek alla stessa fine e una riga copriva l'altra. */
static struct SignalSemaphore turno;
static int turno_pronto;

/* una riga grezza: apri, vai in fondo, scrivi, scarica, chiudi */
static void raw_write(const char *msg, long n)
{
    BPTR f;

    if (level <= 0 || n <= 0) return;
    if (dove_ser) ser_write(msg, n);
    if (dove_gua && !(n == 1 && msg[0] == '\n')) gua_write(msg, n);
    if (!dove_file || !tfile[0]) return;
    /* PORT 1.1: dos.library solo da un processo (un task semplice non ha
       pr_WindowPtr e non puo' usare Open) */
    if (((struct Task *)FindTask(NULL))->tc_Node.ln_Type != NT_PROCESS) return;

    ObtainSemaphore(&turno);
    f = apri_senza_requester(tfile, MODE_READWRITE);
    if (f) Seek(f, 0, OFFSET_END);
    else f = apri_senza_requester(tfile, MODE_NEWFILE);
    if (f) {
        FWrite(f, (APTR)msg, n, 1);
        Flush(f);
        Close(f);
    }
    ReleaseSemaphore(&turno);
}

/* testo + a capo in una scrittura sola (se ci sta) */
static void riga_write(const char *msg)
{
    char tb[256];
    long i, n = slen(msg);

    if (n >= (long)sizeof(tb)) { raw_write(msg, n); raw_write("\n", 1); return; }
    for (i = 0; i < n; i++) tb[i] = msg[i];
    tb[n] = '\n';
    raw_write(tb, n + 1);
}

/* prima riga di ogni file: chi legge un rapporto sa subito cosa sta girando */
static void write_header(void)
{
    struct DateStamp ds;
    char tb[64];
    int  i, p = 0, h, m;
    long minute;

    DateStamp(&ds);
    minute = ds.ds_Minute;
    h = (int)((minute / 60) % 24);
    m = (int)(minute % 60);

    tb[p++] = '=';
    tb[p++] = '=';
    tb[p++] = ' ';
    for (i = 0; tname[i] && p < 40; i++) tb[p++] = tname[i];
    tb[p++] = ' ';
    tb[p++] = '-';
    tb[p++] = ' ';
    tb[p++] = (char)('0' + (h/10));
    tb[p++] = (char)('0' + (h%10));
    tb[p++] = ':';
    tb[p++] = (char)('0' + (m/10));
    tb[p++] = (char)('0' + (m%10));
    tb[p] = 0;

    raw_write(tb, p);
    raw_write("\n", 1);
}

/* ------------------------------------------------------------------- API */

void TraceInit(const char *name)
{
    char dir[80];
    int  k, i;

    level = 0;
    tfile[0] = 0;
    if (!turno_pronto) { InitSemaphore(&turno); turno_pronto = 1; }

    k = 0;
    while (name[k] && k < 32) { tname[k] = name[k]; k++; }
    tname[k] = 0;

#ifdef DOpus_DIAG
    /* PORT (14/11/26): build diagnostica per un blocco totale (si spegne la
       macchina): trace sempre acceso e, di default, nella cartella del
       programma, cioe' su disco. RAM: andrebbe persa. ENV:DOpusTrace=0 lo
       spegne comunque; ENV:DOpusTracePath sceglie un'altra cartella. */
    level = env_int("DOpusTrace", 2);
    if (level <= 0) { level = 0; return; }
    if (level > 2) level = 2;
    env_str("DOpusTracePath", dir, sizeof(dir), "PROGDIR:");
#else
    level = env_int("DOpusTrace", 0);
    if (level <= 0) { level = 0; return; }
    if (level > 2) level = 2;

    /* PORT 1.1 (25/11/26): default PROGDIR:, la cartella del programma
       (richiesta dell'utente: "tutto nella directory radice, mai device
       privati"). Prima era RAM:. */
    env_str("DOpusTracePath", dir, sizeof(dir), "PROGDIR:");
#endif
    {
        char d[8];
        env_str("DOpusTraceDove", d, sizeof(d), "F");
        dove_file = dove_ser = dove_gua = 0;
        for (i = 0; d[i]; i++) {
            if (d[i] == 'F' || d[i] == 'f') dove_file = 1;
            if (d[i] == 'S' || d[i] == 's') dove_ser = 1;
            if (d[i] == 'G' || d[i] == 'g') dove_gua = 1;
        }
        if (!dove_file && !dove_ser && !dove_gua) dove_file = 1;
    }

    k = 0;
    for (i = 0; dir[i] && k < 80; i++) tfile[k++] = dir[i];
    if (k > 0 && dir[i-1] != ':' && dir[i-1] != '/') tfile[k++] = '/';
    for (i = 0; tname[i] && k < 96; i++) tfile[k++] = tname[i];
    for (i = 0; ".trace"[i] && k < 104; i++) tfile[k++] = ".trace"[i];
    tfile[k] = 0;

    TraceReset();       /* file nuovo a ogni avvio + intestazione */
}

int TraceLevel(void)
{
    return level;
}

const char *TraceFileName(void)
{
    return (level > 0) ? tfile : "";
}

void TraceLine(const char *msg)
{
    if (level <= 0) return;
    riga_write(msg);
}

void TraceRaw(const char *msg)
{
    if (level <= 0) return;
    raw_write(msg, slen(msg));
}

void TraceVerboseLine(const char *msg)
{
    if (level < 2) return;
    riga_write(msg);
}

void TraceReset(void)
{
    BPTR f;

    if (level <= 0) return;

    if (dove_file && tfile[0]
        && ((struct Task *)FindTask(NULL))->tc_Node.ln_Type == NT_PROCESS
        && (f = apri_senza_requester(tfile, MODE_NEWFILE))) Close(f);
    write_header();
}

void TraceHex(const char *label, unsigned long v)
{
    static const char hex[] = "0123456789ABCDEF";
    char tb[80];
    int  i = 0, p = 0, shift;

    if (level <= 0) return;

    while (label[i] && p < 40) { tb[p++] = label[i]; i++; }
    tb[p++] = ' ';

    for (shift = 28; shift >= 0; shift -= 4)
        tb[p++] = hex[(v >> shift) & 15];

    tb[p++] = '\n';
    raw_write(tb, p);
}
