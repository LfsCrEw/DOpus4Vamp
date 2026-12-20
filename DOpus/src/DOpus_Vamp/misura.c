/* misura.c - PORT ADDITION: misure dal vivo per il Vampire Center
 *
 * Ogni numero qui sotto e' misurato SULLA MACCHINA CHE STA GIRANDO, adesso,
 * sulla cartella scelta (default SYS:C). Non ci sono tabelle scritte a mano:
 * se il risultato non convince, si preme "Misura" e si guarda.
 *
 * Tre misure, le stesse ottimizzazioni che sono dentro DOpus:
 *   1. lettura cartelle  : ExAll con buffer 1 KB  contro  8 KB
 *   2. confronto nomi    : Stricmp() di amiga.lib  contro  tabella di fold
 *   3. ordinamento       : insertion sort  contro  merge sort stabile
 * Le due versioni di ogni confronto devono dare lo STESSO risultato
 * (verifica inclusa): si misura la velocita', non un comportamento diverso.
 *
 * Tempi con ReadEClock() (frequenza restituita dalla funzione), in decimi di
 * millisecondo: delta*20000/freq sta in 32 bit sotto i 0,3 s per misura.
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <dos/exall.h>
#include <dos/dosextens.h>
#include <devices/timer.h>
#include <proto/timer.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <stdio.h>
#include <string.h>
#include "do_vamp_misura.h"
#include "trace.h"       /* PORT: traccia unica (per capire dove si ferma la misura) */
#include "vloc.h"     /* PORT: testi localizzati (dopus4_vamp.catalog) */

#define NUM_MAX   600
#define NOMEMAX   108

extern int Stricmp(CONST_STRPTR a, CONST_STRPTR b);   /* amiga.lib */

static char  arena[NUM_MAX * NOMEMAX];
static char *ptr_orig[NUM_MAX];      /* ordine di lettura */
static char *ptr_work[NUM_MAX];      /* copia da ordinare */
static char *ptr_tmp[NUM_MAX];       /* appoggio per il merge */
static int   nnames;

static unsigned char fold[256];
static ULONG freq;

/* timer.device: ReadEClock e' li', amiga.lib vuole TimerBase */
struct Device *TimerBase = NULL;
static struct MsgPort *tport = NULL;
static struct timerequest *treq = NULL;

/* --------------------------------------------------------------- tempo */

void misura_init(void)
{
    struct EClockVal e;
    int i;

    for (i = 0; i < 256; i++)
        fold[i] = (unsigned char)((i >= 'a' && i <= 'z') ? (i - 32) : i);

    freq = 0;
    if ((tport = CreateMsgPort())) {
        if ((treq = (struct timerequest *)
                    CreateIORequest(tport, sizeof(struct timerequest)))) {
            if (!OpenDevice((CONST_STRPTR)TIMERNAME, UNIT_MICROHZ,
                            (struct IORequest *)treq, 0)) {
                TimerBase = (struct Device *)treq->tr_node.io_Device;
                freq = ReadEClock(&e);
            }
        }
    }
}

/* chiude il timer: prima non veniva mai chiuso (una richiesta aperta a ogni
   avvio del modulo) */
void misura_fine(void)
{
    if (treq) {
        if (TimerBase) CloseDevice((struct IORequest *)treq);
        DeleteIORequest((struct IORequest *)treq);
        treq = NULL;
    }
    if (tport) {
        DeleteMsgPort(tport);
        tport = NULL;
    }
    TimerBase = NULL;
    freq = 0;
}

static ULONG ticks(void)
{
    struct EClockVal e;

    ReadEClock(&e);
    return (ULONG)e.ev_lo;
}

/* decimi di millisecondo.
   ATTENZIONE (difetto trovato il 9/11): la formula ovvia
       (delta * 20000) / freq
   va in overflow a 32 bit appena delta supera 214.748 tick, cioe' circa 3 ms
   su un V4SA a ~70 MHz: qualsiasi misura piu' lunga di 3 ms dava numeri
   falsi. Si divide prima la frequenza (errore < 0,03%), cosi' non si esce
   dai 32 bit e non c'e' nessuna divisione per zero. */
static ULONG dms(ULONG delta)
{
    ULONG per;

    if (!freq) return 0;
    per = freq / 10000UL;              /* tick in un decimo di ms */
    if (!per) per = 1;
    return delta / per;
}

static void fmt(char *dst, ULONG d)
{
    sprintf(dst, "%lu.%lu", (unsigned long)(d / 10), (unsigned long)(d % 10));
}

/* ---------------------------------------------------------- confronti */

static int cmp_lib(const char *a, const char *b)
{
    return Stricmp((CONST_STRPTR)a, (CONST_STRPTR)b);
}

static int cmp_fold(const char *a, const char *b)
{
    const unsigned char *x = (const unsigned char *)a;
    const unsigned char *y = (const unsigned char *)b;

    while (*x && fold[*x] == fold[*y]) { x++; y++; }
    if (fold[*x] == fold[*y]) return 0;
    return (fold[*x] < fold[*y]) ? -1 : 1;
}

/* ---------------------------------------------------------- ordinamenti */

static void ins_sort(char **a, int n)
{
    int i, j;
    char *v;

    for (i = 1; i < n; i++) {
        v = a[i];
        for (j = i - 1; j >= 0 && cmp_lib(a[j], v) > 0; j--)
            a[j + 1] = a[j];
        a[j + 1] = v;
    }
}

static void merge_rec(char **a, char **t, int n)
{
    int h, i, j, k;

    if (n < 2) return;
    h = n / 2;
    merge_rec(a, t, h);
    merge_rec(a + h, t, n - h);

    i = 0; j = h; k = 0;
    while (i < h && j < n) {
        if (cmp_lib(a[j], a[i]) < 0) t[k++] = a[j++];
        else                         t[k++] = a[i++];
    }
    while (i < h) t[k++] = a[i++];
    while (j < n) t[k++] = a[j++];

    for (i = 0; i < n; i++) a[i] = t[i];
}

static void msort(char **a, int n)
{
    merge_rec(a, ptr_tmp, n);
}

/* ------------------------------------------------------ lettura cartelle */

/* Ritorna il numero di voci; se collect, riempie ptr_orig/arena. */
static int scan(const char *dir, int bufsize, int collect)
{
    BPTR lock;
    APTR buf;
    struct ExAllData *ead;
    struct ExAllControl *eac;
    int count = 0;
    BOOL more;

    if (!(lock = Lock((CONST_STRPTR)dir, ACCESS_READ))) return -1;
    if (!(buf = AllocMem((ULONG)bufsize, MEMF_PUBLIC))) { UnLock(lock); return -1; }
    /* senza control block ExAll restituisce solo il PRIMO buffer (misurato:
       5 voci invece di 280). Serve ExAllControl, che porta la LastKey. */
    if (!(eac = AllocDosObject(DOS_EXALLCONTROL, NULL))) {
        FreeMem(buf, (ULONG)bufsize); UnLock(lock);
        return -1;
    }
    eac->eac_Entries = 0;
    eac->eac_LastKey = 0;

    do {
        /* ED_NAME: senza questo flag ExAll non riempie ed_Name (misurato:
           14 voci e nomi spazzatura invece di 280 nomi veri). */
        more = ExAll(lock, buf, (ULONG)bufsize, ED_NAME, eac);
        /* PORT (12/11/26): il buffer si scorre SOLO se ExAll ha scritto delle
           voci. Con una cartella vuota (o un errore) eac_Entries e' 0 e il
           buffer, allocato senza MEMF_CLEAR, contiene un ed_Next a caso. */
        ead = (eac->eac_Entries > 0) ? (struct ExAllData *)buf : NULL;
        while (ead) {
            if (collect && count < NUM_MAX && ead->ed_Type >= 0 && ead->ed_Name) {
                long n = (long)strlen((char *)ead->ed_Name);
                if (n > NOMEMAX - 1) n = NOMEMAX - 1;
                if ((count + 1) * NOMEMAX <= (int)sizeof(arena)) {
                    memcpy(&arena[count * NOMEMAX], ead->ed_Name, (size_t)n);
                    arena[count * NOMEMAX + n] = 0;
                    ptr_orig[count] = &arena[count * NOMEMAX];
                }
            }
            count++;
            ead = ead->ed_Next;
        }
    } while (more);

    FreeDosObject(DOS_EXALLCONTROL, eac);
    FreeMem(buf, (ULONG)bufsize);
    UnLock(lock);

    if (collect) nnames = (count < NUM_MAX) ? count : NUM_MAX;
    return count;
}

/* sola lettura della cartella: si misura QUESTO, con buffer gia' allocato
   (Lock e AllocMem resterebbero costanti e diluirebbero il confronto). */
static int exall_count(BPTR lock, APTR buf, int bufsize)
{
    struct ExAllControl *eac;
    struct ExAllData *ead;
    int count = 0;
    BOOL more;

    if (!(eac = AllocDosObject(DOS_EXALLCONTROL, NULL))) return -1;
    eac->eac_Entries = 0;
    eac->eac_LastKey = 0;

    do {
        more = ExAll(lock, buf, (ULONG)bufsize, ED_NAME, eac);
        /* PORT (12/11/26): come in scan(): solo se ci sono voci */
        if (eac->eac_Entries > 0)
            for (ead = (struct ExAllData *)buf; ead; ead = ead->ed_Next) count++;
    } while (more);

    FreeDosObject(DOS_EXALLCONTROL, eac);
    return count;
}

static int sgn(int v)
{
    return (v > 0) ? 1 : ((v < 0) ? -1 : 0);
}

#define CMPMAX 120

/* PORT (12/11/26): tutte le scritture in questi buffer sono snprintf con la
   loro dimensione: dentro finisce anche il percorso scelto con ASL (fino a
   255 caratteri) e il testo del catalogo, e con sprintf si sforava. */
char r_exall[110], r_cmp[130], r_sort[130], r_note[150];

void misura_tutte(const char *dir)
{
    char a[12], b[12];
    ULONG t0, d_small, d_big, d_lib, d_fold, d_ins, d_mrg;
    static signed char refsign[CMPMAX * CMPMAX];
    BPTR lock;
    APTR buf1 = NULL, buf8 = NULL;
    int i, j, n, same, k, voci;

    TraceLine("ms: entro in misura_tutte");
    TraceHex("ms: freq", (ULONG)freq);

    if (!TimerBase || !freq) {
        snprintf(r_exall, sizeof(r_exall), S(VS_M_NOTIMER));
        r_cmp[0] = 0;
        r_sort[0] = 0;
        snprintf(r_note, sizeof(r_note), S(VS_M_NEEDTIMER));
        return;
    }

    /* --- 1. ExAll: 1 KB contro 8 KB, solo il ciclo di lettura ------- */
    if (!(lock = Lock((CONST_STRPTR)dir, ACCESS_READ))) {
        snprintf(r_exall, sizeof(r_exall), S(VS_M_NODIR), dir);
        r_cmp[0] = 0;
        r_sort[0] = 0;
        r_note[0] = 0;
        return;
    }
    buf1 = AllocMem(1024, MEMF_PUBLIC);
    buf8 = AllocMem(8192, MEMF_PUBLIC);
    if (!buf1 || !buf8) {
        snprintf(r_exall, sizeof(r_exall), S(VS_M_NOMEM));
        r_cmp[0] = 0;
        r_sort[0] = 0;
        r_note[0] = 0;
        if (buf1) FreeMem(buf1, 1024);
        if (buf8) FreeMem(buf8, 8192);
        UnLock(lock);
        return;
    }

    voci = exall_count(lock, buf8, 8192);          /* scaldata + conteggio */
    exall_count(lock, buf1, 1024);
    TraceHex("ms: exall voci", (ULONG)voci);

    t0 = ticks();
    for (k = 0; k < 20; k++) exall_count(lock, buf1, 1024);
    d_small = dms(ticks() - t0) / 20;

    t0 = ticks();
    for (k = 0; k < 20; k++) exall_count(lock, buf8, 8192);
    d_big = dms(ticks() - t0) / 20;
    TraceHex("ms: d_small", d_small);
    TraceHex("ms: d_big", d_big);

    FreeMem(buf1, 1024);
    FreeMem(buf8, 8192);
    UnLock(lock);

    fmt(a, d_small);
    fmt(b, d_big);
    if (d_big)
        snprintf(r_exall, sizeof(r_exall), S(VS_M_EXALL),
                (long)voci, a, b, (unsigned long)(d_small / d_big),
                (unsigned long)((d_small * 10 / d_big) % 10));
    else
        snprintf(r_exall, sizeof(r_exall), S(VS_M_EXALL2),
                (long)voci, a, b);

    /* --- 2. confronto nomi: prima i segni di riferimento, poi si
              cronometra SOLO la tabella ------------------------------ */
    n = scan(dir, 8192, 1);
    if (n < 2) {
        snprintf(r_cmp, sizeof(r_cmp), S(VS_M_FEW));
        snprintf(r_sort, sizeof(r_sort), S(VS_M_NOSORT));
        snprintf(r_note, sizeof(r_note), S(VS_M_DIRN), dir, n);
        return;
    }
    if (n > CMPMAX) n = CMPMAX;
    TraceHex("ms: scan n", (ULONG)n);

    t0 = ticks();
    for (i = 0; i < n; i++)
        for (j = 0; j < n; j++)
            refsign[i * n + j] = (signed char)sgn(cmp_lib(ptr_orig[i], ptr_orig[j]));
    d_lib = dms(ticks() - t0);

    same = 1;
    t0 = ticks();
    for (i = 0; i < n; i++)
        for (j = 0; j < n; j++)
            if (sgn(cmp_fold(ptr_orig[i], ptr_orig[j])) != refsign[i * n + j])
                same = 0;
    d_fold = dms(ticks() - t0);
    TraceHex("ms: d_lib", d_lib);
    TraceHex("ms: d_fold", d_fold);

    fmt(a, d_lib);
    fmt(b, d_fold);
    snprintf(r_cmp, sizeof(r_cmp), S(VS_M_CMP),
            (long)(n * n), a, b,
            d_fold ? (unsigned long)(d_lib / d_fold) : 0,
            d_fold ? (unsigned long)((d_lib * 10 / d_fold) % 10) : 0,
            same ? S(VS_M_SAME) : S(VS_M_DIFF));

    /* --- 3. ordinamento: insertion contro merge -------------------- */
    memcpy(ptr_work, ptr_orig, (size_t)n * sizeof(char *));
    merge_rec(ptr_work, ptr_tmp, n);               /* riferimento per la verifica */

    memcpy(ptr_work, ptr_orig, (size_t)n * sizeof(char *));
    t0 = ticks();
    merge_rec(ptr_work, ptr_tmp, n);
    d_mrg = dms(ticks() - t0);

    {
        static char *ref[NUM_MAX];
        int m;

        memcpy(ref, ptr_work, (size_t)n * sizeof(char *));
        memcpy(ptr_work, ptr_orig, (size_t)n * sizeof(char *));

        t0 = ticks();
        ins_sort(ptr_work, n);
        d_ins = dms(ticks() - t0);

        same = 1;
        for (m = 0; m < n; m++)
            if (strcmp(ref[m], ptr_work[m])) same = 0;
    }

    TraceHex("ms: d_ins", d_ins);
    TraceHex("ms: d_mrg", d_mrg);
    TraceLine("ms: fine misure");

    fmt(a, d_ins);
    fmt(b, d_mrg);
    if (d_mrg)
        snprintf(r_sort, sizeof(r_sort), S(VS_M_SORT),
                (long)n, a, b,
                (unsigned long)(d_ins / d_mrg),
                (unsigned long)((d_ins * 10 / d_mrg) % 10),
                same ? S(VS_M_SAMEORD) : S(VS_M_DIFFORD));
    else
        snprintf(r_sort, sizeof(r_sort), S(VS_M_SORT2), (long)n, a, b);

    snprintf(r_note, sizeof(r_note), S(VS_M_NOTE), dir, (long)n,
            (unsigned long)freq);
}
