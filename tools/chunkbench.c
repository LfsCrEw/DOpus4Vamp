/* chunkbench.c - PORT ADDITION (11/11/26)
 *
 * Banco di misura della conversione piani -> RGB565, cioe' la strada del
 * visore su SAGA PiP. Misura, non opinioni:
 *
 *   chunky_1px          termine di paragone (un pixel per volta, otto piani)
 *   chunky_8px          otto pixel per volta -> buffer di indici
 *   chunky_indici_565   indici -> RGB565 (due pixel per volta, store a 32 bit)
 *   chunky_riga_565     piani -> RGB565 DIRETTO per riga (nessun buffer indici)
 *
 * Ogni variante viene confrontata byte a byte con un riferimento scritto a
 * mano qui dentro: se una sola diversita' non torna, il programma lo dice.
 *
 *   ChunkBench [larghezza] [altezza]        predefinito 640x512
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <devices/timer.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/timer.h>
#include <string.h>
#include <stdlib.h>

#include "port/chunky.h"

struct Device *TimerBase;

static char  argbuf[120];
static int   argofs, nargs;
static char *args[4];

static void put(const char *s) { if (s && s[0]) Write(Output(), (APTR)s, strlen(s)); }
static void putn(long v)
{
    char t[14];
    int i = 0;
    unsigned long u;
    char neg = 0;

    if (v < 0) { neg = 1; u = (unsigned long)(-(v + 1)) + 1UL; } else u = (unsigned long)v;
    do { t[i++] = (char)('0' + (int)(u % 10UL)); u /= 10UL; } while (u);
    if (neg) put("-");
    while (i) { char c[2]; c[0] = t[--i]; c[1] = 0; put(c); }
}

static void read_args(void)
{
    char *p;

    nargs = 0; argofs = 0;
    if (!(p = (char *)GetArgStr())) return;
    while (*p && nargs < 4) {
        int start;

        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
        if (!*p) break;
        start = argofs;
        while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n'
               && argofs < (int)sizeof(argbuf) - 2)
            argbuf[argofs++] = *p++;
        argbuf[argofs++] = 0;
        args[nargs++] = &argbuf[start];
    }
}

static long argnum(int i, long def)
{
    long v = 0;
    char *s;

    if (i >= nargs) return def;
    s = args[i];
    while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0');
    return v ? v : def;
}

/* microsecondi: prodotto a 64 bit, o si va in overflow (trappola gia' pagata) */
static ULONG now_us(void)
{
    struct EClockVal ev;
    static ULONG hz = 0;
    unsigned long long t;

    if (!hz) hz = ReadEClock(&ev);
    ReadEClock(&ev);
    t = ((unsigned long long)ev.ev_hi << 32) | ev.ev_lo;
    return (ULONG)((t * 1000000ULL) / (hz ? hz : 1));
}

/* riferimento scritto a mano: un pixel per volta, dalla palette ai piani */
static void riferimento_565(UBYTE *plane[8], ULONG rowbytes, int depth, int w, int h,
                            UWORD *dst, const UWORD *pal)
{
    int x, y, pl;

    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            ULONG idx = 0;

            for (pl = 0; pl < depth; pl++)
                if (plane[pl][(ULONG)y * rowbytes + (x >> 3)] & (0x80 >> (x & 7)))
                    idx |= 1UL << pl;
            dst[(ULONG)y * w + x] = pal[idx];
        }
}

int main(void)
{
    struct MsgPort *port = NULL;
    struct timerequest *io = NULL;
    int w, h, depth = 8, pl, x, y;
    ULONG rowbytes, plane_size, px, t0, t1;
    UBYTE *plane[8], *idx1 = NULL, *idx8 = NULL, cmap[256*3];
    UWORD *r565 = NULL, *m565 = NULL, *p565 = NULL, pal[256];
    int esito = 0;

    read_args();
    w = (int)argnum(0, 640);
    h = (int)argnum(1, 512);

    port = CreateMsgPort();
    if (port) io = (struct timerequest *)CreateIORequest(port, sizeof(struct timerequest));
    if (!io || OpenDevice((STRPTR)TIMERNAME, UNIT_MICROHZ, (struct IORequest *)io, 0)) {
        put("timer.device non disponibile\n");
        return 5;
    }
    TimerBase = io->tr_node.io_Device;

    rowbytes   = ((ULONG)w + 15) & ~15UL;
    plane_size = rowbytes * (ULONG)h;
    px         = (ULONG)w * (ULONG)h;

    for (pl = 0; pl < 8; pl++) {
        if (!(plane[pl] = AllocMem(plane_size, MEMF_PUBLIC | MEMF_CLEAR))) {
            put("memoria insufficiente per i piani\n"); return 10;
        }
        /* dati finti ma veri: schema diverso per piano, cosi' gli indici
           coprono tutti i 256 valori */
        for (y = 0; y < h; y++) {
            UBYTE *r = plane[pl] + (ULONG)y * rowbytes;

            for (x = 0; x < w; x += 8) r[x >> 3] = (UBYTE)((x * 7 + y * 13 + pl * 37) >> 1);
        }
    }

    idx1 = AllocMem(px, MEMF_PUBLIC);
    idx8 = AllocMem(px, MEMF_PUBLIC);
    r565 = AllocMem(px * 2, MEMF_PUBLIC);
    m565 = AllocMem(px * 2, MEMF_PUBLIC);
    p565 = AllocMem(px * 2, MEMF_PUBLIC);
    if (!idx1 || !idx8 || !r565 || !m565 || !p565) { put("memoria insufficiente\n"); return 10; }

    for (pl = 0; pl < 256; pl++) {                      /* palette a caso ma fissa */
        cmap[pl*3+0] = (UBYTE)(pl * 3);
        cmap[pl*3+1] = (UBYTE)(255 - pl);
        cmap[pl*3+2] = (UBYTE)(pl * 7);
    }
    chunky_pal565(cmap, 256, pal, 1);

    put("immagine "); putn(w); put("x"); putn(h); put("x"); putn(depth);
    put("  ("); putn((long)px); put(" pixel)\n");

    t0 = now_us(); chunky_1px(plane, rowbytes, depth, w, h, idx1); t1 = now_us();
    put("  1px  -> indici   "); putn((long)(t1 - t0)); put(" us\n");

    t0 = now_us(); chunky_8px(plane, rowbytes, depth, w, h, idx8); t1 = now_us();
    put("  8px  -> indici   "); putn((long)(t1 - t0)); put(" us");
    if (memcmp(idx1, idx8, px)) { put("   DIVERSI dal riferimento!\n"); esito = 1; }
    else put("   (identici al riferimento)\n");

    t0 = now_us(); chunky_indici_565(idx8, m565, px, pal); t1 = now_us();
    put("  indici -> RGB565  "); putn((long)(t1 - t0)); put(" us");
    riferimento_565(plane, rowbytes, depth, w, h, r565, pal);
    if (memcmp(r565, m565, px * 2)) { put("   DIVERSI dal riferimento!\n"); esito = 1; }
    else put("   (identici al riferimento)\n");

    t0 = now_us();
    for (y = 0; y < h; y++)
        chunky_riga_565(plane, rowbytes, depth, w, y, p565 + (ULONG)y * w, pal);
    t1 = now_us();
    put("  piani -> RGB565   "); putn((long)(t1 - t0)); put(" us");
    if (memcmp(r565, p565, px * 2)) { put("   DIVERSI dal riferimento!\n"); esito = 1; }
    else {
        unsigned long mp = (t1 - t0) ? (unsigned long)(px / (t1 - t0)) : 0;

        put("   (identici al riferimento, "); putn((long)mp); put(" Mpixel/s)\n");
    }

    put(esito ? "ESITO: DIVERSITA' TROVATA\n" : "ESITO: tutte le varianti concordano\n");

    if (idx1) FreeMem(idx1, px);
    if (idx8) FreeMem(idx8, px);
    if (r565) FreeMem(r565, px * 2);
    if (m565) FreeMem(m565, px * 2);
    if (p565) FreeMem(p565, px * 2);
    for (pl = 0; pl < 8; pl++) FreeMem(plane[pl], plane_size);
    CloseDevice((struct IORequest *)io);
    DeleteIORequest((struct IORequest *)io);
    DeleteMsgPort(port);
    return esito;
}
