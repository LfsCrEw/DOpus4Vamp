/* bench2.c - confronto nomi e ordinamento: dove va il tempo nel lister
 *
 * Misura, sui nomi veri di una cartella:
 *   1. quattro implementazioni di confronto case-insensitive
 *        - Stricmp di amiga.lib (quella che usa DOpus oggi via namesort)
 *        - loop C "ingenuo" (due test per carattere)
 *        - tabella di conversione 256 byte
 *        - tabella + scorciatoia a 32 bit quando i byte sono identici
 *   2. due algoritmi di ordinamento con lo stesso comparatore
 *        - insertion sort (quello di DOpus: O(n^2), stabile)
 *        - merge sort (O(n log n), stabile)
 *
 * Cartella: ENV:BENCHDIR (default SYS:C).
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <dos/exall.h>
#include <devices/timer.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/timer.h>
#include <clib/alib_protos.h>
#include <string.h>

struct Device *TimerBase;
struct timerequest treq;
struct MsgPort *timerport;

extern int Stricmp(char *, char *);   /* amiga.lib: quella usata da DOpus */

static ULONG now_us(void)
{
    struct timeval tv;
    GetSysTime(&tv);
    return tv.tv_secs * 1000000UL + tv.tv_micro;
}

static unsigned char fold[256];
static void build_fold(void)
{
    int i;
    for (i = 0; i < 256; i++)
        /* amiga.lib confronta i caratteri MAIUSCOLI: 'D' < '_' mentre
           'd' > '_'. Per avere lo stesso ordine di DOpus si sale, non si scende. */
        fold[i] = (i >= 'a' && i <= 'z') ? i - 32 : i;
}

/* ---------- implementazioni del confronto ---------- */

static int c_naive(const char *a, const char *b)
{
    for (;;) {
        int ca = *a++, cb = *b++;
        if (ca >= 'a' && ca <= 'z') ca -= 32;
        if (cb >= 'a' && cb <= 'z') cb -= 32;
        if (ca != cb) return ca - cb;
        if (!ca) return 0;
    }
}

static int c_table(const char *a, const char *b)
{
    for (;;) {
        int ca = fold[*(const unsigned char *)a];
        int cb = fold[*(const unsigned char *)b];
        if (ca != cb) return ca - cb;
        if (!ca) return 0;
        ++a; ++b;
    }
}

#define HASZERO(v) (((v) - 0x01010101UL) & ~(v) & 0x80808080UL)

static unsigned long pack4(const unsigned char *p)
{
    return ((unsigned long)p[0]) |
           (((unsigned long)p[1]) << 8) |
           (((unsigned long)p[2]) << 16) |
           (((unsigned long)p[3]) << 24);
}

/* tabella + scorciatoia: se i quattro byte sono identici e non c'e' uno zero
   si salta avanti di quattro. Letture byte per byte: nessun problema di
   allineamento (i nomi stanno dentro le struct di DOpus). */
static int c_table_word(const char *a, const char *b)
{
    for (;;) {
        unsigned long wa = pack4((const unsigned char *)a);
        unsigned long wb = pack4((const unsigned char *)b);
        int k;

        if (wa == wb && !HASZERO(wa)) {
            a += 4; b += 4;
            continue;
        }
        for (k = 0; k < 4; k++) {
            int ca = fold[(const unsigned char)a[k]];
            int cb = fold[(const unsigned char)b[k]];
            if (ca != cb) return ca - cb;
            if (!ca) return 0;
        }
        a += 4; b += 4;
    }
}

/* ---------- ordinamento ---------- */

static int (*cmp)(const char *, const char *);

static void insertion_sort(const char **v, int n)
{
    int i, j;
    for (i = 1; i < n; i++) {
        const char *tmp = v[i];
        for (j = i; j > 0 && cmp(v[j - 1], tmp) > 0; j--)
            v[j] = v[j - 1];
        v[j] = tmp;
    }
}

static void merge_sort_rec(const char **v, const char **tmp, int lo, int hi)
{
    int mid, i, j, k;
    if (hi <= lo) return;
    mid = (lo + hi) / 2;
    merge_sort_rec(v, tmp, lo, mid);
    merge_sort_rec(v, tmp, mid + 1, hi);
    i = lo; j = mid + 1; k = lo;
    while (i <= mid && j <= hi) {
        if (cmp(v[i], v[j]) <= 0) tmp[k++] = v[i++];
        else tmp[k++] = v[j++];
    }
    while (i <= mid) tmp[k++] = v[i++];
    while (j <= hi) tmp[k++] = v[j++];
    for (k = lo; k <= hi; k++) v[k] = tmp[k];
}

static int collect_names(CONST_STRPTR path, char **out, int max)
{
    BPTR lock;
    APTR buf;
    struct ExAllControl *eac;
    struct ExAllData *ead;
    int n = 0;
    const long bufsize = 8192;

    if (!(lock = Lock(path, ACCESS_READ))) return 0;
    if (!(buf = AllocMem(bufsize, MEMF_PUBLIC))) { UnLock(lock); return 0; }
    if (!(eac = AllocDosObject(DOS_EXALLCONTROL, NULL))) {
        FreeMem(buf, bufsize); UnLock(lock); return 0;
    }
    eac->eac_LastKey = 0;
    do {
        int more = ExAll(lock, buf, bufsize, ED_NAME, eac);
        for (ead = (struct ExAllData *)buf; ead && n < max; ead = ead->ed_Next) {
            int len = strlen((char *)ead->ed_Name);
            if ((out[n] = AllocMem(len + 1, MEMF_PUBLIC)))
                strcpy(out[n++], (char *)ead->ed_Name);
        }
        if (!more) break;
    } while (n < max);
    FreeDosObject(DOS_EXALLCONTROL, eac);
    FreeMem(buf, bufsize);
    UnLock(lock);
    return n;
}

static void time_compare(const char *label, int (*f)(const char *, const char *),
                         char **nm, int n, int passes)
{
    ULONG t0, t1;
    long k, i, dummy = 0;
    long tot = (long)passes * (n - 1);

    t0 = now_us();
    for (k = 0; k < passes; k++)
        for (i = 0; i + 1 < n; i++)
            if (f(nm[i], nm[i + 1]) > 0) dummy++;
    t1 = now_us();
    if (dummy == 123456) Printf((CONST_STRPTR)"\n");
    Printf((CONST_STRPTR)"  %s: %ld confronti, %ld us, %ld ns per confronto\n",
           (CONST_STRPTR)label, tot, (long)(t1 - t0), (long)((t1 - t0) * 1000UL / (ULONG)tot));
}

static void time_sort(const char *label, int merge, char **nm, int n, int passes)
{
    static const char *v[512], *tmp[512];
    ULONG t0, t1;
    long k, i;

    t0 = now_us();
    for (k = 0; k < passes; k++) {
        for (i = 0; i < n; i++) v[i] = nm[i];
        if (merge) merge_sort_rec(v, tmp, 0, n - 1);
        else insertion_sort(v, n);
    }
    t1 = now_us();
    Printf((CONST_STRPTR)"  %s: %ld ordinamenti di %ld nomi, %ld us (%ld us ciascuno)\n",
           (CONST_STRPTR)label, (long)passes, (long)n, (long)(t1 - t0),
           (long)((t1 - t0) / passes));
}

int main(void)
{
    static char *nm[512];
    char dirbuf[256];
    int n, passes = 100;

    if (!(timerport = CreatePort(NULL, 0))) return 5;
    treq.tr_node.io_Message.mn_ReplyPort = timerport;
    treq.tr_node.io_Message.mn_Length = sizeof(treq);
    if (OpenDevice((CONST_STRPTR)"timer.device", UNIT_MICROHZ, (struct IORequest *)&treq, 0))
        return 5;
    TimerBase = (struct Device *)treq.tr_node.io_Device;

    dirbuf[0] = 0;
    if (GetVar((STRPTR)"BENCHDIR", dirbuf, sizeof(dirbuf) - 1, 0) <= 0)
        strcpy(dirbuf, "SYS:C");

    n = collect_names((CONST_STRPTR)dirbuf, nm, 512);
    Printf((CONST_STRPTR)"bench2: %ld nomi da %s\n", (long)n, (CONST_STRPTR)dirbuf);
    if (n < 2) { Printf((CONST_STRPTR)"troppo pochi nomi\n"); return 5; }

    build_fold();

    /* le quattro implementazioni devono essere d'accordo sull'ordine */
    {
        int i, bad = 0;
        for (i = 0; i < n - 1; i++) {
            int r1 = Stricmp(nm[i], nm[i + 1]);
            int r2 = c_naive(nm[i], nm[i + 1]);
            int r3 = c_table(nm[i], nm[i + 1]);
            int r4 = c_table_word(nm[i], nm[i + 1]);
            if (((r1 < 0) != (r2 < 0)) || ((r1 == 0) != (r2 == 0)) ||
                ((r1 < 0) != (r3 < 0)) || ((r1 == 0) != (r3 == 0)) ||
                ((r1 < 0) != (r4 < 0)) || ((r1 == 0) != (r4 == 0))) {
                bad++;
                if (bad <= 3)
                    Printf((CONST_STRPTR)"  diverso: [%s] vs [%s] Stricmp=%ld naive=%ld tab=%ld w32=%ld\n",
                           (CONST_STRPTR)nm[i], (CONST_STRPTR)nm[i + 1],
                           (long)r1, (long)r2, (long)r3, (long)r4);
            }
        }
        Printf((CONST_STRPTR)"correttezza: %ld disaccordi su %ld confronti\n",
               (long)bad, (long)(n - 1));
    }

    time_compare("Stricmp amiga.lib", Stricmp, nm, n, passes);
    time_compare("loop C ingenuo", c_naive, nm, n, passes);
    time_compare("tabella 256 byte", c_table, nm, n, passes);
    time_compare("tabella + 32 bit", c_table_word, nm, n, passes);

    cmp = Stricmp;
    time_sort("insertion sort + Stricmp", 0, nm, n, 20);
    time_sort("merge sort + Stricmp", 1, nm, n, 20);
    cmp = c_table_word;
    time_sort("insertion sort + tabella+32", 0, nm, n, 20);
    time_sort("merge sort + tabella+32", 1, nm, n, 20);

    CloseDevice((struct IORequest *)&treq);
    DeletePort(timerport);
    Printf((CONST_STRPTR)"fine.\n");
    return 0;
}
