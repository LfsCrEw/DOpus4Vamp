/* wavplay.c - PORT ADDITION (11/11/26)
 *
 * Player da shell per WAV, con il NOSTRO motore audio (Program/ahiaudio.c):
 * lo stesso codice che usa DOpus per PLAY e che il Vampire Center usa per i
 * suoi test. Serve perche' i player del 1999 (Play16) hanno un supporto AHI
 * che su questa macchina non suona, mentre questo si'.
 *
 *   WavPlay <file.wav>
 *
 * Apre ahi.device solo per il tempo del suono e lo richiude subito: non tiene
 * il canale occupato per gli altri programmi.
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <string.h>
#include "vloc.h"
/* PORT 1.1 (26/11/26): numero di versione per il comando Version */
static const char vamp_ver[] __attribute__((used)) = "$VER: WavPlay 1.1 (26.11.2026)";


extern int  ahi_open(void);
extern void ahi_close(void);
extern int  ahi_wav_play(UBYTE *file, ULONG len);
extern int  ahi_wav_play_file(const char *path, int loop);
extern int  ahi_finished(void);
extern int  ahi_unit_used(void);
extern ULONG ahi_last_ms;
extern ULONG ahi_last_atteso;
extern LONG  ahi_last_error;
extern void TraceInit(const char *nome);

#define MAXARGS 4

static char  argbuf[300];
static int   argofs;
static char *args[MAXARGS];
static int   nargs;

static void put(const char *s) { if (s && s[0]) Write(Output(), (APTR)s, strlen(s)); }

/* numeri senza lsprintf (non e' nel link dei tool: vedi AGENTS.md) */
static void putn(long v)
{
    char t[14];
    int i = 0;
    unsigned long u;
    char neg = 0;

    if (v < 0) { neg = 1; u = (unsigned long)(-(v + 1)) + 1UL; }
    else u = (unsigned long)v;
    do { t[i++] = (char)('0' + (int)(u % 10UL)); u /= 10UL; } while (u);
    if (neg) put("-");
    while (i) { char c[2]; c[0] = t[--i]; c[1] = 0; put(c); }
}

static void read_args(void)
{
    char *p;

    nargs = 0; argofs = 0;
    if (!(p = (char *)GetArgStr())) return;
    while (*p && nargs < MAXARGS) {
        int start;

        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
        if (!*p) break;
        start = argofs;
        if (*p == '"') {
            ++p;
            while (*p && *p != '"' && argofs < (int)sizeof(argbuf) - 2) argbuf[argofs++] = *p++;
            if (*p == '"') ++p;
        }
        else while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n'
                    && argofs < (int)sizeof(argbuf) - 2)
            argbuf[argofs++] = *p++;
        argbuf[argofs++] = 0;
        args[nargs++] = &argbuf[start];
    }
}

int main(void)
{
    BPTR f;
    long size;
    int ok;

    TraceInit("wavplay");

    read_args();
    if (nargs < 1 || !args[0]) {
        put(S(VS_WP_USAGE));
        return(10);
    }
    if (!(f = Open((CONST_STRPTR)args[0], MODE_OLDFILE))) {
        put(S(VS_WP_NOOPEN)); put(args[0]); put("\n");
        return(20);
    }
    Seek(f, 0, OFFSET_END);
    size = Seek(f, 0, OFFSET_BEGINNING);
    Seek(f, 0, OFFSET_BEGINNING);

    Close(f);
    if (size < 45) { put(S(VS_WP_SHORT)); return(20); }

    if (!ahi_open()) {
        put(S(VS_WP_NOAHI));
        return(30);
    }

    /* PORT (11/11/26 sera): streaming, come in DOpus: il file NON si legge
       tutto prima di suonare. Ctrl-C lo ferma. */
    ok = ahi_wav_play_file(args[0], 0);
    if (ok != 1) {
        extern char ahi_wav_motivo[];

        ahi_close();
        if (ok == 0) put(S(VS_W_NOTWAV));
        else put(ahi_wav_motivo);
        put("\n");
        return(30);
    }

    /* ahi_wav_play() attende gia' la fine del suono: qui si stampa la misura.
     * Se "in ... ms" e' molto minore di "attesi", la richiesta e' stata
     * troncata (ed e' un difetto); se coincide, il suono e' completo. */
    put(S(VS_WP_PLAYED));  putn((long)ahi_last_ms);
    put(S(VS_WP_EXPECT)); putn((long)ahi_last_atteso);
    put(S(VS_WP_ERROR)); putn((long)ahi_last_error);
    put(S(VS_WP_UNIT));  putn((long)ahi_unit_used());
    put("\n");

    ahi_close();                    /* libera il canale subito */
    put(S(VS_WP_END));
    vloc_chiudi();
    return(0);
}
