/* bench.c - misure di base per il port Directory Opus 4 (AmigaOS 3.x)
 *
 * Non tocca niente: legge soltanto. Serve a dare numeri veri alle
 * ottimizzazioni 68080 invece di andare a naso.
 *
 *   RAM:bench [cartella] [file]
 *
 * Misura:
 *   1. scansione directory con ExAll, buffer piccolo (1 KB)
 *   2. scansione directory con ExAll, buffer grande (32 KB)
 *   3. confronto nomi (Strnicmp) - il caso che AMMX potrebbe velocizzare
 *   4. ordinamento di quei nomi con qsort (come fa DOpus per la lista)
 *   5. lettura sequenziale di un file (MB/s)
 *
 * Compilazione (dal Mac):
 *   m68k-amigaos-gcc -m68020 -O2 -o bench bench.c -lamiga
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
#include <stdlib.h>

/* definito qui: proto/timer.h lo dichiara extern */
struct Device *TimerBase;
struct timerequest treq;
struct MsgPort *timerport;

static ULONG now_us(void)
{
    struct timeval tv;
    GetSysTime(&tv);
    return tv.tv_secs * 1000000UL + tv.tv_micro;
}

/* torna il numero di voci lette, -1 se la cartella non si apre */
static long scan_dir(CONST_STRPTR path, long bufsize)
{
    BPTR lock;
    APTR buf;
    struct ExAllControl *eac;
    long total = 0, loops = 0;
    long more;

    if (!(lock = Lock(path, ACCESS_READ)))
        return -1;
    if (!(buf = AllocMem(bufsize, MEMF_PUBLIC))) {
        UnLock(lock);
        return -1;
    }
    if (!(eac = AllocDosObject(DOS_EXALLCONTROL, NULL))) {
        FreeMem(buf, bufsize);
        UnLock(lock);
        return -1;
    }

    eac->eac_LastKey = 0;
    /* OJO: ExAll torna FALSE anche quando ha riempito il buffer e non c'e'
       altro; le voci dell'ultima chiamata vanno contate comunque. */
    do {
        more = ExAll(lock, buf, bufsize, ED_NAME | ED_SIZE | ED_TYPE, eac);
        total += eac->eac_Entries;
        ++loops;
    } while (more);

    FreeDosObject(DOS_EXALLCONTROL, eac);
    FreeMem(buf, bufsize);
    UnLock(lock);
    (void)loops;
    return total;
}

/* raccoglie fino a max nomi dalla cartella (per i test di confronto/sort) */
static int collect_names(CONST_STRPTR path, char **names, int max)
{
    BPTR lock;
    APTR buf;
    struct ExAllControl *eac;
    struct ExAllData *ead;
    int n = 0;
    const long bufsize = 32768;

    if (!(lock = Lock(path, ACCESS_READ)))
        return 0;
    if (!(buf = AllocMem(bufsize, MEMF_PUBLIC))) {
        UnLock(lock);
        return 0;
    }
    if (!(eac = AllocDosObject(DOS_EXALLCONTROL, NULL))) {
        FreeMem(buf, bufsize);
        UnLock(lock);
        return 0;
    }

    eac->eac_LastKey = 0;
    do {
        int more = ExAll(lock, buf, bufsize, ED_NAME, eac);
        for (ead = (struct ExAllData *)buf; ead && n < max; ead = ead->ed_Next) {
            int len = strlen((char *)ead->ed_Name);
            if ((names[n] = AllocMem(len + 1, MEMF_PUBLIC)))
                strcpy(names[n++], (char *)ead->ed_Name);
        }
        if (!more) break;
    } while (n < max);

    FreeDosObject(DOS_EXALLCONTROL, eac);
    FreeMem(buf, bufsize);
    UnLock(lock);
    return n;
}

static int my_strnicmp(const char *a, const char *b, long max)
{
    long i;
    for (i = 0; i < max; i++) {
        int ca = a[i], cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return ca - cb;
        if (!ca) break;
    }
    return 0;
}

static int cmp_names(const void *a, const void *b)
{
    return strcmp(*(char **)a, *(char **)b);
}

static void bench_names(char **names, int n, int passes)
{
    ULONG t0, t1;
    long i, k, dummy = 0;
    long compares;

    /* confronti "case insensitive" come quelli di DOpus (Strnicmp) */
    t0 = now_us();
    for (k = 0; k < passes; k++)
        for (i = 0; i + 1 < n; i++) {
            if (my_strnicmp(names[i], names[i + 1], strlen(names[i]) + 1) > 0)
                dummy++;
        }
    t1 = now_us();
    compares = (long)passes * (n - 1);
    if (compares > 0)
        Printf((CONST_STRPTR)"confronto nomi (case-insensitive): %ld confronti, %ld us, %ld ns per confronto\n",
               compares, (long)(t1 - t0), (long)((t1 - t0) * 1000UL / (ULONG)compares));

    t0 = now_us();
    for (k = 0; k < passes; k++) {
        qsort(names, n, sizeof(char *), cmp_names);
        if (!names[0]) dummy++;
    }
    t1 = now_us();
    if (passes > 0)
        Printf((CONST_STRPTR)"qsort su strcmp: %ld passate, %ld us totali, %ld us per sort di %ld nomi\n",
               (long)passes, (long)(t1 - t0), (long)((t1 - t0) / passes), (long)n);
    if (dummy == 123456) Printf((CONST_STRPTR)"\n");
}

static void bench_read(CONST_STRPTR file)
{
    BPTR fh;
    APTR buf;
    long got, total = 0;
    ULONG t0, t1;
    const long chunk = 65536;

    if (!(fh = Open(file, MODE_OLDFILE))) {
        Printf((CONST_STRPTR)"lettura file: %s non si apre\n", file);
        return;
    }
    if (!(buf = AllocMem(chunk, MEMF_PUBLIC))) {
        Close(fh);
        return;
    }
    t0 = now_us();
    while ((got = Read(fh, buf, chunk)) > 0)
        total += got;
    t1 = now_us();
    FreeMem(buf, chunk);
    Close(fh);
    if (t1 > t0 && total > 0) {
        /* KB/s = byte * 1000 / (us)   [1 us di 1 ms] */
        ULONG kbps = (ULONG)total * 1000UL / (t1 - t0);
        Printf((CONST_STRPTR)"lettura sequenziale (blocchi da 64K): %ld byte, %ld us, %ld KB/s\n",
               total, (long)(t1 - t0), kbps);
    }
}

/* valore da ENV:<nome>, altrimenti il default (argv non e' affidabile con
   questo crt0: vedi AGENTS.md "argv dalla shell") */
static void env_or(CONST_STRPTR name, char *buf, long size, CONST_STRPTR def)
{
    buf[0] = 0;
    if (GetVar((STRPTR)name, buf, size, 0) <= 0 || buf[0] == 0)
    {
        long i = 0;
        for (; def[i] && i < size - 1; i++) buf[i] = def[i];
        buf[i] = 0;
    }
}

int main(int argc, char **argv)
{
    char dirbuf[256], filebuf[256];
    CONST_STRPTR dir;
    CONST_STRPTR file;
    char *names[512];
    int n, pass;
    long voci;
    ULONG t0, t1;

    (void)argc; (void)argv;
    env_or((CONST_STRPTR)"BENCHDIR", dirbuf, sizeof(dirbuf), (CONST_STRPTR)"SYS:C");
    env_or((CONST_STRPTR)"BENCHFILE", filebuf, sizeof(filebuf),
           (CONST_STRPTR)"Work:Coding/DOpus4/DirectoryOpus");
    dir = (CONST_STRPTR)dirbuf;
    file = (CONST_STRPTR)filebuf;

    if (!(timerport = CreatePort(NULL, 0))) {
        Printf((CONST_STRPTR)"niente porta timer\n");
        return 5;
    }
    treq.tr_node.io_Message.mn_ReplyPort = timerport;
    treq.tr_node.io_Message.mn_Length = sizeof(treq);
    if (OpenDevice((CONST_STRPTR)"timer.device", UNIT_MICROHZ, (struct IORequest *)&treq, 0)) {
        Printf((CONST_STRPTR)"timer.device non si apre\n");
        DeletePort(timerport);
        return 5;
    }
    TimerBase = (struct Library *)treq.tr_node.io_Device;

    Printf((CONST_STRPTR)"bench Directory Opus 4 - cartella: %s\n", dir);

    /* scansione con diverse dimensioni di buffer */
    {
        static const long sizes[7] = { 400, 1024, 4096, 8192, 16384, 32768, 65536 };
        int i;
        for (i = 0; i < 7; i++) {
            long v;
            t0 = now_us();
            v = scan_dir(dir, sizes[i]);
            t1 = now_us();
            Printf((CONST_STRPTR)"ExAll buffer %ld byte: %ld voci in %ld us (IoErr=%ld)\n",
                   sizes[i], v, (long)(t1 - t0), (long)IoErr());
        }
    }

    /* 1 e 2: scansione con due buffer diversi */
    voci = -1;
    t0 = now_us();
    for (pass = 0; pass < 5; pass++) voci = scan_dir(dir, 1024);
    t1 = now_us();
    Printf((CONST_STRPTR)"ExAll con buffer da 1 KB: %ld voci, %ld us totali, %ld us per scansione\n",
           voci, (long)(t1 - t0), (long)((t1 - t0) / 5));

    t0 = now_us();
    for (pass = 0; pass < 5; pass++) voci = scan_dir(dir, 32768);
    t1 = now_us();
    Printf((CONST_STRPTR)"ExAll con buffer da 32 KB: %ld voci, %ld us totali, %ld us per scansione\n",
           voci, (long)(t1 - t0), (long)((t1 - t0) / 5));

    /* 3 e 4: nomi */
    n = collect_names(dir, names, 512);
    if (n > 1) bench_names(names, n, 200);

    /* 5: lettura file */
    if (file) bench_read(file);

    CloseDevice((struct IORequest *)&treq);
    DeletePort(timerport);
    Printf((CONST_STRPTR)"fine.\n");
    return 0;
}
