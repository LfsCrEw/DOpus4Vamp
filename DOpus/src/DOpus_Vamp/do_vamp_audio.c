/* do_vamp_audio.c - PORT ADDITION: prove audio del Vampire Center
 *
 * Tre prove, tutte descrivibili a orecchio:
 *
 *   TONO      un solo tono da 1 s (1000 Hz): il test piu' facile.
 *             Fischio pulito = formato giusto; raschio = formato sbagliato.
 *   ARPEGGIO  tre note LENTE (La4 440, Do#5 554, Mi5 659), 450 ms ciascuna
 *             separate da 40 ms di silenzio: si devono contare.
 *   8 BIT     la strada che usa DOpus oggi (audio.device), per confronto.
 *
 * Sequenza dei registri SAGA, copiata da 5-TinyBeatbox.s (_PlayAudio):
 *
 *   move.l a0,(a1)      AUDxL   = campione
 *   move.l d0,$4(a1)    AUDxLEN = LONG a +4 (occupa anche il +6 classico)
 *   move.w d2,$8(a1)    AUDxVOL
 *   move.w #80,$c(a1)   AUDxPER = periodo a +$C   <-- NON a +6 come Paula
 *   move.w #3,$a(a1)    AUDxCTRL = 16 bit mono, una volta sola
 *   DMACON = $8200 | (1<<canale)
 *
 * Difetti gia' pagati qui (9/11):
 *  - periodo scritto a +6 invece che a +$C -> DMA a casaccio ("mix di rumori");
 *  - tre note in 400 ms -> percepite come un glissando ("impastate");
 *  - lettura dei registri AUDxL (sola scrittura) usata come prova: non prova nulla.
 *
 * Aritmetica intera: nessuna dipendenza dalla FPU.
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <devices/audio.h>
#include <devices/timer.h>
#include <hardware/custom.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/timer.h>
#include <stdio.h>
#include <string.h>
#include "do_vamp_audio.h"
#include "do_vamp_ahi.h"
#include "trace.h"
#include "vloc.h"
#include "arnecanali.h"   /* PORT 1.1.1: registro comune dei canali */
#include "vampid.h"    /* PORT (13/11/26) */     /* PORT: testi localizzati (dopus4_vamp.catalog) */

#define CUSTOM      ((volatile struct Custom *)0x00DFF000)
/* Base dei canali audio SAGA: l'esempio 5-TinyBeatbox usa $DFF400 (AUD0L),
   NON $DFF0A0 (blocco Paula classico). Gli offset interni sono identici:
   +0 ptr, +4 len, +8 vol, +$A ctrl, +$C per. Scrivendo sul blocco classico il
   suono usciva instabile ("si sente e non si sente", crepitio). */
#define AUDIO_BASE  ((volatile UBYTE *)0x00DFF400)
#define POTGOR_ADDR ((volatile UWORD *)0x00DFF016)
#define DMACONR     ((volatile UWORD *)0x00DFF002)

#define RATE        44100
#define NSAMPLES    ((RATE*16)/10)      /* 70560 = 1,6 s di spazio */

/* durate in campioni */
#define LEN_NOTA    ((RATE*45)/100)     /* 450 ms */
#define GAP_NOTA    ((RATE*4)/100)      /*  40 ms di silenzio */
#define LEN_TONO    (RATE)              /*   1 s   */

/* Riempimento in assembler (vampaudio.asm): sequenza identica all'esempio. */
extern void aud_play_saga(void *buf, ULONG pairs, UWORD vol, UWORD per);
extern void aud_play_saga_st(void *buf, ULONG pairs, UWORD vol, UWORD per);
extern void aud_stop_saga(void);

/* imposta e avvia il canale 0 sul blocco SAGA.
   Ordine come _PlayAudio: ptr, len, vol, PER, CTRL (il controllo per ULTIMO). */

/* PORT (11/11/26): IL PERCORSO SAGA DIRETTO E' SPENTO DI DEFAULT.
 *
 * Scrivere i registri AUDx di compatibilita' ($DFF4xx) non e' come chiedere
 * un canale ad AHI: quei registri sono UNO SOLO per tutta la macchina e il
 * driver AHI li usa per conto suo. Toccarli mentre suona qualcos'altro (un
 * player MP3, un lettore di moduli, un gioco) TAGLIA quel flusso.
 * Quindi: il motore vero e' AHI (convive, apre e chiude per la durata del
 * suono); il SAGA diretto resta come esperimento, e solo se lo chiedi tu con
 * ENV:DOpusAudioSAGA = 1.
 */
static int saga_diretto_permesso(void)
{
    char buf[8];
    LONG n;

    n = GetVar((CONST_STRPTR)"DOpusAudioSAGA", (STRPTR)buf, sizeof(buf) - 1, 0);
    if (n >= 0) { buf[n] = 0; return (buf[0] == '1'); }
    return(0);
}

static void aud0_avvia(WORD *buf, ULONG pairs, UWORD vol, UWORD per)
{
    aud_play_saga((void *)buf, pairs, vol, per);
}

/* TimerBase e' aperto da misura.c (timer.device, UNIT_MICROHZ) */
extern struct Device *TimerBase;

static BYTE  *buf8  = NULL;
static WORD  *buf16 = NULL;
static WORD  *buf16s = NULL;   /* stereo interleaved L/R (come Arne) */
static int    saga  = -1;
static ULONG  suonati = 0;              /* campioni validi nell'ultima generazione */

char a_mem[160], a_esito8[160], a_esito16[160];

/* ---------------------------------------------------------------- tempo */

static ULONG ek_freq = 0;

static ULONG now_ticks(void)
{
    struct EClockVal e;

    if (!TimerBase) return 0;
    ek_freq = ReadEClock(&e);
    return (ULONG)e.ev_lo;
}

static ULONG dms(ULONG delta)
{
    ULONG per;

    if (!ek_freq) return 0;
    per = ek_freq / 10000UL;
    if (!per) per = 1;
    return delta / per;
}

/* ------------------------------------------------------------------ AHI */
/* Sul V4SA l'audio che FUNZIONA passa da ahi.device (driver "Arne AHI",
 * 16 bit). audio.device qui non accende nessun canale e i registri SAGA
 * diretti danno esito instabile: la strada provata e' questa
 * (fonte: Work:Coding/WatchDisk/WatchDisk_audio.h). */
/* PORT (11/11/26) - MOTORE UNICO.
 *
 * Qui c'era una COPIA dell'apertura di ahi.device e della SendIO/WaitIO: la
 * stessa roba che sta in Program/ahiaudio.c (quella che usa DOpus per PLAY).
 * Due copie = due comportamenti da tenere allineati a mano. Ora il modulo
 * chiama lo STESSO motore: se il centro suona, suona anche PLAY.
 *
 * Questo file tiene solo cio' che e' suo: la generazione dei campioni
 * (tono, arpeggio, silenzio) e l'interfaccia della pagina Audio.
 */
extern int  ahi_open(void);
extern void ahi_close(void);
extern int  ahi_play_typed(APTR data, ULONG len, ULONG rate, UWORD vol, ULONG tipo);
extern int  ahi_finished(void);

static int ahi_init(void)  { return ahi_open(); }
static void ahi_fine(void) { ahi_close(); }

/* suona e aspetta la fine; ritorna i decimi di ms impiegati */
static ULONG ahi_suona(APTR data, ULONG len, ULONG rate, UWORD vol, ULONG tipo)
{
    ULONG t0, t1;

    if (!ahi_open() || !data || !len) return 0;

    t0 = now_ticks();
    if (!ahi_play_typed(data, len, rate, vol, tipo)) {
        TraceLine("audio: ahi_play_typed FALLITA");
        return 0;
    }
    /* attesa "muta": il modulo e' un processo suo, non c'e' una finestra
       DOpus da servire mentre suona -> si polla ahi_finished(). */
    {
        int k = 0;
        while (!ahi_finished()) {
            Delay(1);
            if (audio_durante && !(++k % 5)) audio_durante();   /* PORT 1.1.1 */
        }
    }
    ahi_close();          /* libera il canale per gli altri programmi */
    t1 = now_ticks();

    return dms(t1 - t0);
}

/* --------------------------------------------------------- generazione */

/* una nota: triangolo, inviluppo del 5% in salita e in discesa */
static void nota(int freq, int amp, ULONG start, ULONG len)
{
    long ph = 0;
    long inc = ((long)freq * 65536L) / RATE;
    ULONG i;

    for (i = 0; i < len; i++) {
        long t, v, s16;
        ULONG idx = start + i;

        if (idx >= NSAMPLES) break;

        ph = (ph + inc) & 0xFFFF;
        t = ph;
        if (t >= 32768) t = 65535 - t;
        v = t - 16384;
        s16 = (v * amp) / 100;

        if (i < len / 20)              s16 = s16 * (long)i / (long)(len / 20);
        else if (i > len - len / 20)   s16 = s16 * (long)(len - i) / (long)(len / 20);

        buf16[idx] = (WORD)s16;
        buf8[idx]  = (BYTE)(s16 / 256);
    }
}

static void silenzio(void)
{
    memset(buf16, 0, NSAMPLES * 2);
    memset(buf8,  0, NSAMPLES);
}

/* tre note lente che salgono, con silenzio in mezzo */
static void genera_arpeggio(int amp)
{
    ULONG pos;

    silenzio();
    pos = 0;
    nota(440, amp, pos, LEN_NOTA); pos += LEN_NOTA + GAP_NOTA;   /* La4  */
    nota(554, amp, pos, LEN_NOTA); pos += LEN_NOTA + GAP_NOTA;   /* Do#5 */
    nota(659, amp, pos, LEN_NOTA); pos += LEN_NOTA;              /* Mi5  */
    suonati = pos;
}

/* un solo tono lungo: il test piu' facile da giudicare */
static void genera_tono(int amp, int freq)
{
    silenzio();
    nota(freq, amp, 0, LEN_TONO);
    suonati = LEN_TONO;
}

/* ----------------------------------------------------------------- init */

/* Rilevamento SAGA come gli esempi Apollo V4:
 *   move.w POTGOR,d0 / andi.w #$fe,d0 / beq .quit
 * MISURATO su questa V4SA: POTGOR = 0x5502, cioe' bit 0 = 0 ma gli altri bit
 * valorizzati -> con la maschera $FE il test dice SAGA. Testare solo il bit 0
 * dava "Paula" per sbaglio. Secondo segnale indipendente: card Apollo 1..7
 * nel registro VAMP ($DFF3FC).
 */
/* PORT (13/11/26): SAGA c'e' solo su un Vampire: controllo unico
   (port/vampid.h). Prima bastava POTGOR, che su un Amiga classico/PiStorm
   cambia con i tasti del mouse e poteva far credere che SAGA ci fosse. */
int audio_saga(void)
{
    if (saga < 0) saga = vamp_rilevato(NULL) ? 1 : 0;
    return saga;
}

/* PORT 1.1.1 (29/11/26): mentre una prova suona, la pagina Audio vuole
   ridisegnare la mappa dei canali (se no il LED si vede solo a suono finito).
   Il modulo imposta audio_durante; qui lo si chiama ogni ~100 ms. */
void (*audio_durante)(void) = NULL;

static void aspetta(ULONG ticks)          /* come Delay, ma con la mappa viva */
{
    while (ticks) {
        ULONG t = ticks > 5 ? 5 : ticks;
        Delay(t);
        ticks -= t;
        if (audio_durante) audio_durante();
    }
}

/* Alloca SOTTO i 16 MB, perche' il DMA audio indirizza 24 bit.
   MISURATO: la stessa allocazione con MEMF_CHIP ha dato 0x00021A88 (138 KB, il
   suono usciva) e altre volte 0x0702CA10 (117 MB, suono instabile o assente).
   Quindi non ci si fida dell'indirizzo: se non e' basso si libera e si chiede
   un indirizzo preciso con AllocAbs. */
static void *alloc_basso(ULONG size)
{
    void *p = AllocMem(size, MEMF_CHIP | MEMF_CLEAR);
    ULONG a;

    if (p && ((ULONG)p >> 24) == 0) return p;      /* sotto 16 MB: va bene */
    if (p) FreeMem(p, size);

    for (a = 0x00400000; a >= 0x00010000; a -= 0x10000UL) {
        if ((p = AllocAbs(size, (APTR)a)) != NULL) {
            memset(p, 0, size);
            return p;
        }
    }
    return NULL;
}

void audio_init(void)
{
    saga = -1;
    (void)audio_saga();

    /* stato audio pulito: canale SAGA fermo e pausa di assestamento */
    /* PORT (11/11/26): qui si chiamava aud_stop_saga() e si apriva ahi.device
     * tenendolo aperto: la prima cosa TAGLIAVA il flusso di un altro programma,
     * la seconda gli impediva di aprire il canale. Entrambe via. per tutta la
     * vita del modulo: mentre il centro era aperto, un altro programma (Play16
     * di sistema) non trovava piu' il canale. Ora ahi.device si apre SOLO
     * mentre si suona e si chiude subito dopo (vedi ahi_suona). */

    buf16  = (WORD *)alloc_basso(NSAMPLES * 2);
    buf16s = (WORD *)alloc_basso(NSAMPLES * 4);   /* L,R per campione */
    buf8  = (BYTE *)alloc_basso(NSAMPLES);

    if (!buf8 || !buf16) {
        sprintf(a_mem, S(VS_A_NOMEM));
        if (buf8)  { FreeMem(buf8,  NSAMPLES);     buf8  = NULL; }
        if (buf16)  { FreeMem(buf16,  NSAMPLES * 2); buf16  = NULL; }
    if (buf16s) { FreeMem(buf16s, NSAMPLES * 4); buf16s = NULL; }
    }
    else
        sprintf(a_mem, S(VS_A_BUF),
                (long)(ULONG)buf16, (long)(NSAMPLES / 1024),
                (long)((NSAMPLES * 2) / 1024), (long)NSAMPLES, (long)RATE);

    {   char tb4[120];
        sprintf(tb4, "audio: buffer 16 bit a %08lx, 8 bit a %08lx (%s 16 MB)",
                (long)(ULONG)buf16, (long)(ULONG)buf8,
                ((ULONG)buf16 >> 24) ? "SOPRA" : "sotto");
        TraceLine(tb4);
    }
    sprintf(a_esito8,  S(VS_A_8NOTYET));
    sprintf(a_esito16, S(VS_A_16NOTYET));

    TraceLine(saga ? "audio: POTGOR dice SAGA (Arne)" : "audio: POTGOR dice Paula");
    {   /* indirizzi VERI dei registri che uso: attesi 0A0, 0A4, 0A8, 0AA, 0AC */
        char tb3[150];
        sprintf(tb3, "audio: AUD0 ptr=%08lx len=%08lx per=%08lx vol=%08lx dat=%08lx pad=%08lx",
                (long)(ULONG)&CUSTOM->aud[0].ac_ptr,
                (long)(ULONG)&CUSTOM->aud[0].ac_len,
                (long)(ULONG)&CUSTOM->aud[0].ac_per,
                (long)(ULONG)&CUSTOM->aud[0].ac_vol,
                (long)(ULONG)&CUSTOM->aud[0].ac_dat,
                (long)(ULONG)&CUSTOM->aud[0].ac_pad[0]);
        TraceLine(tb3);
    }
}

void audio_fine(void)
{
    ahi_fine();
    if (buf8)  { FreeMem(buf8,  NSAMPLES);     buf8  = NULL; }
    if (buf16)  { FreeMem(buf16,  NSAMPLES * 2); buf16  = NULL; }
    if (buf16s) { FreeMem(buf16s, NSAMPLES * 4); buf16s = NULL; }
}

const char *audio_info(void)
{
    static char info[140];

    sprintf(info, "Chipset: %s  (POTGOR=%04lx & FE=%04lx, card %ld)",
            audio_saga() ? "SAGA / Arne" : S(VS_A_PAULA),
            (long)*POTGOR_ADDR, (long)(*POTGOR_ADDR & 0xFE),
            (long)((*(volatile UWORD *)0x00DFF3FC >> 8) & 0xFF));
    return info;
}


/* ------------------------------------------- PORT 1.1: righe separate */
const char *audio_chipset(void)
{
    return audio_saga() ? "SAGA / Arne" : S(VS_A_PAULA);
}

const char *audio_registri(void)
{
    static char r[80];

    sprintf(r, "POTGOR %04lx   card %ld",
            (long)*POTGOR_ADDR,
            (long)((*(volatile UWORD *)0x00DFF3FC >> 8) & 0xFF));
    return r;
}

static ULONG be32(UBYTE *p) { return ((ULONG)p[0]<<24)|((ULONG)p[1]<<16)|((ULONG)p[2]<<8)|p[3]; }

/* nome del modo AHI cercato nei file DEVS:AudioModes (chunk AUDM: lista di
   tag; 0x80000064 = AHIDB_AudioID, 0x8000806D = AHIDB_Name, valore =
   distanza del nome dall'inizio dei dati del chunk) */
static int nome_modo(ULONG id, char *out, int max)
{
    struct FileInfoBlock *fib;
    BPTR dl, f;
    UBYTE *b;
    int trovato = 0;

    if (!(fib = AllocDosObject(DOS_FIB, NULL))) return 0;
    if (!(b = AllocVec(8192, MEMF_ANY))) { FreeDosObject(DOS_FIB, fib); return 0; }
    if ((dl = Lock((CONST_STRPTR)"DEVS:AudioModes", ACCESS_READ))) {
        if (Examine(dl, fib)) {
            while (!trovato && ExNext(dl, fib)) {
                char path[160];
                LONG n, i;

                if (fib->fib_DirEntryType > 0) continue;
                strcpy(path, "DEVS:AudioModes/");
                strncat(path, (char *)fib->fib_FileName, 100);
                if (!(f = Open((CONST_STRPTR)path, MODE_OLDFILE))) continue;
                n = Read(f, b, 8192);
                Close(f);
                for (i = 12; i + 8 < n && !trovato; ) {
                    ULONG len = be32(b + i + 4);
                    if (b[i]=='A' && b[i+1]=='U' && b[i+2]=='D' && b[i+3]=='M') {
                        UBYTE *d = b + i + 8;
                        ULONG k, mid = 0xFFFFFFFF, off = 0;
                        for (k = 0; k + 8 <= len; k += 8) {
                            ULONG t = be32(d + k), v = be32(d + k + 4);
                            if (t == 0) break;
                            if (t == 0x80000064UL) mid = v;
                            if (t == 0x8000806DUL) off = v;
                        }
                        if (mid == id && off && off < len) {
                            int j;
                            for (j = 0; j < max - 1 && d[off + j] && off + j < len; j++)
                                out[j] = (char)d[off + j];
                            out[j] = 0;
                            trovato = 1;
                        }
                    }
                    i += 8 + len + (len & 1);
                }
            }
        }
        UnLock(dl);
    }
    FreeVec(b);
    FreeDosObject(DOS_FIB, fib);
    return trovato;
}

/* modo e frequenza dell'unita' 0 (quella che usano PLAY e queste prove),
   letti da ENV:Sys/ahi.prefs. Ritorna 1 se la qualita' e' bassa per un
   Vampire (non ARNE o meno di 22050 Hz): sul 3.9 del 25/11/26 era
   "Paula: Fast 8 bit mono" a 8000 Hz e le prove facevano rumore. */
int audio_ahi_unita0(char *out, int max)
{
    UBYTE b[1024];
    BPTR f;
    LONG n, i;
    char nome[80];

    out[0] = 0;
    if (!(f = Open((CONST_STRPTR)"ENV:Sys/ahi.prefs", MODE_OLDFILE))) {
        strncpy(out, S(VS_AHI_NOPREFS), max - 1); out[max - 1] = 0;
        return 0;
    }
    n = Read(f, b, sizeof(b));
    Close(f);
    for (i = 12; i + 8 < n; ) {
        ULONG len = be32(b + i + 4);
        if (b[i]=='A' && b[i+1]=='H' && b[i+2]=='I' && b[i+3]=='U' && i + 20 <= n && b[i+8] == 0) {
            ULONG modo = be32(b + i + 12), hz = be32(b + i + 16);
            if (!nome_modo(modo, nome, sizeof(nome))) sprintf(nome, "0x%08lx", (unsigned long)modo);
            else { char *q = strstr(nome, " ("); if (q) *q = 0; }   /* senza "(32 bit mixing/HiFi)" */
            sprintf(out, S(VS_AHI_MODE), nome, (unsigned long)hz);
            return (audio_saga() && (strncmp(nome, "ARNE", 4) != 0 || hz < 22050)) ? 1 : 0;
        }
        i += 8 + len + (len & 1);
    }
    strncpy(out, S(VS_AHI_NOPREFS), max - 1); out[max - 1] = 0;
    return 0;
}

/* ------------------------------------------------------- prova 8 bit */

static const char *prova8(void)
{
    ULONG d;

    if (!buf8) return S(VS_A_8NOBUF);

    genera_arpeggio(80);
    CacheClearE((APTR)buf8, suonati, CACRF_ClearD);

    if (!ahi_init()) {
        sprintf(a_esito8, S(VS_A_8NOAHI));
        TraceLine(a_esito8);
        return a_esito8;
    }
    d = ahi_suona((APTR)buf8, suonati, RATE, 64, AHIST_M8S);

    sprintf(a_esito8, S(VS_A_8RES),
            (long)RATE, (long)suonati,
            (unsigned long)(d / 10), (unsigned long)(d % 10));
    TraceLine(a_esito8);
    return a_esito8;
}

/* ------------------------------------------------------ prova 16 bit */

static void suona16(const char *cosa)
{
    ULONG d;
    char tb[170];

    CacheClearE((APTR)buf16, suonati * 2, CACRF_ClearD);

    if (!ahi_init()) {
        sprintf(a_esito16, S(VS_A_NOAHI), (char *)cosa);
        TraceLine(a_esito16);
        return;
    }
    d = ahi_suona((APTR)buf16, suonati * 2, RATE, 64, AHIST_M16S);

    sprintf(a_esito16, S(VS_A_16RES),
            (char *)cosa, (long)RATE, (long)suonati,
            (unsigned long)(suonati / RATE),
            (unsigned long)((suonati % RATE) * 100UL / RATE),
            (unsigned long)(d / 10), (unsigned long)(d % 10));
    TraceLine(a_esito16);

    sprintf(tb, "audio: %s", a_esito16);
    (void)tb;
}

static const char *prova16(void)
{
    if (!buf16) return S(VS_A_16NOBUF);
    if (!audio_saga()) {
        TraceLine("audio: 16 bit rifiutati (nessun SAGA)");
        return S(VS_A_16NA);
    }
    genera_arpeggio(80);
    suona16(S(VS_A_ARP));
    return a_esito16;
}

static const char *prova_tono(void)
{
    if (!buf16) return S(VS_A_TNOBUF);
    if (!audio_saga()) return S(VS_A_TNA);
    genera_tono(70, 1000);
    suona16(S(VS_A_TONE));
    return a_esito16;
}

/* ------------------------------------------------- SAGA diretto (prova) */
/* Via nativa, per chi non vuole AHI: registri $DFF400, ordine corretto,
   flush della cache. NIENTE DMACON2 (acceso li' dava silenzio).
   E' sperimentale: se suona, diventa la strada principale; se no, resta AHI. */
static const char *prova_saga(void)
{
    ULONG t0, t1;
    char tb[170];

    /* PORT (12/11/26): anche buf16s puo' mancare (audio_init controlla solo
       buf8 e buf16): senza, la copia stereo scriveva a partire da NULL. */
    if (!buf16 || !buf16s) return S(VS_A_SNOBUF);
    if (!saga_diretto_permesso())
        return S(VS_A_SOFF);
    if (!audio_saga()) return S(VS_A_SNA);

    genera_tono(70, 1000);      /* un fischio: il raspio si sente subito */

    /* stereo interleaved L/R */
    {
        ULONG i;
        for (i = 0; i < suonati; i++) {
            buf16s[i*2]   = buf16[i];
            buf16s[i*2+1] = buf16[i];
        }
    }
    CacheClearE((APTR)buf16s, suonati * 4, CACRF_ClearD);

    TraceLine("audio: SAGA diretto stereo (modo 5, vol $8080)");
    t0 = now_ticks();
    /* LEN = byte/8, come C:ApolloPlay (disassemblato). PORT (12/11/26): prima
       si passava (suonati*4)/4, cioe' byte/4, il doppio del buffer: il DMA
       leggeva oltre la fine. 4 byte per campione stereo 16 bit -> /8. */
    aud_play_saga_st((void *)buf16s, (ULONG)((suonati * 4) / 8), 0x7f7f, 80);

    aspetta((suonati * 50UL) / RATE + 6);
    aud_stop_saga();
    t1 = now_ticks();

    sprintf(a_esito16, S(VS_A_SRES),
            (long)suonati,
            (unsigned long)(dms(t1 - t0) / 10), (unsigned long)(dms(t1 - t0) % 10));
    TraceLine(a_esito16);
    return a_esito16;
}

const char *audio_prova(int bit)
{
    if (bit == 16)  return prova16();
    if (bit == 1000) return prova_tono();
    if (bit == 20) return prova_saga();
    if (bit == -1) {                       /* ferma subito il canale */
        if (saga_diretto_permesso()) aud_stop_saga();
        else return S(VS_A_NOSTOP);
        TraceLine("audio: canale fermato a mano");
        return S(VS_A_STOPPED);
    }
    return prova8();
}

/* ======================================================================
 * PORT 1.1.1 (29/11/26): mappa dei canali e bip di prova (pagina Audio)
 * ====================================================================== */

/* bit n = canale n acceso adesso (DMA del canale e DMA principale).
   Paula 0..3 da DMACONR; con il SAGA anche 4..15 da DMACON2R ($DFF202,
   bit n-4). E' una fotografia: si rifa' a ogni ridisegno della pagina. */
ULONG audio_mappa_canali(void)
{
    UWORD d = *DMACONR;
    ULONG m = 0;

    if (d & 0x0200) m = (ULONG)(d & 0x000F);
    if (audio_saga()) {
        UWORD d2 = *(volatile UWORD *)0x00DFF202UL;
        m |= ((ULONG)(d2 & 0x0FFF)) << 4;
    }
    return m;
}

/* Bip di 1/3 di secondo (880 Hz, 8 bit) sul canale Arne ch (4..15), con il
   volume in percento. Stessa sequenza di Program/ahiaudio.c (arne_avvia),
   provata su tutti i canali. Il canale e' "una volta sola": si spegne da se'. */
const char *audio_bip_canale(int ch, int volpct)
{
    static char esito[96];
    const ULONG rate = 22050UL, n = 7350UL;          /* 333 ms, numero pari */
    volatile UBYTE *reg;
    UBYTE *buf;
    ULONG i, per, v;
    int k;

    if (!audio_saga()) { strcpy(esito, S(VS_AU_NOSAGA)); return esito; }
    if (ch < 4 || ch > 15) ch = 15;
    /* PORT 1.1.1: il bip prova QUEL canale: se lo tiene un altro programma
       (registro "ArneCanali") o sta suonando, non si suona e si dice chi */
    {
        char chi[24];
        int c = arne_prenota(ch, ARNE_CHI_DOPUS, chi);

        if (c != ch) {
            if (c >= 0) arne_libera(c, ARNE_CHI_DOPUS);
            sprintf(esito, S(VS_AU_OCCUPATO), (long)ch, chi[0] ? chi : "?");
            return esito;
        }
    }
    if (volpct < 0) volpct = 0;
    if (volpct > 100) volpct = 100;
    if (!(buf = AllocMem(n, MEMF_PUBLIC | MEMF_CLEAR))) {
        arne_libera(ch, ARNE_CHI_DOPUS);
        strcpy(esito, S(VS_AU_NOMEM)); return esito;
    }

    /* onda triangolare: 25 campioni per periodo (22050/880), ampiezza +-100,
       con 10 ms di salita e discesa per non fare "clic" */
    for (i = 0; i < n; i++) {
        long f = (long)((i * 880UL * 4UL / rate) % 4UL);
        long p = (long)((i * 880UL * 400UL / rate) % 100UL);   /* 0..99 dentro il quarto */
        long s, env = 100;

        switch (f) {
            case 0:  s = p; break;
            case 1:  s = 100 - p; break;
            case 2:  s = -p; break;
            default: s = p - 100; break;
        }
        if (i < 220) env = (long)(i * 100UL / 220UL);
        else if (i > n - 220) env = (long)((n - i) * 100UL / 220UL);
        buf[i] = (UBYTE)(BYTE)(s * env / 100);
    }
    CacheClearE((APTR)buf, n, CACRF_ClearD);

    reg = (volatile UBYTE *)(0x00DFF400UL + (ULONG)ch * 0x10UL);
    per = (3546895UL + rate / 2) / rate;
    v = 0x80UL * (ULONG)volpct / 100UL;

    *(volatile UWORD *)0x00DFF296UL = (UWORD)(1U << (ch - 4));   /* fermo */
    for (k = 0; k < 50; k++) (void)*(volatile UBYTE *)0x00BFE001UL;
    *(volatile ULONG *)(reg + 0x0) = (ULONG)buf;
    *(volatile ULONG *)(reg + 0x4) = n / 2;                       /* coppie */
    *(volatile UWORD *)(reg + 0x8) = (UWORD)((v << 8) | v);
    *(volatile UWORD *)(reg + 0xA) = 2;                           /* 8 bit, una volta */
    *(volatile UWORD *)(reg + 0xC) = (UWORD)per;
    *(volatile UWORD *)0x00DFF296UL = (UWORD)(0x8000U | (1U << (ch - 4)));
    *(volatile UWORD *)0x00DFF096UL = 0x8200;

    aspetta(20);                                                  /* 400 ms */
    *(volatile UWORD *)0x00DFF296UL = (UWORD)(1U << (ch - 4));
    for (k = 0; k < 50; k++) (void)*(volatile UBYTE *)0x00BFE001UL;
    FreeMem(buf, n);
    arne_libera(ch, ARNE_CHI_DOPUS);

    sprintf(esito, S(VS_AU_BIPOK), (long)ch, (long)volpct);
    return esito;
}

/* PORT 1.1.1: elenco dei canali prenotati nel registro "ArneCanali",
   es. "13 The Arniex, 15 DOpus4Vamp"; vuoto = nessuno */
void audio_prenotati(char *out, int max)
{
    int c, n = 0;
    char chi[24];

    out[0] = 0;
    for (c = 0; c < 16; c++) {
        arne_chi(c, chi);
        if (!chi[0]) continue;
        if ((int)strlen(out) + 30 >= max) break;
        sprintf(out + strlen(out), "%s%ld %s", n ? ", " : "", (long)c, chi);
        n++;
    }
}
