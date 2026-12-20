/* copybench.c - dove va il tempo in una copia di file
 *
 * Misura, su RAM: e su Work::
 *   - lettura pura  (MB/s)
 *   - copia con blocchi crescenti (16K, 64K, 120K, 512K)
 *
 * Serve a decidere *con i numeri* se conviene il doppio buffer (C2) o se la
 * copia e' gia' al tetto del disco.
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <devices/timer.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/timer.h>
#include <clib/alib_protos.h>
#include <dos/dosextens.h>
#include <string.h>

struct Device *TimerBase;
struct timerequest treq;
struct MsgPort *timerport;

static ULONG now_us(void)
{
    struct timeval tv;
    GetSysTime(&tv);
    return tv.tv_secs * 1000000UL + tv.tv_micro;
}

#define TOTALE  (8L*1024*1024)      /* 8 MB */

static void report(CONST_STRPTR what, long bytes, ULONG us)
{
    if (us > 0)
        Printf((CONST_STRPTR)"%s: %ld byte in %ld us -> %ld KB/s\n",
               what, bytes, (long)us, (long)((ULONG)bytes * 1000UL / us));
}

static int crea_sorgente(CONST_STRPTR path)
{
    BPTR f;
    APTR buf;
    long tot = 0;

    if (!(f = Open(path, MODE_NEWFILE))) return 0;
    if (!(buf = AllocMem(32768, MEMF_PUBLIC))) { Close(f); return 0; }
    memset(buf, 0x5A, 32768);
    while (tot < TOTALE) {
        if (Write(f, buf, 32768) != 32768) break;
        tot += 32768;
    }
    FreeMem(buf, 32768);
    Close(f);
    return tot == TOTALE;
}

static void prova_lettura(CONST_STRPTR path, long bs)
{
    BPTR f;
    APTR buf;
    long got;
    long tot = 0;
    ULONG t0, t1;
    char tb[40];

    if (!(f = Open(path, MODE_OLDFILE))) return;
    if (!(buf = AllocMem(bs, MEMF_PUBLIC))) { Close(f); return; }
    t0 = now_us();
    while ((got = Read(f, buf, bs)) > 0) tot += got;
    t1 = now_us();
    FreeMem(buf, bs);
    Close(f);
    sprintf(tb, "lettura, blocco %ldK", bs / 1024);
    report((CONST_STRPTR)tb, tot, t1 - t0);
}

static void prova_copia(CONST_STRPTR src, CONST_STRPTR dst, long bs)
{
    BPTR in, out;
    APTR buf;
    long got, tot = 0;
    ULONG t0, t1;
    char tb[40];

    if (!(in = Open(src, MODE_OLDFILE))) return;
    if (!(out = Open(dst, MODE_NEWFILE))) { Close(in); return; }
    if (!(buf = AllocMem(bs, MEMF_PUBLIC))) { Close(in); Close(out); return; }
    t0 = now_us();
    while ((got = Read(in, buf, bs)) > 0) {
        if (Write(out, buf, got) != got) break;
        tot += got;
    }
    t1 = now_us();
    FreeMem(buf, bs);
    Close(in);
    Close(out);
    sprintf(tb, "copia, blocco %ldK", bs / 1024);
    report((CONST_STRPTR)tb, tot, t1 - t0);
}

/* --- copia con overlap: due buffer, lettura in volo mentre si scrive --- */
struct lettore {
    BPTR handle;
    struct FileHandle *fh;
    struct MsgPort *port;
    struct DosPacket *pkt;
    APTR buf;
    long len;
    long got;
    int inuso;
};

static int lettore_start(struct lettore *r, APTR buf, long len)
{
    r->buf = buf;
    r->len = len;
    r->got = -1;
    r->pkt->dp_Type = ACTION_READ;
    r->pkt->dp_Arg1 = r->fh->fh_Arg1;
    r->pkt->dp_Arg2 = (LONG)buf;
    r->pkt->dp_Arg3 = len;
    SendPkt(r->pkt, r->fh->fh_Type, r->port);   /* mette lui dp_Port */
    r->inuso = 1;
    return 1;
}

static long lettore_wait(struct lettore *r)
{
    if (!r->inuso) return r->got;
    WaitPort(r->port);
    GetMsg(r->port);
    r->got = r->pkt->dp_Res1;
    r->inuso = 0;
    return r->got;
}

static void prova_copia_overlap(CONST_STRPTR src, CONST_STRPTR dst, long bs)
{
    struct lettore rd;
    BPTR out;
    APTR b[2];
    long n, tot = 0, cur = 0;
    ULONG t0, t1;
    char tb[48];

    if (!(rd.handle = Open(src, MODE_OLDFILE))) return;
    if (!(out = Open(dst, MODE_NEWFILE))) { Close(rd.handle); return; }
    if (!(b[0] = AllocMem(bs, MEMF_PUBLIC)) || !(b[1] = AllocMem(bs, MEMF_PUBLIC))) {
        if (b[0]) FreeMem(b[0], bs);
        Close(rd.handle); Close(out); return;
    }
    rd.fh = (struct FileHandle *)BADDR(rd.handle);
    rd.port = CreatePort(NULL, 0);
    rd.pkt = AllocDosObject(DOS_STDPKT, NULL);
    rd.inuso = 0; rd.got = -1;
    if (!rd.port || !rd.pkt) goto fine;

    /* primo blocco sincrono, poi pipeline */
    t0 = now_us();
    n = Read(rd.handle, b[0], bs);
    while (n > 0) {
        lettore_start(&rd, b[cur ^ 1], bs);      /* in volo */
        if (Write(out, b[cur], n) != n) break;   /* blocca mentre legge */
        tot += n;
        cur ^= 1;
        n = lettore_wait(&rd);
    }
    t1 = now_us();

    sprintf(tb, "copia overlap, blocco %ldK", bs / 1024);
    report((CONST_STRPTR)tb, tot, t1 - t0);

fine:
    if (rd.pkt) FreeDosObject(DOS_STDPKT, rd.pkt);
    if (rd.port) DeletePort(rd.port);
    FreeMem(b[0], bs); FreeMem(b[1], bs);
    Close(rd.handle);
    Close(out);
}

static void prova_su(CONST_STRPTR dir)
{
    char src[128], dst[128];

    strcpy(src, (char *)dir); strcat(src, "cbtest.src");
    strcpy(dst, (char *)dir); strcat(dst, "cbtest.dst");

    Printf((CONST_STRPTR)"\n== %s\n", dir);
    if (!crea_sorgente((CONST_STRPTR)src)) {
        Printf((CONST_STRPTR)"  non riesco a creare il file di prova\n");
        return;
    }
    prova_lettura((CONST_STRPTR)src, 65536);
    prova_lettura((CONST_STRPTR)src, 524288);
    prova_copia((CONST_STRPTR)src, (CONST_STRPTR)dst, 16 * 1024);
    prova_copia((CONST_STRPTR)src, (CONST_STRPTR)dst, 64 * 1024);
    prova_copia((CONST_STRPTR)src, (CONST_STRPTR)dst, 120 * 1024);
    prova_copia((CONST_STRPTR)src, (CONST_STRPTR)dst, 512 * 1024);
    prova_copia_overlap((CONST_STRPTR)src, (CONST_STRPTR)dst, 120 * 1024);
    prova_copia_overlap((CONST_STRPTR)src, (CONST_STRPTR)dst, 256 * 1024);

    DeleteFile((CONST_STRPTR)dst);
    DeleteFile((CONST_STRPTR)src);
}

int main(void)
{
    if (!(timerport = CreatePort(NULL, 0))) return 5;
    treq.tr_node.io_Message.mn_ReplyPort = timerport;
    treq.tr_node.io_Message.mn_Length = sizeof(treq);
    if (OpenDevice((CONST_STRPTR)"timer.device", UNIT_MICROHZ, (struct IORequest *)&treq, 0))
        return 5;
    TimerBase = (struct Device *)treq.tr_node.io_Device;

    Printf((CONST_STRPTR)"copybench: file di prova da %ld KB\n", (long)(TOTALE / 1024));
    prova_su((CONST_STRPTR)"RAM:");
    prova_su((CONST_STRPTR)"Work:");

    CloseDevice((struct IORequest *)&treq);
    DeletePort(timerport);
    Printf((CONST_STRPTR)"fine.\n");
    return 0;
}
