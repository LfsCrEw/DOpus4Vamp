/* piptest.c - PORT ADDITION (11/11/26)
 *
 * Sonda di SAGA PiP sul Workbench vero: disegna un pannello RGB565
 * sovrapposto allo schermo, con un foro centrale che lascia vedere il desktop
 * (trasparenza viva via chiave $F81F) e una barra che scorre, cosi' si vede
 * subito se il rettangolo e' vivo, dove si trova e a che ritmo gira.
 *
 *   PiPTest [secondi] [x] [y] [larghezza] [altezza]
 *
 * Predefiniti: 8 secondi, in basso al centro, 512x128.
 * Ctrl-C (o fine tempo) chiude e spegne il DMA: lo schermo resta pulito.
 *
 * Perche' serve: i registri PiP sono write-only, quindi "sembra giusto" non
 * vale. Qui si misura (frame e ms per frame) e si guarda (pannello + foro).
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <devices/timer.h>
#include <graphics/gfx.h>
#include <graphics/gfxbase.h>
#include <intuition/intuitionbase.h>
#include <intuition/screens.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include <proto/timer.h>
#include <string.h>
#include <stdlib.h>

#include "port/pip.h"

struct IntuitionBase *IntuitionBase;
struct GfxBase       *GfxBase;
struct Device        *TimerBase;

static char  argbuf[200];
static int   argofs, nargs;
static char *args[8];

static void put(const char *s) { if (s && s[0]) Write(Output(), (APTR)s, strlen(s)); }

/* ms dall'orologio DOS (50 tick/s): basta per un limite di tempo, e non
   dipende da timer.device ne' dal contatore a 32 bit dell'EClock. */
static ULONG ds_ms_now(void)
{
    struct DateStamp d;

    DateStamp(&d);
    return ((ULONG)d.ds_Minute * 60UL + (ULONG)d.ds_Tick / 50UL) * 1000UL
         + ((ULONG)d.ds_Tick % 50UL) * 20UL;
}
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
    while (*p && nargs < 8) {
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
    if (*s == '-') return def;
    while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0');
    return v ? v : def;
}

/* RGB565 */
#define RGB(r,g,b)  ((UWORD)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | (((b) & 0xF8) >> 3)))

static void disegna(UBYTE *dst, ULONG stride, int w, int h, int fase)
{
    int x, y;
    int raggio = (h / 2) - 6;
    int cx = w - raggio - 14;
    int cy = h / 2;
    int barra = (fase * 12) % (w - 24);

    for (y = 0; y < h; y++) {
        UWORD *riga = (UWORD *)(dst + (ULONG)y * stride);
        int base = 40 + (y * 90) / (h > 1 ? h - 1 : 1);
        int gr = 10 + base / 6;
        int gg = 30 + base / 3;
        int gb = 70 + base / 2;

        if (gr > 255) gr = 255;
        if (gg > 255) gg = 255;
        if (gb > 255) gb = 255;

        for (x = 0; x < w; x++) {
            int lato = 10;                         /* angoli arrotondati */
            int dentro = 1;

            if (x < lato && y < lato && (lato - x) * (lato - x) + (lato - y) * (lato - y) > lato * lato)
                dentro = 0;
            else if (x >= w - lato && y < lato && (x - (w - lato - 1)) * (x - (w - lato - 1)) + (lato - y) * (lato - y) > lato * lato)
                dentro = 0;
            else if (x < lato && y >= h - lato && (lato - x) * (lato - x) + (y - (h - lato - 1)) * (y - (h - lato - 1)) > lato * lato)
                dentro = 0;
            else if (x >= w - lato && y >= h - lato && (x - (w - lato - 1)) * (x - (w - lato - 1)) + (y - (h - lato - 1)) * (y - (h - lato - 1)) > lato * lato)
                dentro = 0;

            if (!dentro) { riga[x] = PIP_CHIAVE; continue; }

            /* foro tondo: qui si vede il desktop, non una copia */
            {
                int dx = x - cx, dy = y - cy;
                if (dx * dx + dy * dy <= raggio * raggio) { riga[x] = PIP_CHIAVE; continue; }
            }

            if (x == 1 || y == 1 || x == w - 2 || y == h - 2) { riga[x] = RGB(200, 220, 255); continue; }

            /* vetro: gradiente verticale + barra che scorre
             * (niente divisioni per pixel: su 68020 costano piu' del PiP) */
            if (x > barra + 8 && x < barra + 22) {
                riga[x] = RGB(235, 245, 255);
            }
            else if (((x + y + fase) & 15) == 0) {
                int r = gr + 12, g = gg + 12, b = gb + 12;

                if (r > 255) r = 255;
                if (g > 255) g = 255;
                if (b > 255) b = 255;
                riga[x] = RGB(r, g, b);
            }
            else riga[x] = RGB(gr, gg, gb);
        }
    }
}

int main(void)
{
    struct Screen *scr;
    int secondi, x, y, w, h, fase = 0, rc = 0;
    long frame = 0, avvii = 0;
    ULONG t_inizio = 0;
    char buf[16];
    LONG n;

    read_args();
    secondi = (int)argnum(0, 8);

    IntuitionBase = (struct IntuitionBase *)OpenLibrary((STRPTR)"intuition.library", 39);
    GfxBase       = (struct GfxBase *)OpenLibrary((STRPTR)"graphics.library", 39);
    if (!IntuitionBase || !GfxBase) { put("mancano intuition/graphics\n"); goto fine; }

    scr = LockPubScreen(NULL);
    if (!scr) { put("nessuno schermo pubblico\n"); rc = 5; goto fine; }

    w = (int)argnum(3, 512);
    h = (int)argnum(4, 128);
    x = (int)argnum(1, (scr->Width - w) / 2);
    y = (int)argnum(2, scr->Height - h - 48);

    /* correzione fine: ENV:DOpusPiPX / DOpusPiPY (predefiniti +16 / -1) */
    {
        int ox = 16, oy = -1;

        n = GetVar((STRPTR)"DOpusPiPX", (STRPTR)buf, sizeof(buf) - 1, 0);
        if (n > 0) { buf[n] = 0; ox = (int)atoi(buf); }
        n = GetVar((STRPTR)"DOpusPiPY", (STRPTR)buf, sizeof(buf) - 1, 0);
        if (n > 0) { buf[n] = 0; oy = (int)atoi(buf); }
        pip_offsets(ox, oy);
    }

    put("schermo "); putn(scr->Width); put("x"); putn(scr->Height);
    put("x"); putn(GetBitMapAttr(scr->RastPort.BitMap, BMA_DEPTH));
    put(", rettangolo "); putn(x); put(","); putn(y);
    put(" "); putn(w); put("x"); putn(h); put("\n");

    t_inizio = ds_ms_now();

    if (!pip_open(scr, PIP_UNIT2, x, y, w, h)) {
        put("PiP non apribile: "); put(pip_errore()); put("\n"); rc = 20; goto fine;
    }
    put("core "); putn(pip_core()); put(", unita' PiP2 presa, stride "); putn((long)pip_stride());
    put(" byte\nCtrl-C per fermare.\n");

    for (;;) {
        UBYTE *dst = pip_back();

        if (!dst) break;
        disegna(dst, pip_stride(), w, h, fase);
        if (!pip_present()) { put("present rifiutata\n"); break; }
        fase++;
        frame++;

        if (SetSignal(0, SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C) { put("stop: Ctrl-C\n"); break; }
        /* limite di tempo con DateStamp (50 tick/s): l'orologio DOS non ha
           sorprese di wrap, l'EClock si e' gia' mangiato un limite qui */
        if (((avvii++ & 7) == 0) && ds_ms_now() - t_inizio >= (ULONG)secondi * 1000UL) break;
    }

    {
        ULONG ms = ds_ms_now() - t_inizio;

        put("frame "); putn(frame);
        put(" in "); putn((long)ms); put(" ms -> ");
        putn(frame ? (long)((ms * 1000UL) / (ULONG)frame) : 0); put(" us/frame\n");
    }

fine:
    pip_close();
    if (scr) UnlockPubScreen(NULL, scr);
    if (GfxBase) CloseLibrary((struct Library *)GfxBase);
    if (IntuitionBase) CloseLibrary((struct Library *)IntuitionBase);
    return rc;
}
