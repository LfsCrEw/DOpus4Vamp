/* ahiaudio.c - PORT ADDITION (non e' codice originale)
 *
 * Riproduzione via ahi.device: su Vampire/Apollo e' la strada che FUNZIONA
 * (driver "Arne AHI"); audio.device su queste macchine non accende canali.
 * Il codice di DOpus resta quello del 1992 e usa audio.device come RIPIEGO:
 * se ahi.device non si apre, si torna al percorso originale senza cambiare
 * comportamento.
 *
 * Provenienza delle definizioni: Work:Coding/WatchDisk/WatchDisk_ahi.h
 * (progetto WatchDisk, funzionante su questa macchina). Il layout di
 * struct AHIRequest NON va cambiato.
 */
#include "ammx_uso.h"   /* PORT 1.1: conversioni WAV in AMMX */
#include "dopus.h"
#include "vloc.h"     /* PORT: testi localizzati (dopus4_vamp.catalog) */
#include "vampid.h"   /* PORT 1.1: Arne diretto solo su un Vampire vero */
#include "arnecanali.h" /* PORT 1.1.1: registro comune dei canali (con The Arniex) */
/* PORT 1.1.1 (30/11/26): MP3 con mpega.library (versione 68080 di Renaud
   Schweingruber, LIBS:mpega.library 2.6.x). Interruttore ENV:DOpusMP3:
   assente o 1 = acceso, 0 = spento (Vampire Center o comando interno MP3). */
#include <libraries/mpega.h>
#include <proto/MPEGA.h>
struct Library *MPEGABase = NULL;
/* PORT 1.1.2 (20/12/26): FLAC con flacdec.library, ENV:DOpusFLAC come DOpusMP3 */
#include "../port/flacdec_lib.h"
struct Library *FLACDecBase = NULL;
/* PORT 1.1.2 (20/12/26): Ogg Vorbis (tremor.library) e Ogg Opus (opusfile.library) */
#include <tremor/ivorbisfile.h>
#include "../port/opusfile_lib.h"
struct Library *TremorBase = NULL;
struct Library *OpusFileBase = NULL;

#define AHINAME           "ahi.device"
#define AHI_DEFAULT_UNIT  (0U)

#define AHIST_M8S   (0UL)
#define AHIST_M16S  (1UL)
#define AHIST_S8S   (2UL)
#define AHIST_S16S  (3UL)

struct AHIRequest {
    struct IOStdReq      ahir_Std;
    UWORD                ahir_Version;
    UWORD                ahir_Pad1;
    ULONG                ahir_Private[2];
    ULONG                ahir_Type;
    ULONG                ahir_Frequency;
    LONG                 ahir_Volume;
    LONG                 ahir_Position;
    struct AHIRequest   *ahir_Link;
};

static struct MsgPort    *ahi_port   = NULL;
static struct AHIRequest *ahi_req    = NULL;
static int                ahi_opened = 0;
static int                ahi_unit = -1;   /* unita' aperta (traccia) */
/* PORT (12/11/26): 1 = ahi_req e' stata mandata con SendIO e non ancora
   raccolta con WaitIO. Serve perche' ogni SendIO abbia UNA sola WaitIO:
   senza WaitIO il messaggio restava nella lista della porta e il SendIO
   successivo sullo stesso nodo la corrompeva (LoopPlay 8SVX, secondo suono);
   con due WaitIO si faceva un doppio Remove(). Lo streaming
   (ahi_wav_play_file) gestisce req[0]/req[1] da se' e lascia questo a 0. */
static int                ahi_in_volo = 0;
void ahi_abort(void);      /* usata da ahi_close() prima della definizione */

/* PORT (11/11/26): MISURA DELLA RIPRODUZIONE.
 * Serve a distinguere un "bip giusto" (tono fisso di 2 s = un bip lungo) da
 * un "bip troncato" (la richiesta torna subito, magari con errore). Chi stampa
 * legge questi tre valori dopo ahi_wav_play(). */
ULONG ahi_last_ms      = 0;   /* durata reale del suono */
ULONG ahi_last_atteso  = 0;   /* durata del file (calcolata da rate/canali) */
LONG  ahi_last_error   = 0;   /* io_Error all'ultima richiesta conclusa */
ULONG ahi_last_bytes   = 0;   /* byte effettivamente inviati al device */

int ahi_unit_used(void) { return ahi_unit; }

/* PORT (11/11/26): formattazione SENZA lsprintf.
 * `lsprintf` non esiste nel link dei moduli ne' nei tool (vive solo in
 * Program/assembly.asm del programma): qui si concatenano testo e numeri, cosi'
 * la stessa riga di traccia funziona in DOpus, nel modulo e nei CLI. */
static char *acat(char *d, const char *s)
{
    while (*s) *d++ = *s++;
    *d = 0;
    return d;
}

static char *anum(char *d, long v)
{
    char tmp[12];
    int i = 0;
    unsigned long u;

    if (v < 0) { *d++ = '-'; u = (unsigned long)(-(v + 1)) + 1UL; }
    else u = (unsigned long)v;
    do { tmp[i++] = (char)('0' + (int)(u % 10UL)); u /= 10UL; } while (u);
    while (i) *d++ = tmp[--i];
    *d = 0;
    return d;
}

/* ms da un DateStamp (50 tick/s, sufficiente per 100 ms di risoluzione) */
static ULONG ds_ms(struct DateStamp *d)
{
    return ((ULONG)d->ds_Minute * 60UL + (ULONG)d->ds_Tick / 50UL) * 1000UL
         + ((ULONG)d->ds_Tick % 50UL) * 20UL;
}

/* ======================================================================
 * PORT 1.1 (28/11/26): ARNE DIRETTO, SENZA AHI (richiesta utente).
 *
 * ENV:DOpusAudio = 2 (lo scrive il Vampire Center, pagina Audio) e c'e' un
 * Vampire: i suoni non passano da ahi.device ma vanno dritti su un canale di
 * Arne, il chip audio del SAGA. Le funzioni ahi_* restano le stesse per chi
 * le chiama (Play, LoopPlay, 8SVX, WAV, AIFF): sotto cambia solo chi suona.
 *
 * Registri: InfoProgrammazione/ApolloKnowledgeBase/core/saga-registers/
 * arne-channels.md e arne-dma-and-interrupts.md.
 *   canale n a $DFF400 + n*$10: +0 PTR (L), +4 LEN in coppie (L), +8 VOL
 *   (sinistra<<8 | destra, 0..$FF), +A CTRL (bit0 16 bit, bit1 una volta,
 *   bit2 stereo 16 bit interleaved), +C PER (3546895 / Hz, minimo ~59)
 *   canali 4..15: DMACON2 $DFF296 (lettura $DFF202), bit n-4
 * Si usa il canale 15: AHI (arne.audio 4.18) usa lo 0 (verificato da The Arniex), ApolloPlay il 4.
 * PORT 1.1 (29/11/26): il canale si sceglie con ENV:DOpusAudioCh (4..15,
 * altrimenti 15) dal Vampire Center, se un altro programma usa gia' il 15.
 * Il campione si copia in un buffer NOSTRO allineato a 8 byte (AllocMem),
 * nel formato che Arne vuole: 8 bit mono, 16 bit mono, 16 bit stereo; l'8 bit
 * stereo diventa 16 bit, sopra i 60 kHz si salta un campione su due.
 * Un suono intero, una volta sola: per i WAV si carica tutto il file.
 * ====================================================================== */
static int arne_canale = 15;       /* canale su cui si suona ADESSO (prenotato) */
/* PORT 1.1.1 (29/11/26): il canale si prenota nel registro "ArneCanali"
   prima di ogni suono e si libera alla fine (arne_ferma). Se quello voluto
   e' preso (The Arniex, OctaMED...) si usa il primo libero dal 15 in giu'. */
extern const char *ahi_chi;         /* PORT 1.1.2: chi prenota (sotto) */
static int arne_voluto = 15;       /* letto da ENV:DOpusAudioCh in ahi_open */
static int arne_prenotato = 0;
#define ARNE_CANALE   arne_canale
#define ARNE_BIT      ((UWORD)(1U << (ARNE_CANALE - 4)))
#define ARNE_REG(o)   (0x00DFF400UL + (ULONG)ARNE_CANALE * 0x10UL + (o))
#define ARNE_PTR      (*(volatile ULONG *)ARNE_REG(0x0))
#define ARNE_LEN      (*(volatile ULONG *)ARNE_REG(0x4))
#define ARNE_VOL      (*(volatile UWORD *)ARNE_REG(0x8))
#define ARNE_CTRL     (*(volatile UWORD *)ARNE_REG(0xA))
#define ARNE_PER      (*(volatile UWORD *)ARNE_REG(0xC))
#define ARNE_DMACON   (*(volatile UWORD *)0x00DFF096UL)
#define ARNE_DMACON2  (*(volatile UWORD *)0x00DFF296UL)
#define ARNE_DMACON2R (*(volatile UWORD *)0x00DFF202UL)
/* PORT 1.1.1 (30/11/26): streaming. Il bit del canale in INTREQ2R si accende
   quando Arne PRENDE in carico PTR/LEN (anche con INTENA2 spento: provato con
   ArneSonda il 29/11). Si cancella scrivendo SOLO il nostro bit, mai $7FFF
   (The Arniex usa l'interrupt degli altri canali). INTENA2 non si tocca. */
#define ARNE_INTREQ2R (*(volatile UWORD *)0x00DFF21EUL)
#define ARNE_INTREQ2  (*(volatile UWORD *)0x00DFF29CUL)
#define ARNE_CIAAPRA  (*(volatile UBYTE *)0x00BFE001UL)
#define ARNE_CLOCK    3546895UL

static int    arne_modo   = 0;     /* 1 = si suona su Arne (ahi_open) */
static int    arne_acceso = 0;     /* il nostro DMA e' partito */
static int    arne_visto  = 0;     /* il bit del canale e' stato visto acceso */
static UBYTE *arne_buf    = NULL;
static ULONG  arne_size   = 0;
static ULONG  arne_t0     = 0;     /* ms all'avvio (DateStamp) */
static ULONG  arne_dur    = 0;     /* durata attesa in ms */

int ahi_arne(void) { return arne_modo; }

/* PORT 1.1.1 (29/11/26): volume del Play di DOpus, ENV:DOpusAudioVol in
   percento (0..100, passi dal Vampire Center), assente = 100. Vale per AHI
   e per Arne; si legge in ahi_open, cioe' a ogni Play. */
static int ahi_volpct = 100;

static UWORD vol_pct(UWORD v)
{
    ULONG x = (ULONG)((v > 64) ? 64 : v);
    return (UWORD)((x * (ULONG)ahi_volpct + 50UL) / 100UL);
}

static void leggi_volpct(void)
{
    char b[8];
    LONG n = GetVar((CONST_STRPTR)"DOpusAudioVol", (STRPTR)b, sizeof(b) - 1, 0);
    int v = 0, k;

    ahi_volpct = 100;
    if (n <= 0) return;
    b[n] = 0;
    for (k = 0; b[k] >= '0' && b[k] <= '9'; k++) v = v * 10 + (b[k] - '0');
    if (k > 0 && v >= 0 && v <= 100) ahi_volpct = v;
}

static ULONG arne_ora(void)
{
    struct DateStamp d;
    DateStamp(&d);
    return ds_ms(&d);
}

static void arne_ferma(void)
{
    int i;

    if (arne_acceso) {
        ARNE_DMACON2 = ARNE_BIT;                    /* canale spento */
        /* come _StopAudio dell'esempio Apollo: un attimo prima di riusare
           il canale (e prima di liberare la memoria che il DMA leggeva) */
        for (i = 0; i < 50; i++) (void)ARNE_CIAAPRA;
        arne_acceso = 0;
    }
    if (arne_prenotato) { arne_libera(arne_canale, ahi_chi); arne_prenotato = 0; }
    if (arne_buf) { FreeMem(arne_buf, arne_size); arne_buf = NULL; arne_size = 0; }
}

/* PORT 1.1.1: prenota il canale nel registro comune "ArneCanali" (quello di
   ENV:DOpusAudioCh, se preso il primo libero dal 15 in giu'). 1 = preso. */
static int arne_prendi_canale(void)
{
    char chi[24];
    int c = arne_prenota(arne_voluto, ahi_chi, chi);

    if (c < 0) {
        dtrace("audio: Arne, nessun canale libero (tutti prenotati o in uso)\n");
        return 0;
    }
    if (c != arne_voluto) {
        char msg[100], *q = msg;
        q = acat(q, "audio: Arne, canale "); q = anum(q, (long)arne_voluto);
        q = acat(q, " preso da '"); q = acat(q, chi[0] ? chi : "(suona)");
        q = acat(q, "', uso il "); q = anum(q, (long)c); q = acat(q, "\n");
        dtrace(msg);
    }
    arne_canale = c;
    arne_prenotato = 1;
    return 1;
}

/* 1 = partito. data/len come per AHI, tipo AHIST_*, pan 0..0x10000 */
static int arne_avvia(UBYTE *data, ULONG len, ULONG rate, UWORD vol, ULONG tipo, ULONG pan)
{
    ULONG in_fb, out_fb, frames, salto = 1, n, i, unita, per, l, r, base;
    UWORD ctrl;
    UBYTE *o;

    arne_ferma();
    if (!data || !len || !rate) return 0;

    switch (tipo) {
        case 1:  in_fb = 2; out_fb = 2; ctrl = 1; unita = 4; break;   /* 16 bit mono   */
        case 2:  in_fb = 2; out_fb = 4; ctrl = 5; unita = 8; break;   /* 8 bit stereo  */
        case 3:  in_fb = 4; out_fb = 4; ctrl = 5; unita = 8; break;   /* 16 bit stereo */
        default: in_fb = 1; out_fb = 1; ctrl = 0; unita = 2; break;   /* 8 bit mono    */
    }
    while (rate / salto > 60000UL) salto++;          /* Arne arriva a ~60 kHz */
    frames = len / in_fb;
    n = frames / salto;
    if (!n) return 0;
    arne_size = ((n * out_fb + unita - 1) / unita) * unita;
    if (!(arne_buf = AllocMem(arne_size, MEMF_PUBLIC | MEMF_CLEAR))) { arne_size = 0; return 0; }

    o = arne_buf;
    for (i = 0; i < n; i++) {
        UBYTE *p = data + i * salto * in_fb;
        if (tipo == 2) { o[0] = p[0]; o[1] = 0; o[2] = p[1]; o[3] = 0; }  /* 8 -> 16 bit */
        else { ULONG k; for (k = 0; k < in_fb; k++) o[k] = p[k]; }
        o += out_fb;
    }
    CacheClearE((APTR)arne_buf, arne_size, CACRF_ClearD);   /* il DMA legge la RAM */

    per = (ARNE_CLOCK + (rate / salto) / 2) / (rate / salto);
    if (per < 59) per = 59;
    if (per > 65535) per = 65535;
    /* volume 0..64 come AHI -> 0..$80 per lato (il valore di arne.audio);
       la posizione divide fra sinistra e destra solo i suoni mono */
    base = (ULONG)((vol > 64) ? 64 : vol) * 0x80UL / 64UL;
    if (pan > 0x10000) pan = 0x10000;
    l = base; r = base;
    if (ctrl != 5) {
        if (pan > 0x8000) l = base * (0x10000UL - pan) / 0x8000UL;
        if (pan < 0x8000) r = base * pan / 0x8000UL;
    }

    /* PORT 1.1.1: prenotazione del canale (registro comune) */
    if (!arne_prendi_canale()) {
        FreeMem(arne_buf, arne_size); arne_buf = NULL; arne_size = 0;
        return 0;
    }
    ARNE_DMACON2 = ARNE_BIT;                        /* fermo, poi si imposta */
    for (i = 0; i < 50; i++) (void)ARNE_CIAAPRA;
    ARNE_PTR  = (ULONG)arne_buf;
    ARNE_LEN  = arne_size / unita;                  /* coppie di campioni */
    ARNE_VOL  = (UWORD)((l << 8) | r);
    ARNE_CTRL = (UWORD)(ctrl | 2);                  /* una volta sola */
    ARNE_PER  = (UWORD)per;
    ARNE_DMACON2 = (UWORD)(0x8000U | ARNE_BIT);     /* via, banco esteso */
    ARNE_DMACON  = 0x8200;                          /* DMA principale acceso */

    arne_acceso = 1;
    arne_visto  = 0;
    arne_t0  = arne_ora();
    arne_dur = (n / (rate / salto)) * 1000UL + ((n % (rate / salto)) * 1000UL) / (rate / salto);
    {
        char msg[120], *q = msg;
        q = acat(q, "audio: Arne diretto, canale "); q = anum(q, (long)arne_canale); q = acat(q, ", ctrl "); q = anum(q, (long)(ctrl | 2));
        q = acat(q, ", per ");  q = anum(q, (long)per);
        q = acat(q, ", ");      q = anum(q, (long)arne_size);
        q = acat(q, " byte, ms "); q = anum(q, (long)arne_dur);
        q = acat(q, "\n");
        dtrace(msg);
    }
    return 1;
}

/* 1 = finito. Il canale "una volta sola" si spegne da se' a fine campione
   (si vede dal bit in DMACON2R); se il bit non dice niente, vale il tempo. */
static int arne_finita(void)
{
    ULONG t;

    if (!arne_acceso) return 1;
    if (ARNE_DMACON2R & ARNE_BIT) arne_visto = 1;
    else if (arne_visto) { dtrace("audio: Arne, canale spento da solo\n"); arne_ferma(); return 1; }
    t = arne_ora() - arne_t0;
    if (t > arne_dur + arne_dur / 4 + 500UL) {      /* paracadute */
        dtrace("audio: Arne, fine per tempo\n");
        arne_ferma();
        return 1;
    }
    return 0;
}

/* ms gia' suonati (per la barra di avanzamento) */
ULONG ahi_arne_ms(void)
{
    ULONG t;
    if (!arne_acceso) return arne_dur;
    t = arne_ora() - arne_t0;
    return (t > arne_dur) ? arne_dur : t;
}

struct MsgPort *ahi_get_port(void)
{
    return ahi_port;
}

/* apre ahi.device una volta; 1 = disponibile */

/* PORT (11/11/26): QUALE UNITA' APRIRE.
 *
 * AHI unita' 0 e' la "music unit": e' ESCLUSIVA. Chi la apre prende il posto
 * di chi sta suonando, e al precedente vengono abortite le richieste (un
 * player MP3 si ferma e non riparte: ha il buffer ucciso). Misurato dal vivo
 * l'11/11 con VaMP3.
 * Su questa macchina pero' esiste anche l'unita' 4, che NON e' la music unit:
 * usarla per i nostri suoni brevi permette la convivenza (se il driver
 * mescola). Ordine: ENV:DOpusAudioUnit se impostata, altrimenti 4 e poi 0.
 */
static int ahi_unita_candidata(int indice)
{
    char buf[8];
    LONG n;
    /* PORT (11/11/26): NIENTE PROBE AUTOMATICO. Tentare l'unita' 4 "di
     * nascosto" ha portato a un alert 80000008 (memory list corrupted) su un
     * semplice PLAY: meglio il percorso sicuro e conosciuto (unita' 0, la
     * music unit) e lasciare l'unita' alternativa SOLO a chi la chiede con
     * ENV:DOpusAudioUnit. Prima si torna a qualcosa che funziona, poi si
     * esplora. */
    static const int auto_cand[] = { 0, -1 };

    n = GetVar((CONST_STRPTR)"DOpusAudioUnit", (STRPTR)buf, sizeof(buf) - 1, 0);
    if (n > 0) {
        buf[n] = 0;
        if (indice == 0) return (int)atoi(buf);
        return(-1);
    }
    if (indice < 0 || indice > 1) return(-1);
    return(auto_cand[indice]);
}


/* apre ahi.device su una unita' precisa; se riesce lascia il device aperto e
   memorizza la unita' usata. 1 = riuscito */
static int ahi_prova_unita(int unit)
{
    if (!(ahi_port = CreateMsgPort())) return 0;
    if (!(ahi_req = (struct AHIRequest *)AllocVec(sizeof(struct AHIRequest),
                                                  MEMF_PUBLIC | MEMF_CLEAR))) {
        DeleteMsgPort(ahi_port); ahi_port = NULL;
        return 0;
    }
    ahi_req->ahir_Std.io_Message.mn_ReplyPort = ahi_port;
    ahi_req->ahir_Std.io_Message.mn_Length    = sizeof(struct AHIRequest);
    ahi_req->ahir_Version = 4;

    if (OpenDevice((STRPTR)AHINAME, unit, (struct IORequest *)ahi_req, 0)) {
        FreeVec(ahi_req); ahi_req = NULL;
        DeleteMsgPort(ahi_port); ahi_port = NULL;
        return 0;
    }
    ahi_unit = unit;
    ahi_opened = 1;
    return 1;
}

int ahi_open(void)
{
    /* PORT (11/11/26): UN SOLO INTERRUTTORE PER TUTTI.
     *   ENV:DOpusAudio = 0  -> non si usa AHI: chi chiama ripiega da solo sul
     *                          percorso del 1992 (audio.device), perche' tutte
     *                          le chiamate sono "if (ahi_...(...)) {...} else {...}".
     *   assente oppure 1    -> AHI se ahi.device c'e' (e' la strada che suona
     *                          su questa macchina).
     * Lo legge qui, quindi vale per PLAY, per i bip e per il modulo AgenteIA
     * senza toccare nessun chiamante. */
    {
        char buf[8];
        LONG n;

        n = GetVar((CONST_STRPTR)"DOpusAudio", (STRPTR)buf, sizeof(buf) - 1, 0);
        leggi_volpct();          /* PORT 1.1.1 */
        arne_modo = 0;
        if (n >= 0) {
            buf[n] = 0;
            if (buf[0] == '0') return 0;
            /* PORT 1.1 (28/11/26): 2 = Arne diretto (solo su un Vampire) */
            if (buf[0] == '2' && vamp_rilevato(NULL)) {
                char cb[8];
                LONG cn;

                /* PORT 1.1 (29/11/26): canale scelto, 4..15, altrimenti 15.
                   Si cambia solo a suono fermo (qui non c'e' un Play in corso). */
                if (!arne_acceso) {
                    arne_voluto = 15;
                    cn = GetVar((CONST_STRPTR)"DOpusAudioCh", (STRPTR)cb, sizeof(cb) - 1, 0);
                    if (cn > 0) {
                        int v = 0, k;

                        cb[cn] = 0;
                        for (k = 0; cb[k] >= '0' && cb[k] <= '9'; k++) v = v * 10 + (cb[k] - '0');
                        if (k > 0 && v >= 4 && v <= 15) arne_voluto = v;
                    }
                }
                arne_modo = 1; return 1;
            }
        }
    }

    if (ahi_opened) return 1;

    /* PORT (12/11/26, C2): l'unita' e' quella di ENV:DOpusAudioUnit se
       impostata, altrimenti la 0 (vedi ahi_unita_candidata: niente probe
       automatico della 4). Tolto il vecchio codice dopo il return, che non
       veniva mai eseguito (seconda AllocVec/OpenDevice sull'unita' di default). */
    {
        int i;

        for (i = 0; i < 2; i++) {
            int cand = ahi_unita_candidata(i);

            if (cand < 0) break;
            if (ahi_prova_unita(cand)) return 1;
        }
        return 0;
    }
}

void ahi_close(void)
{
    arne_ferma();                     /* PORT 1.1: anche il canale Arne */
    /* PORT (12/11/26): mai CloseDevice con una richiesta ancora in corso */
    if (ahi_in_volo) ahi_abort();
    if (ahi_opened && ahi_req) CloseDevice((struct IORequest *)ahi_req);
    if (ahi_req)  { FreeVec(ahi_req); ahi_req = NULL; }
    if (ahi_port) { DeleteMsgPort(ahi_port); ahi_port = NULL; }
    ahi_opened = 0;
}

/* avvia la riproduzione; 1 = partita. data/len in BYTE, 8 bit con segno. */
int ahi_start(UBYTE *data, ULONG len, ULONG rate, UWORD vol)
{
    if (!ahi_open() || !data || !len) return 0;
    vol = vol_pct(vol);      /* PORT 1.1.1: volume del Vampire Center */
    if (arne_modo) return arne_avvia(data, len, rate, vol, AHIST_M8S, 0x8000);
    if (ahi_in_volo) ahi_abort();     /* PORT (12/11/26): il nodo dev'essere libero */

    /* la cache dati del 68080 non e' vista dal DMA: senza flush si sente
       rumore (fix preso da WatchDisk_gui_audiofix3.c) */
    CacheClearE((APTR)data, len, CACRF_ClearD);

    ahi_req->ahir_Std.io_Command = CMD_WRITE;
    ahi_req->ahir_Std.io_Data    = (APTR)data;
    ahi_req->ahir_Std.io_Length  = len;
    ahi_req->ahir_Std.io_Offset  = 0;
    ahi_req->ahir_Std.io_Flags   = 0;
    ahi_req->ahir_Std.io_Error   = 0;
    ahi_req->ahir_Type      = AHIST_M8S;
    ahi_req->ahir_Frequency = rate;
    ahi_req->ahir_Volume    = (LONG)((ULONG)((vol > 64) ? 64 : vol) * 0x10000UL / 64UL);
    ahi_req->ahir_Position  = 0x8000;
    ahi_req->ahir_Link      = NULL;

    SendIO((struct IORequest *)ahi_req);
    ahi_in_volo = 1;
    return 1;
}

/* raccoglie la richiesta se e' finita; 1 = finita */
int ahi_finished(void)
{
    /* PORT (12/11/26): prima la condizione era AL CONTRARIO: con la richiesta
       finita (ln_Type == NT_REPLYMSG, ancora nella lista della porta) WaitIO
       NON veniva chiamata e il messaggio restava in coda. Ora: niente in volo
       = finita; finita = UNA WaitIO, che la toglie dalla porta. */
    if (arne_modo) return arne_finita();
    if (!ahi_req || !ahi_in_volo) return 1;
    if (CheckIO((struct IORequest *)ahi_req)) {
        WaitIO((struct IORequest *)ahi_req);
        ahi_in_volo = 0;
        ahi_last_error = ahi_req->ahir_Std.io_Error;
        return 1;
    }
    return 0;
}

/* PORT (11/11/26): "reset" dell'unita'.
 * Fermare una riproduzione a meta', su questo driver, lascia il DSP a leggere
 * memoria che non gli appartiene: si sente un fruscio che NON si spegne piu'
 * (ne' con AbortIO, ne' liberando il buffer). L'unica operazione che si e'
 * dimostrata efficace e' CHIUDERE e RIAPRIRE l'unita' (lo fa TestAhiUnit, e il
 * fruscio sparisce). Qui la si incapsula, cosi' chi si ferma la usa. */
void ahi_reset(void)
{
    if (arne_modo) { arne_ferma(); return; }
    ahi_close();
    if (ahi_open()) ahi_close();
}

/* interrompe subito (ESC, click) */
void ahi_abort(void)
{
    /* PORT (12/11/26): solo se c'e' davvero qualcosa in volo (una WaitIO su
       una richiesta gia' raccolta rifarebbe Remove() sulla lista) */
    if (arne_modo) { arne_ferma(); return; }
    if (!ahi_req || !ahi_in_volo) return;
    AbortIO((struct IORequest *)ahi_req);
    WaitIO((struct IORequest *)ahi_req);
    ahi_in_volo = 0;
}

/* ---------------------------------------------------------------- WAV/PCM */
/* DOpus del 1992 trattava tutto come 8SVX: un WAV 16 bit finiva in pasto al
   DMA come 8 bit -> volume altissimo e distorsione. Qui si legge l'header
   RIFF/WAVE e si manda ad AHI il formato giusto, convertendo il PCM da
   little-endian (WAV) a big-endian (68k) e da unsigned a signed per l'8 bit. */

static ULONG wav_le32(UBYTE *p) { return (ULONG)p[0]|((ULONG)p[1]<<8)|((ULONG)p[2]<<16)|((ULONG)p[3]<<24); }
static UWORD wav_le16(UBYTE *p) { return (UWORD)((UWORD)p[0]|((UWORD)p[1]<<8)); }

/* PORT (13/11/26): posizione stereo della prossima riproduzione
   (0 = sinistra, 0x8000 = centro, 0x10000 = destra), dal chunk PAN 8SVX */
static ULONG ahi_pan = 0x8000;
void ahi_imposta_pan(ULONG pos) { ahi_pan = (pos > 0x10000) ? 0x10000 : pos; }

/* avvia una riproduzione con tipo esplicito (AHIST_M8S/M16S/S8S/S16S) */
int ahi_play_typed(APTR data, ULONG len, ULONG rate, UWORD vol, ULONG tipo)
{
    if (!ahi_open() || !data || !len) return 0;
    vol = vol_pct(vol);      /* PORT 1.1.1: volume del Vampire Center */
    if (arne_modo) return arne_avvia((UBYTE *)data, len, rate, vol, tipo, ahi_pan);
    if (ahi_in_volo) ahi_abort();     /* PORT (12/11/26): il nodo dev'essere libero */

    CacheClearE((APTR)data, len, CACRF_ClearD);   /* DMA legge dalla RAM */

    ahi_req->ahir_Std.io_Command = CMD_WRITE;
    ahi_req->ahir_Std.io_Data    = data;
    ahi_req->ahir_Std.io_Length  = len;
    ahi_req->ahir_Std.io_Offset  = 0;
    ahi_req->ahir_Std.io_Flags   = 0;
    ahi_req->ahir_Std.io_Error   = 0;
    ahi_req->ahir_Type      = tipo;
    ahi_req->ahir_Frequency = rate;
    ahi_req->ahir_Volume    = (LONG)((ULONG)((vol > 64) ? 64 : vol) * 0x10000UL / 64UL);
    ahi_req->ahir_Position  = ahi_pan;      /* PORT (13/11/26): era sempre 0x8000 */
    ahi_req->ahir_Link      = NULL;

    SendIO((struct IORequest *)ahi_req);
    ahi_in_volo = 1;
    return 1;
}

/* attende la fine gestendo ESC / click / menu.
   2 = finita da sola, 1 = fermata con clic, -1 = interrotta (ESC / menu).
   PORT (11/11/26 sera): prima tornava 1 in entrambi i casi e il parametro
   `loop` era ignorato: LoopPlay su AHI suonava una volta sola. Ora chi
   chiama distingue "finita" da "fermata" e, con loop, rimanda il suono.
   Un clic o ESC ferma con ahi_reset (AbortIO da solo, su questo driver,
   lascia il DSP a leggere: fruscio). */
#ifndef AHIMODULE   /* il modulo non ha Window/IMsg/getintuimsg del programma */
int ahi_play_wait(int loop)
{
    (void)loop;
    for (;;) {
        int done = 0, res = 1;

        while (!done) {
            /* PORT 1.1: con Arne non c'e' porta AHI: si guarda ogni 1/50 s */
            ULONG sigs = (!arne_modo && ahi_get_port()) ? 1L << ahi_get_port()->mp_SigBit : 0;

            if (Window) sigs |= 1L << Window->UserPort->mp_SigBit;

            /* PORT (12/11/26): con DOpus iconificato come AppIcon Window e'
               NULL e getintuimsg() leggerebbe una porta spazzatura */
            while (Window && getintuimsg()) {
                ULONG class = IMsg->Class;
                USHORT code = IMsg->Code;

                ReplyMsg((struct Message *)IMsg);

                if (class == IDCMP_MOUSEBUTTONS &&
                    (code == SELECTDOWN || code == MENUDOWN)) {
                    ahi_abort(); ahi_reset(); done = 1;
                    res = (code == MENUDOWN) ? -1 : 1;
                    break;
                }
                else if (class == IDCMP_RAWKEY &&
                         (code == 0x45 || code == 0x40)) {
                    ahi_abort(); ahi_reset(); done = 1;
                    res = (code == 0x45) ? -1 : 1;
                    break;
                }
            }
            if (done) break;
            if (ahi_finished()) { res = 2; break; }
            if (arne_modo) Delay(1);
            else Wait(sigs);
        }
        return res;
    }
}

#endif

/* se il file e' un WAV PCM lo suona e ritorna 1; 0 = non e' un WAV gestibile */
/* PORT (11/11/26): RIPRODUZIONE A BLOCCHI.
 *
 * Prima si mandava TUTTO il file in una sola CMD_WRITE: con un WAV da 57 MB
 * sono ~10 minuti di audio in un colpo. Se il processo muore (o viene
 * abbandonato) la richiesta resta orfana e il DSP continua a suonare spazzatura
 * finche' non si riavvia la macchina — visto dal vivo l'11/11 ("fruscio" che
 * non si fermava piu').
 *
 * Ora: blocchi da ~250 ms, abort possibile fra un blocco e l'altro (ESC o clic
 * nel programma, Ctrl-C nel modulo/CLI). Nessun flusso lungo senza proprietario.
 */
#define AHI_BLOCCO_CAMPIONI  (22050)        /* ~500 ms a 44.1 kHz */

/* PORT (11/11/26 sera): DECODIFICA WAV COMPLETA.
 *
 * Prima si accettava solo PCM 8/16 bit, 1-2 canali; tutto il resto tornava 0
 * e DOpus suonava il file come 8SVX GREZZO (rumore). Visto con
 * Work:Musica/Sample/2026/wavs: "mrioz v0.8.wav" e' PCM 24 bit stereo.
 *
 * Ora si leggono: PCM 8/16/24/32 bit, IEEE float 32/64 bit, A-law, mu-law,
 * il contenitore WAVE_FORMAT_EXTENSIBLE (0xFFFE) e i file con piu' di due
 * canali (si tengono i primi due). Tutto diventa 16 bit big-endian (8 bit
 * resta 8 bit). Senza virgola mobile: i float si decodificano a mano.
 * I compressi (ADPCM, MP3...) si RIFIUTANO con un motivo leggibile, e DOpus
 * non li suona piu' come rumore (vedi doplay8svx).
 *
 * Ritorno di ahi_wav_play: 1 = suonato, 0 = non e' un WAV,
 * -1 = e' un WAV ma non si puo' suonare (motivo in ahi_wav_motivo).
 */
char ahi_wav_motivo[96] = "";

static WORD wav_ulaw(UBYTE u)
{
    int t;

    u = (UBYTE)~u;
    t = ((u & 0x0F) << 3) + 0x84;
    t <<= (u & 0x70) >> 4;
    return (WORD)((u & 0x80) ? (0x84 - t) : (t - 0x84));
}

static WORD wav_alaw(UBYTE a)
{
    int t, seg;

    a ^= 0x55;
    t = (a & 0x0F) << 4;
    seg = (a & 0x70) >> 4;
    if (seg == 0)      t += 8;
    else if (seg == 1) t += 0x108;
    else { t += 0x108; t <<= seg - 1; }
    return (WORD)((a & 0x80) ? t : -t);
}

/* float IEEE 32 bit (little-endian) -> 16 bit, senza FPU: f * 32768 */
static WORD wav_f32(UBYTE *p)
{
    ULONG b = wav_le32(p), m, v;
    int e = (int)((b >> 23) & 0xFF);

    if (e < 127 - 15) return 0;
    if (e >= 127) return (WORD)((b & 0x80000000UL) ? -32768 : 32767);
    m = (b & 0x7FFFFFUL) | 0x800000UL;
    v = m >> (135 - e);
    if (v > 32767) v = 32767;
    return (WORD)((b & 0x80000000UL) ? -(LONG)v : (LONG)v);
}

/* float IEEE 64 bit: bastano i 32 bit alti (segno, esponente, 20 di mantissa) */
static WORD wav_f64(UBYTE *p)
{
    ULONG b = wav_le32(p + 4), m, v;
    int e = (int)((b >> 20) & 0x7FF);

    if (e < 1023 - 15) return 0;
    if (e >= 1023) return (WORD)((b & 0x80000000UL) ? -32768 : 32767);
    m = (b & 0xFFFFFUL) | 0x100000UL;
    v = m >> (1028 - e);
    if (v > 32767) v = 32767;
    return (WORD)((b & 0x80000000UL) ? -(LONG)v : (LONG)v);
}

static void wav_motivo(const char *a, long n, const char *b)
{
    char *p = ahi_wav_motivo;

    p = acat(p, a);
    if (n >= 0) p = anum(p, n);
    if (b) p = acat(p, b);
}

/* NOTA (11/11/26 sera): i WAV sembravano durare il 19% in piu' (3580 ms per
 * 3 s). NON e' il suono: e' l'orologio di sistema di questa macchina, che va
 * ~1,2 volte piu' veloce (verificato contro l'orologio del Mac: 78 s contro
 * 66). DateStamp e ds_ms() quindi gonfiano le durate; il Vampire Center usa
 * l'E-clock e misura giusto (1051 ms per 1 s). Si e' provato anche il buffer
 * in Chip RAM sotto i 16 MB: stessa misura, quindi il buffer resta in Fast RAM
 * (serve per i WAV grandi). */

/* decodifica nel buffer *out (AllocVec); 1 = ok */
/* intestazione di un WAV, letta e controllata */
struct WavTesta {
    UBYTE *data;
    ULONG  datalen, rate;
    UWORD  formato, canali, bit, bps;
};

/* legge e valida l'intestazione. `len` = byte presenti in memoria, `lung_vera`
   = lunghezza del file (per WAV Info si legge solo l'inizio del file).
   1 = si puo' suonare; 0 = no, motivo in ahi_wav_motivo. */
static int wav_testata_riff(UBYTE *file, ULONG len, ULONG lung_vera, struct WavTesta *t)
{
    UBYTE *fmt = NULL, *data = NULL;
    ULONG fmtlen = 0, datalen = 0, pos, avail, rate;
    UWORD formato, canali, bit, align, bps;

    pos = 12;
    while (pos + 8 <= len) {
        UBYTE *id = file + pos;
        ULONG csize = wav_le32(file + pos + 4);

        if (!memcmp(id, "fmt ", 4)) { fmt = file + pos + 8; fmtlen = csize; }
        else if (!memcmp(id, "data", 4)) { data = file + pos + 8; datalen = csize; }
        if (data && fmt) break;
        if (csize > len) break;                     /* chunk rotto: basta */
        pos += 8 + csize + (csize & 1);
    }

    /* PORT (12/11/26): oltre a fmtlen bisogna che i 16 byte del fmt siano
       DENTRO il buffer: con lo streaming `len` e' solo la testa da 64 KB, e
       un fmt a cavallo della fine si leggeva fuori. */
    if (!fmt || fmtlen < 16 || (ULONG)(fmt - file) + 16 > len) { wav_motivo(S(VS_W_NOFMT), -1, NULL); return 0; }
    if (!data)               { wav_motivo(S(VS_W_NODATA), -1, NULL); return 0; }

    /* dimensione dei dati: 0 o oltre la fine (file troncato o scritto in
       diretta) = fino alla fine del file. Prima si leggeva OLTRE il buffer. */
    avail = (lung_vera > (ULONG)(data - file)) ? lung_vera - (ULONG)(data - file) : 0;
    if (!datalen || datalen > avail) datalen = avail;

    formato = wav_le16(fmt + 0);
    canali  = wav_le16(fmt + 2);
    rate    = wav_le32(fmt + 4);
    align   = wav_le16(fmt + 12);
    bit     = wav_le16(fmt + 14);

    if (formato == 0xFFFE) {                        /* WAVE_FORMAT_EXTENSIBLE */
        if (fmtlen < 40 || (ULONG)(fmt - file) + 40 > len) { wav_motivo(S(VS_W_EXTBAD), -1, NULL); return 0; }
        formato = wav_le16(fmt + 24);               /* primi 2 byte del GUID */
    }

    if (formato != 1 && formato != 3 && formato != 6 && formato != 7) {
        if (formato == 2 || formato == 0x11)
            wav_motivo(S(VS_W_ADPCM1), (long)formato, S(VS_W_ADPCM2));
        else if (formato == 0x55)
            wav_motivo(S(VS_W_MP3), -1, NULL);
        else
            wav_motivo(S(VS_W_FMT1), (long)formato, S(VS_W_FMT2));
        return 0;
    }
    if (!canali) { wav_motivo(S(VS_W_NOCH), -1, NULL); return 0; }
    if (rate < 1000 || rate > 192000) { wav_motivo(S(VS_W_RATE1), (long)rate, S(VS_W_RATE2)); return 0; }

    bps = (UWORD)((bit + 7) / 8);                   /* byte per campione */
    if (align >= canali && align / canali >= bps) bps = (UWORD)(align / canali);
    if ((formato == 1 && (bps < 1 || bps > 4)) ||
        (formato == 3 && bps != 4 && bps != 8) ||
        ((formato == 6 || formato == 7) && bps != 1)) {
        wav_motivo(S(VS_W_BITS1), (long)bit, S(VS_W_BITS2));
        return 0;
    }

    t->data = data; t->datalen = datalen; t->rate = rate;
    t->formato = formato; t->canali = canali; t->bit = bit; t->bps = bps;
    return 1;
}

/* PORT 1.1 (26/11/26): AIFF e AIFC (Mac, Amiga). Big-endian: COMM (canali,
   frame, bit, frequenza in 80 bit "extended", per AIFC il tipo di
   compressione) e SSND (offset + dati). Formato interno 0x100 = PCM con
   segno big-endian; AIFC 'sowt' (little-endian) diventa il PCM dei WAV.
   Compressi (ima4, fl32, ulaw...) -> motivo e niente suono. */
#define FMT_PCM_BE 0x100
static ULONG be32(UBYTE *p) { return ((ULONG)p[0]<<24)|((ULONG)p[1]<<16)|((ULONG)p[2]<<8)|p[3]; }

static ULONG aiff_rate(UBYTE *e)                 /* 80 bit extended -> Hz */
{
    LONG esp = (LONG)((((UWORD)e[0] & 0x7F) << 8) | e[1]) - 16383;
    ULONG m = be32(e + 2);

    if (esp < 0 || esp > 31) return 0;
    return m >> (31 - esp);
}

static int aiff_testata(UBYTE *file, ULONG len, ULONG lung_vera, struct WavTesta *t)
{
    UBYTE *comm = NULL, *data = NULL;
    ULONG commlen = 0, datalen = 0, pos = 12, avail, frames, rate;
    UWORD canali, bit, bps, formato = FMT_PCM_BE;
    int aifc = !memcmp(file + 8, "AIFC", 4);

    while (pos + 8 <= len) {
        ULONG csize = be32(file + pos + 4);

        if (!memcmp(file + pos, "COMM", 4)) { comm = file + pos + 8; commlen = csize; }
        else if (!memcmp(file + pos, "SSND", 4) && pos + 16 <= len) {
            ULONG off = be32(file + pos + 8);
            data = file + pos + 16 + off;
            datalen = (csize > 8 + off) ? csize - 8 - off : 0;
        }
        if (comm && data) break;
        if (csize > lung_vera) break;
        pos += 8 + csize + (csize & 1);
    }
    if (!comm || commlen < 18 || (ULONG)(comm - file) + 18 > len) { wav_motivo(S(VS_W_NOFMT), -1, NULL); return 0; }
    if (!data) { wav_motivo(S(VS_W_NODATA), -1, NULL); return 0; }

    canali = (UWORD)((comm[0] << 8) | comm[1]);
    frames = be32(comm + 2);
    bit    = (UWORD)((comm[6] << 8) | comm[7]);
    rate   = aiff_rate(comm + 8);
    if (aifc && commlen >= 22 && (ULONG)(comm - file) + 22 <= len) {
        UBYTE *c = comm + 18;
        if (!memcmp(c, "sowt", 4)) formato = 1;
        else if (memcmp(c, "NONE", 4) && memcmp(c, "twos", 4)) {
            char nome[5];
            memcpy(nome, c, 4); nome[4] = 0;
            wav_motivo(S(VS_W_FMT1), -1, nome);
            return 0;
        }
    }
    if (!canali) { wav_motivo(S(VS_W_NOCH), -1, NULL); return 0; }
    if (rate < 1000 || rate > 192000) { wav_motivo(S(VS_W_RATE1), (long)rate, S(VS_W_RATE2)); return 0; }
    bps = (UWORD)((bit + 7) / 8);
    if (bps < 1 || bps > 4) { wav_motivo(S(VS_W_BITS1), (long)bit, S(VS_W_BITS2)); return 0; }
    if (formato == 1 && bps == 1) formato = FMT_PCM_BE;   /* 8 bit sowt: gia' con segno */

    avail = (lung_vera > (ULONG)(data - file)) ? lung_vera - (ULONG)(data - file) : 0;
    if (!datalen || datalen > avail) datalen = avail;
    if (frames && frames * bps * canali < datalen) datalen = frames * bps * canali;

    t->data = data; t->datalen = datalen; t->rate = rate;
    t->formato = formato; t->canali = canali; t->bit = bit; t->bps = bps;
    return 1;
}

static int e_audio(UBYTE *f, ULONG n)            /* RIFF/WAVE o FORM/AIFF|AIFC */
{
    if (n < 12) return 0;
    if (!memcmp(f, "RIFF", 4) && !memcmp(f + 8, "WAVE", 4)) return 1;
    if (!memcmp(f, "FORM", 4) && (!memcmp(f + 8, "AIFF", 4) || !memcmp(f + 8, "AIFC", 4))) return 2;
    return 0;
}

static int wav_testata(UBYTE *file, ULONG len, ULONG lung_vera, struct WavTesta *t)
{
    return (e_audio(file, len) == 2) ? aiff_testata(file, len, lung_vera, t)
                                     : wav_testata_riff(file, len, lung_vera, t);
}

/* 8 bit in uscita solo per il PCM a 8 bit */
#define USCITA_BIT(t) ((UWORD)(((t)->formato == 1 || (t)->formato == FMT_PCM_BE) && (t)->bps == 1 ? 8 : 16))

/* converte `frames` fotogrammi da `s` (formato del file) a `dst`
   (8 bit con segno oppure 16 bit big-endian, 1 o 2 canali). Usata sia per il
   file intero sia per i blocchi della riproduzione in streaming. */
static void wav_converti(UBYTE *s, ULONG frames, struct WavTesta *t,
                         UWORD outch, UWORD outbit, void *dst)
{
    ULONG f;
    UWORD canali = t->canali, bps = t->bps, formato = t->formato;

    /* PORT 1.1 (25/11/26): i due casi piu' comuni (PCM 8 bit e 16 bit, 1 o
       2 canali, nessun canale da scartare) sono un lavoro su tutto il
       blocco: ammx_uso.c li fa con l'AMMX del 68080 se l'interruttore Audio
       e' acceso, altrimenti con lo stesso ciclo 68k di sempre. */
    if (formato == 1 && outch == canali && bps == outbit / 8) {
        if (outbit == 8) ammx_segno8(s, (UBYTE *)dst, frames * canali);
        else             ammx_scambia16(s, (UBYTE *)dst, frames * canali * 2);
        return;
    }
    if (formato == FMT_PCM_BE && outch == canali && bps == outbit / 8) {
        CopyMem(s, dst, frames * canali * bps);    /* AIFF: gia' come lo vuole AHI */
        return;
    }
    if (outbit == 8) {                              /* PCM 8 bit: senza segno -> con segno */
        UBYTE *d = (UBYTE *)dst;

        for (f = 0; f < frames; f++, s += canali) {
            UBYTE k = (formato == FMT_PCM_BE) ? 0 : 128;  /* AIFF: gia' con segno */
            *d++ = (UBYTE)(s[0] - k);
            if (outch == 2) *d++ = (UBYTE)(s[1] - k);
        }
    }
    else {
        WORD *d = (WORD *)dst;
        UWORD c;

        for (f = 0; f < frames; f++, s += (ULONG)bps * canali) {
            for (c = 0; c < outch; c++) {
                UBYTE *q = s + (ULONG)c * bps;
                WORD v;

                if (formato == 1) {
                    /* i due byte piu' significativi (little-endian: in fondo) */
                    /* PORT 1.1.1: 8 bit senza segno -> 16 (Arne: stereo solo a 16 bit) */
                    if (bps == 1) v = (WORD)((UWORD)(q[0] ^ 0x80) << 8);
                    else if (bps == 2) v = (WORD)(((UWORD)q[1] << 8) | q[0]);
                    else          v = (WORD)(((UWORD)q[bps - 1] << 8) | q[bps - 2]);
                }
                else if (formato == FMT_PCM_BE) v = (bps == 1) ? (WORD)((UWORD)q[0] << 8)
                                                               : (WORD)(((UWORD)q[0] << 8) | q[1]);
                else if (formato == 3) v = (bps == 4) ? wav_f32(q) : wav_f64(q);
                else if (formato == 6) v = wav_alaw(q[0]);
                else                   v = wav_ulaw(q[0]);
                *d++ = v;
            }
        }
    }
}

static int wav_decodifica(UBYTE *file, ULONG len, void **out, ULONG *outlen,
                          ULONG *rate_out, ULONG *tipo_out, UWORD *canali_out, UWORD *bit_out)
{
    struct WavTesta t;
    UBYTE *data;
    ULONG datalen, frames, rate;
    UWORD formato, canali, bps, outch, outbit;
    void *conv;

    if (!wav_testata(file, len, len, &t)) return 0;
    data = t.data; datalen = t.datalen; rate = t.rate;
    formato = t.formato; canali = t.canali; bps = t.bps;
    if (datalen > len - (ULONG)(data - file)) datalen = len - (ULONG)(data - file);

    outch  = (UWORD)((canali > 2) ? 2 : canali);
    outbit = USCITA_BIT(&t);
    frames = datalen / ((ULONG)bps * canali);
    if (!frames) { wav_motivo(S(VS_W_NOSAMPLES), -1, NULL); return 0; }

    *outlen = frames * outch * (outbit / 8);
    if (!(conv = AllocVec(*outlen + 4, MEMF_PUBLIC | MEMF_CLEAR))) {
        wav_motivo(S(VS_W_NOMEM), (long)(*outlen / 1024), " KB)");
        return 0;
    }

    wav_converti(data, frames, &t, outch, outbit, conv);

    if (outbit == 8) *tipo_out = (outch == 2) ? AHIST_S8S  : AHIST_M8S;
    else             *tipo_out = (outch == 2) ? AHIST_S16S : AHIST_M16S;
    *out = conv;
    *rate_out = rate;
    *canali_out = outch;
    *bit_out = outbit;
    return 1;
}

/* WAV INFO (pagina Audio del Vampire Center): descrive il file senza
   suonarlo. `testa` = primi byte del file, `lung_vera` = lunghezza intera.
   1 = DOpus lo sa suonare. La frase va in out. */
int ahi_wav_info(UBYTE *testa, ULONG len, ULONG lung_vera, char *out)
{
    struct WavTesta t;
    static const char *nome_fmt[8] = { "?", "PCM", "?", "float", "?", "?", "A-law", "mu-law" };
    char *p = out;
    ULONG frames, decimi;

    ahi_wav_motivo[0] = 0;
    out[0] = 0;
    if (!e_audio(testa, len)) {
        acat(out, S(VS_W_NOTWAV));
        return 0;
    }
    if (!wav_testata(testa, len, lung_vera, &t)) {
        acat(out, ahi_wav_motivo);
        return 0;
    }
    frames = t.datalen / ((ULONG)t.bps * t.canali);
    decimi = t.rate ? (frames * 10UL) / t.rate : 0;

    p = acat(p, (t.formato == FMT_PCM_BE) ? "AIFF PCM" : nome_fmt[t.formato & 7]); p = acat(p, " ");
    p = anum(p, (long)t.bit);             p = acat(p, " bit, ");
    p = anum(p, (long)t.canali);          p = acat(p, (t.canali == 1) ? S(VS_W_CH1) : S(VS_W_CHN));
    p = anum(p, (long)t.rate);            p = acat(p, " Hz, ");
    p = anum(p, (long)(decimi / 10));     p = acat(p, ".");
    p = anum(p, (long)(decimi % 10));     p = acat(p, S(VS_W_PLAYS));
    if ((t.formato != 1 && t.formato != FMT_PCM_BE) || (t.bit != 8 && t.bit != 16)) p = acat(p, S(VS_W_CONV16));
    if (t.canali > 2) p = acat(p, S(VS_W_FIRST2));
    return 1;
}

void (*ahi_avanza)(ULONG ms_fatti, ULONG ms_totali) = NULL;

/* PORT 1.1 (28/11/26): loop = 1 ricomincia da capo (LoopPlay con Arne) */
static int ahi_wav_play_l(UBYTE *file, ULONG len, int loop);
int ahi_wav_play(UBYTE *file, ULONG len) { return ahi_wav_play_l(file, len, 0); }

static int ahi_wav_play_l(UBYTE *file, ULONG len, int loop)
{
    ULONG datalen = 0, rate = 10000;
    UWORD canali = 1, bit = 8;
    ULONG tipo;
    void *conv;

    ahi_wav_motivo[0] = 0;
    if (!e_audio(file, len))
        return 0;

    if (!wav_decodifica(file, len, &conv, &datalen, &rate, &tipo, &canali, &bit)) {
        dtrace(ahi_wav_motivo); dtrace("\n");
        return -1;
    }

    dtrace("WAV: PCM via AHI, una richiesta\n");

    /* durata attesa: byte / (canali * byte per campione) / rate */
    {
        ULONG frame = (ULONG)canali * (ULONG)(bit / 8);
        ULONG campioni = frame ? datalen / frame : 0;

        /* senza superare i 32 bit: 14 milioni di campioni x 1000 non ci stanno */
        ahi_last_atteso = rate ? (campioni / rate) * 1000UL + ((campioni % rate) * 1000UL) / rate : 0;
        ahi_last_bytes  = datalen;
    }

    {
        struct DateStamp ds0, ds1;
        char msg[160], *p;

        DateStamp(&ds0);

        if (!ahi_play_typed(conv, datalen, rate, 64, tipo)) {
            ahi_last_ms = 0;
            FreeVec(conv);
            wav_motivo(S(VS_W_REJECT), -1, NULL);
            return -1;
        }

        /* traccia: cosa e' stato chiesto al device */
        p = msg;
        p = acat(p, "WAV: AHI tipo "); p = anum(p, (long)tipo);
        p = acat(p, ", ");            p = anum(p, (long)rate);
        p = acat(p, " Hz, ");         p = anum(p, (long)canali);
        p = acat(p, " canali, ");     p = anum(p, (long)bit);
        p = acat(p, " bit, ");        p = anum(p, (long)datalen);
        p = acat(p, " byte\n");
        dtrace(msg);

        /* PORT (11/11/26 sera): Wait() CONSUMA i segnali che ritorna: il
           Ctrl-C arrivato durante l'attesa va preso dal suo valore di ritorno,
           altrimenti SetSignal() al giro dopo lo trova gia' azzerato e il
           suono non si ferma piu' (visto con un WAV da 5 minuti). */
        ULONG presi = 0;

        for (;;) {
            int ferma = 0;
            ULONG attesa;

#ifndef AHIMODULE
            /* dentro DOpus: ESC o un clic fermano il WAV, come per gli 8SVX
               (ahi_play_wait). Prima si fermava solo con Ctrl-C. */
            while (Window && getintuimsg()) {
                ULONG class = IMsg->Class;
                USHORT code = IMsg->Code;

                ReplyMsg((struct Message *)IMsg);
                if ((class == IDCMP_MOUSEBUTTONS && (code == SELECTDOWN || code == MENUDOWN)) ||
                    (class == IDCMP_RAWKEY && (code == 0x45 || code == 0x40)))
                    ferma = 1;
            }
#endif
            if (ferma || ((presi | SetSignal(0, SIGBREAKF_CTRL_C)) & SIGBREAKF_CTRL_C)) {
                TraceLine("audio: stop richiesto -> reset dell'unita'\n");
                /* PORT (12/11/26): prima AbortIO/WaitIO (CloseDevice non deve
                   trovare una IO pendente), poi il reset dell'unita' che spegne
                   davvero il flusso, una pausa come nello streaming, e SOLO ALLORA
                   si libera il buffer: prima restava allocato a ogni stop (con un
                   WAV grande, decine di MB persi ogni volta). */
                ahi_abort();
                ahi_reset();
                Delay(2);
                FreeVec(conv);
                DateStamp(&ds1);
                ahi_last_ms = ds_ms(&ds1) - ds_ms(&ds0);
                return 1;
            }
            if (ahi_finished()) {
                /* PORT 1.1: LoopPlay con Arne: si rimanda lo stesso suono */
                if (loop && arne_modo && ahi_play_typed(conv, datalen, rate, 64, tipo)) continue;
                break;
            }
            /* PORT 1.1: avanzamento anche qui (con Arne non c'e' streaming) */
            if (arne_modo && ahi_avanza) {
                static ULONG ultimo = 0;
                ULONG ms = ahi_arne_ms();
                if (ms < ultimo || ms - ultimo >= 250) { ultimo = ms; ahi_avanza(ms, ahi_last_atteso); }
            }
            attesa = SIGBREAKF_CTRL_C;
            if (ahi_port) attesa |= 1L << ahi_port->mp_SigBit;
#ifndef AHIMODULE
            if (Window) attesa |= 1L << Window->UserPort->mp_SigBit;
#endif
            if (ahi_port && !arne_modo) presi = Wait(attesa);
            else Delay(1);
        }

        DateStamp(&ds1);
        ahi_last_ms = ds_ms(&ds1) - ds_ms(&ds0);

        /* la riga che dice tutto: troncato o no? */
        p = msg;
        p = acat(p, "WAV: finito in "); p = anum(p, (long)ahi_last_ms);
        p = acat(p, " ms (attesi ");    p = anum(p, (long)ahi_last_atteso);
        p = acat(p, "), errore ");      p = anum(p, (long)ahi_last_error);
        p = acat(p, "\n");
        dtrace(msg);
    }

    FreeVec(conv);
    return 1;
}

/* ======================================================================
 * PORT (11/11/26 sera): WAV IN STREAMING, SENZA ATTESA INIZIALE.
 *
 * Prima DOpus leggeva TUTTO il file e lo convertiva prima di suonare: con
 * un WAV da 57 MB qualche secondo di silenzio ("come se bufferizzasse").
 * Ora si legge solo l'intestazione, poi blocchi da ~1 s: due richieste AHI
 * collegate con ahir_Link, cosi' la seconda parte nell'istante esatto in cui
 * finisce la prima (niente buchi: i buchi delle prove precedenti venivano
 * dall'aspettare la fine di un blocco PRIMA di mandare il successivo).
 *
 * Mentre suona il blocco A si legge e si converte il B, e viceversa.
 * Arresto: ESC/clic (in DOpus) o Ctrl-C -> AbortIO di entrambe + ahi_reset
 * (l'unica cosa che su questo driver spegne davvero il flusso).
 *
 * Ritorno: 1 = suonato (o fermato), 0 = non e' un WAV, -1 = WAV non
 * suonabile (motivo in ahi_wav_motivo). Con loop = 1 ricomincia da capo
 * finche' non lo si ferma (LoopPlay).
 * ====================================================================== */
#define WAV_TESTA_STREAM  (64UL * 1024UL)

/* PORT 1.1 (26/11/26): avanzamento durante lo streaming. DirectoryOpus lo
   imposta per scrivere nome, barra e tempo nella riga di stato; NULL negli
   altri programmi (Vampire Center, WavPlay). ms = gia' mandati ad AHI. */
/* (definita piu' su, prima di ahi_wav_play_l) */

/* ======================================================================
 * PORT 1.1.1 (30/11/26): UNA SORGENTE, DUE USCITE.
 *
 * Lo streaming legge da una "sorgente" che consegna fotogrammi gia' pronti
 * (8 bit con segno o 16 bit big-endian, 1 o 2 canali):
 *   - PCM da file: WAV, AIFF/AIFC (NONE, twos, sowt) e, solo con Arne,
 *     8SVX semplice (mono, non compresso, una ottava);
 *   - MP3 (e MP2/MP1) con mpega.library, se l'interruttore e' acceso;
 *   - FLAC con flacdec.library (1.1.2), se l'interruttore e' acceso;
 *   - OGG (1.1.2): Vorbis con tremor.library, Opus con opusfile.library.
 * Le uscite sono due: AHI (richieste collegate, come prima) e Arne diretto
 * (doppio buffer a polling, nuovo). Decisione dell'utente del 30/11: lo
 * streaming su Arne vale per tutti i formati, non solo per i WAV.
 * ====================================================================== */
struct Sorgente {
    int            tipo;            /* 1 = PCM da file, 2 = MP3, 3 = FLAC, 4 = Vorbis, 5 = Opus */
    BPTR           f;
    struct WavTesta t;
    ULONG          offset, resto;   /* PCM: inizio dei dati, byte rimasti */
    UBYTE         *in;              /* PCM: buffer di lettura */
    ULONG          in_cap;
    UWORD          outch, outbit;
    ULONG          rate, ms_tot;
    MPEGA_STREAM  *ms;              /* MP3 */
    WORD          *pcm[2];
    LONG           pcm_n, pcm_i;
    APTR           flac;            /* FLAC */
    UWORD          flac_ch;         /* canali nel file (1..8) */
    OggVorbis_File *vf;             /* Vorbis (i canali stanno in flac_ch) */
    APTR           opus;            /* Opus */
};

/* ---------------------------------------------------------------- MP3 */

/* interruttore: ENV:DOpusMP3 "0" = spento, assente o altro = acceso */
int ahi_mp3_acceso(void)
{
    char b[4];
    LONG n = GetVar((CONST_STRPTR)"DOpusMP3", (STRPTR)b, sizeof(b) - 1, 0);

    return !(n > 0 && b[0] == '0');
}

/* versione della libreria in `out` ("mpega.library 2.6.1 (27.10.2026)").
   1 = c'e' e si apre (la versione 68080 si rifiuta su altre CPU). */
static int lib_versione(const char *nome, char *out, int max)
{
    struct Library *lb;
    int i = 0;

    out[0] = 0;
    if (!(lb = OpenLibrary((CONST_STRPTR)nome, 0))) return 0;
    if (lb->lib_IdString) {
        const char *s = (const char *)lb->lib_IdString;
        while (s[i] && s[i] != '\r' && s[i] != '\n' && i < max - 1) { out[i] = s[i]; i++; }
        out[i] = 0;
    }
    if (!out[0]) {
        char *p = out;
        p = acat(p, nome); p = acat(p, " "); p = anum(p, (long)lb->lib_Version);
        p = acat(p, ".");              anum(p, (long)lb->lib_Revision);
    }
    CloseLibrary(lb);
    return 1;
}

int ahi_mp3_versione(char *out, int max)  { return lib_versione("mpega.library", out, max); }
int ahi_flac_versione(char *out, int max) { return lib_versione("flacdec.library", out, max); }

/* MP3? "ID3" in testa, oppure nome .mp3/.mp2/.mp1/.mpa con un sincronismo
   MPEG audio nei primi 4 KB (un campione grezzo che comincia con $FF non
   deve diventare un MP3) */
static int e_mp3(UBYTE *f, ULONG n, const char *path)
{
    ULONG i, l = strlen(path), lim;
    int ext = 0;

    if (n >= 3 && f[0] == 'I' && f[1] == 'D' && f[2] == '3') return 1;
    if (l > 4 && path[l - 4] == '.' &&
        (path[l - 3] == 'm' || path[l - 3] == 'M') &&
        (path[l - 2] == 'p' || path[l - 2] == 'P') &&
        ((path[l - 1] >= '1' && path[l - 1] <= '3') || path[l - 1] == 'a' || path[l - 1] == 'A')) ext = 1;
    if (!ext) return 0;
    lim = (n > 4096) ? 4096 : n;
    for (i = 0; i + 1 < lim; i++)
        if (f[i] == 0xFF && (f[i + 1] & 0xE0) == 0xE0 && (f[i + 1] & 0x06)) return 1;
    return 0;
}

static int mp3_apri(struct Sorgente *s, const char *path)
{
    MPEGA_CTRL c;

    if (!ahi_mp3_acceso()) { wav_motivo(S(VS_W_MP3OFF), -1, NULL); return -1; }
    if (!MPEGABase && !(MPEGABase = OpenLibrary((CONST_STRPTR)"mpega.library", 2))) {
        wav_motivo(S(VS_W_MP3NOLIB), -1, NULL);
        return -1;
    }
    memset(&c, 0, sizeof(c));
    c.bs_access = NULL;                         /* lettura file della libreria */
    c.layer_1_2.force_mono = 0;
    c.layer_1_2.mono.freq_div = 1;   c.layer_1_2.mono.quality = 2;   c.layer_1_2.mono.freq_max = 48000;
    c.layer_1_2.stereo.freq_div = 1; c.layer_1_2.stereo.quality = 2; c.layer_1_2.stereo.freq_max = 48000;
    c.layer_3 = c.layer_1_2;
    c.check_mpeg = 0;
    c.stream_buffer_size = 0;

    if (!(s->ms = MPEGA_open((char *)path, &c))) {
        wav_motivo(S(VS_W_MP3BAD), -1, NULL);
        return -1;
    }
    if (!(s->pcm[0] = AllocVec(MPEGA_PCM_SIZE * 2 * sizeof(WORD), MEMF_ANY | MEMF_CLEAR))) {
        wav_motivo(S(VS_W_NOMEM2), -1, NULL);
        return -1;
    }
    s->pcm[1] = s->pcm[0] + MPEGA_PCM_SIZE;
    s->outch  = (UWORD)((s->ms->dec_channels == 2) ? 2 : 1);
    s->outbit = 16;
    s->rate   = (ULONG)s->ms->dec_frequency;
    s->ms_tot = s->ms->ms_duration;
    if (s->rate < 1000 || s->rate > 192000) {
        wav_motivo(S(VS_W_RATE1), (long)s->rate, S(VS_W_RATE2));
        return -1;
    }
    s->tipo = 2;
    {
        char msg[140], *p = msg;
        p = acat(p, "MP3: layer ");   p = anum(p, (long)s->ms->layer);
        p = acat(p, ", ");            p = anum(p, (long)s->ms->bitrate);
        p = acat(p, " kbit/s, ");     p = anum(p, (long)s->rate);
        p = acat(p, " Hz, canali ");  p = anum(p, (long)s->outch);
        p = acat(p, ", ms ");         p = anum(p, (long)s->ms_tot);
        p = acat(p, "\n");
        dtrace(msg);
    }
    return 1;
}

/* Vampire Center, Info WAV su un MP3: 1 = e' un MP3 (frase in out) */
int ahi_mp3_info(const char *path, UBYTE *testa, ULONG n, char *out)
{
    struct Sorgente s;
    char *p = out;
    ULONG sec;

    out[0] = 0;
    if (!e_mp3(testa, n, path)) return 0;
    memset(&s, 0, sizeof(s));
    ahi_wav_motivo[0] = 0;
    if (mp3_apri(&s, path) <= 0) acat(out, ahi_wav_motivo);
    else {
        sec = s.ms_tot / 1000UL;
        p = acat(p, "MP3 layer ");   p = anum(p, (long)s.ms->layer);
        p = acat(p, ", ");           p = anum(p, (long)s.ms->bitrate);
        p = acat(p, " kbit/s, ");    p = anum(p, (long)s.rate);
        p = acat(p, " Hz, ");        p = anum(p, (long)s.outch);
        p = acat(p, (s.outch == 1) ? S(VS_W_CH1) : S(VS_W_CHN));
        p = anum(p, (long)(sec / 60)); p = acat(p, ":");
        if (sec % 60 < 10) p = acat(p, "0");
        p = anum(p, (long)(sec % 60));
    }
    if (s.ms) MPEGA_close(s.ms);
    if (s.pcm[0]) FreeVec(s.pcm[0]);
    if (MPEGABase) { CloseLibrary(MPEGABase); MPEGABase = NULL; }
    return 1;
}

/* ---------------------------------------------------------------- FLAC */

#define FLAC_PEZZO 2048             /* fotogrammi per volta con 3..8 canali */

/* interruttore: ENV:DOpusFLAC "0" = spento, assente o altro = acceso */
int ahi_flac_acceso(void)
{
    char b[4];
    LONG n = GetVar((CONST_STRPTR)"DOpusFLAC", (STRPTR)b, sizeof(b) - 1, 0);

    return !(n > 0 && b[0] == '0');
}

/* FLAC? "fLaC" in testa, o dopo un'etichetta ID3v2 (se e' piu' lunga di
   quello che abbiamo letto, basta il nome .flac). Va chiesto PRIMA di e_mp3(),
   che prende per MP3 qualunque file con "ID3". */
static int e_flac(UBYTE *f, ULONG n, const char *path)
{
    ULONG l = strlen(path), p;

    if (n >= 4 && !memcmp(f, "fLaC", 4)) return 1;
    if (n < 10 || memcmp(f, "ID3", 3)) return 0;
    p = 10 + (((ULONG)(f[6] & 127) << 21) | ((ULONG)(f[7] & 127) << 14) |
              ((ULONG)(f[8] & 127) << 7) | (ULONG)(f[9] & 127));
    if (f[5] & 0x10) p += 10;                   /* coda dell'etichetta */
    if (p + 4 <= n) return !memcmp(f + p, "fLaC", 4);
    return l > 5 && !Stricmp((STRPTR)path + l - 5, (STRPTR)".flac");
}

static int flac_apri(struct Sorgente *s, const char *path, struct FLACDecInfo *fi)
{
    if (!ahi_flac_acceso()) { wav_motivo(S(VS_W_FLACOFF), -1, NULL); return -1; }
    if (!FLACDecBase && !(FLACDecBase = OpenLibrary((CONST_STRPTR)"flacdec.library", 1))) {
        wav_motivo(S(VS_W_FLACNOLIB), -1, NULL);
        return -1;
    }
    memset(fi, 0, sizeof(*fi));
    if (!(s->flac = FLACDecOpenFile((CONST_STRPTR)path, fi)) ||
        fi->fdi_Channels < 1 || fi->fdi_Channels > 8) {
        wav_motivo(S(VS_W_FLACBAD), -1, NULL);
        return -1;
    }
    s->flac_ch = fi->fdi_Channels;
    s->outch   = (UWORD)((s->flac_ch >= 2) ? 2 : 1);
    s->outbit  = 16;
    s->rate    = fi->fdi_SampleRate;
    if (s->rate < 1000 || s->rate > 192000) {
        wav_motivo(S(VS_W_RATE1), (long)s->rate, S(VS_W_RATE2));
        return -1;
    }
    /* da 3 a 8 canali: si decodifica a pezzi e si tengono i primi due */
    if (s->flac_ch > 2 &&
        !(s->pcm[0] = AllocVec(FLAC_PEZZO * s->flac_ch * sizeof(WORD), MEMF_ANY))) {
        wav_motivo(S(VS_W_NOMEM2), -1, NULL);
        return -1;
    }
    if (!fi->fdi_TotalFramesHi)
        s->ms_tot = (fi->fdi_TotalFramesLo / s->rate) * 1000UL +
                    ((fi->fdi_TotalFramesLo % s->rate) * 1000UL) / s->rate;
    s->tipo = 3;
    {
        char msg[140], *p = msg;
        p = acat(p, "FLAC: ");        p = anum(p, (long)s->rate);
        p = acat(p, " Hz, bit ");     p = anum(p, (long)fi->fdi_BitsPerSample);
        p = acat(p, ", canali ");     p = anum(p, (long)s->flac_ch);
        p = acat(p, ", ms ");         p = anum(p, (long)s->ms_tot);
        p = acat(p, "\n");
        dtrace(msg);
    }
    return 1;
}

static void flac_chiudi(struct Sorgente *s)
{
    if (s->flac)     { FLACDecClose(s->flac); s->flac = NULL; }
    if (FLACDecBase) { CloseLibrary(FLACDecBase); FLACDecBase = NULL; }
}

/* fino a `max` fotogrammi a 16 bit, 1 o 2 canali. 0 = finito. */
static ULONG flac_leggi(struct Sorgente *s, WORD *d, ULONG max)
{
    ULONG fatti = 0;

    while (fatti < max) {
        LONG voglio = (LONG)(max - fatti), k, i;

        if (s->flac_ch <= 2) {
            k = FLACDecRead(s->flac, d, voglio);
            if (k <= 0) break;
            d += k * s->flac_ch;
        }
        else {
            WORD *q = s->pcm[0];

            if (voglio > FLAC_PEZZO) voglio = FLAC_PEZZO;
            k = FLACDecRead(s->flac, q, voglio);
            if (k <= 0) break;
            for (i = 0; i < k; i++, q += s->flac_ch) { *d++ = q[0]; *d++ = q[1]; }
        }
        fatti += (ULONG)k;
    }
    return fatti;
}

/* Vampire Center, Info WAV su un FLAC: 1 = e' un FLAC (frase in out) */
int ahi_flac_info(const char *path, UBYTE *testa, ULONG n, char *out)
{
    struct Sorgente s;
    struct FLACDecInfo fi;
    char *p = out;
    ULONG sec;

    out[0] = 0;
    if (!e_flac(testa, n, path)) return 0;
    memset(&s, 0, sizeof(s));
    ahi_wav_motivo[0] = 0;
    if (flac_apri(&s, path, &fi) <= 0) acat(out, ahi_wav_motivo);
    else {
        sec = s.ms_tot / 1000UL;
        p = acat(p, "FLAC ");        p = anum(p, (long)fi.fdi_BitsPerSample);
        p = acat(p, " bit, ");       p = anum(p, (long)s.rate);
        p = acat(p, " Hz, ");        p = anum(p, (long)s.flac_ch);
        p = acat(p, (s.flac_ch == 1) ? S(VS_W_CH1) : S(VS_W_CHN));
        p = anum(p, (long)(sec / 60)); p = acat(p, ":");
        if (sec % 60 < 10) p = acat(p, "0");
        p = anum(p, (long)(sec % 60));
    }
    flac_chiudi(&s);
    if (s.pcm[0]) FreeVec(s.pcm[0]);
    return 1;
}

/* ----------------------------------------------------------------- OGG */

/* Il contenitore e' lo stesso ("OggS"), dentro c'e' un codec o un altro: lo
   dice il primo pacchetto. 0 = non e' Ogg, 4 = Vorbis, 5 = Opus, -1 = altro. */
static int e_ogg(UBYTE *f, ULONG n)
{
    ULONG p;

    if (n < 27 || memcmp(f, "OggS", 4)) return 0;
    p = 27 + f[26];
    if (p + 8 > n) return -1;
    if (!memcmp(f + p, "\001vorbis", 7)) return 4;
    if (!memcmp(f + p, "OpusHead", 8))   return 5;
    return -1;
}

/* il file lo legge Tremor da qui (dati = BPTR); lo chiudiamo noi */
static size_t ogg_cb_read(void *d, size_t dim, size_t quanti, void *f)
{
    LONG n;

    if (!dim || !quanti) return 0;
    n = Read((BPTR)f, d, (LONG)(dim * quanti));
    return (n > 0) ? (size_t)n / dim : 0;
}

static int ogg_cb_seek(void *f, ogg_int64_t o, int da)
{
    return (Seek((BPTR)f, (LONG)o, (da == 0) ? OFFSET_BEGINNING :
                 (da == 1) ? OFFSET_CURRENT : OFFSET_END) == -1) ? -1 : 0;
}

static int  ogg_cb_close(void *f) { (void)f; return 0; }
static long ogg_cb_tell(void *f)  { return (long)Seek((BPTR)f, 0, OFFSET_CURRENT); }

static int ogg_apri(struct Sorgente *s, const char *path, int quale)
{
    ogg_int64_t tot = 0;
    int err = 0;

    if (quale < 0) { wav_motivo(S(VS_W_OGGBAD), -1, NULL); return -1; }
    if (quale == 4) {
        vorbis_info *vi;
        ov_callbacks cb;

        if (!TremorBase && !(TremorBase = OpenLibrary((CONST_STRPTR)"tremor.library", 1))) {
            wav_motivo(S(VS_W_NOTREMOR), -1, NULL);
            return -1;
        }
        cb.read_func  = ogg_cb_read;  cb.seek_func = ogg_cb_seek;
        cb.close_func = ogg_cb_close; cb.tell_func = ogg_cb_tell;
        if (!(s->vf = AllocVec(sizeof(OggVorbis_File), MEMF_ANY | MEMF_CLEAR))) {
            wav_motivo(S(VS_W_NOMEM2), -1, NULL);
            return -1;
        }
        Seek(s->f, 0, OFFSET_BEGINNING);
        if (OvOpenCallbacks((void *)s->f, s->vf, NULL, 0, &cb) < 0) {
            FreeVec(s->vf); s->vf = NULL;       /* non aperto: niente ov_clear */
            wav_motivo(S(VS_W_OGGBAD), -1, NULL);
            return -1;
        }
        if (!(vi = ov_info(s->vf, -1)) || vi->channels < 1 || vi->channels > 8) {
            wav_motivo(S(VS_W_OGGBAD), -1, NULL);
            return -1;
        }
        s->flac_ch = (UWORD)vi->channels;
        s->rate    = (ULONG)vi->rate;
        OvPcmTotal(s->vf, -1, &tot);
    }
    else {
        if (!OpusFileBase && !(OpusFileBase = OpenLibrary((CONST_STRPTR)"opusfile.library", 1))) {
            wav_motivo(S(VS_W_NOOPUS), -1, NULL);
            return -1;
        }
        if (!(s->opus = OPF_Open(path, &err))) {
            wav_motivo(S(VS_W_OGGBAD), -1, NULL);
            return -1;
        }
        s->flac_ch = 2;                         /* op_read_stereo: sempre 2 */
        s->rate    = 48000;
        OPF_PcmTotal(s->opus, -1, &tot);
    }
    s->outch  = (UWORD)((s->flac_ch >= 2) ? 2 : 1);
    s->outbit = 16;
    if (s->rate < 1000 || s->rate > 192000) {
        wav_motivo(S(VS_W_RATE1), (long)s->rate, S(VS_W_RATE2));
        return -1;
    }
    if (s->flac_ch > 2 &&
        !(s->pcm[0] = AllocVec(FLAC_PEZZO * s->flac_ch * sizeof(WORD), MEMF_ANY))) {
        wav_motivo(S(VS_W_NOMEM2), -1, NULL);
        return -1;
    }
    if (tot > 0) s->ms_tot = (ULONG)(tot * 1000 / s->rate);
    s->tipo = quale;
    {
        char msg[140], *p = msg;
        p = acat(p, (quale == 4) ? "OGG Vorbis: " : "OGG Opus: "); p = anum(p, (long)s->rate);
        p = acat(p, " Hz, canali ");  p = anum(p, (long)s->flac_ch);
        p = acat(p, ", ms ");         p = anum(p, (long)s->ms_tot);
        p = acat(p, "\n");
        dtrace(msg);
    }
    return 1;
}

static void ogg_chiudi(struct Sorgente *s)
{
    if (s->vf)        { ov_clear(s->vf); FreeVec(s->vf); s->vf = NULL; }
    if (s->opus)      { OPF_Free(s->opus); s->opus = NULL; }
    if (TremorBase)   { CloseLibrary(TremorBase); TremorBase = NULL; }
    if (OpusFileBase) { CloseLibrary(OpusFileBase); OpusFileBase = NULL; }
}

/* come flac_leggi. Un pezzo rovinato si salta. */
static ULONG ogg_leggi(struct Sorgente *s, WORD *d, ULONG max)
{
    ULONG fatti = 0;
    int errori = 0;

    while (fatti < max) {
        LONG voglio = (LONG)(max - fatti), k, i;

        if (s->tipo == 5) {
            k = OPF_ReadStereo(s->opus, d, (int)(voglio * 2));
            if (k == 0) break;
            if (k < 0) {
                if (k != OPF_HOLE || ++errori > 64) break;
                continue;
            }
            d += k * 2;
        }
        else {
            WORD *q = (s->flac_ch > 2) ? s->pcm[0] : d;
            int bs = 0;

            if (voglio > FLAC_PEZZO) voglio = FLAC_PEZZO;
            k = ov_read(s->vf, (char *)q, (int)(voglio * s->flac_ch * sizeof(WORD)), &bs);
            if (k == 0) break;
            if (k < 0) { if (++errori > 64) break; continue; }
            {   /* flussi in catena: se i canali cambiano ci si ferma li' */
                vorbis_info *vi = ov_info(s->vf, -1);
                if (!vi || vi->channels != (int)s->flac_ch) break;
            }
            k /= (LONG)(s->flac_ch * sizeof(WORD));
            if (s->flac_ch <= 2) d += k * s->flac_ch;
            else {
                /* ordine Vorbis: 3, 5, 6.. canali = sinistro, centro, destro */
                int ds = (s->flac_ch == 4) ? 1 : 2;
                for (i = 0; i < k; i++, q += s->flac_ch) { *d++ = q[0]; *d++ = q[ds]; }
            }
        }
        errori = 0;
        fatti += (ULONG)k;
    }
    return fatti;
}

/* Vampire Center, Info su un OGG: 1 = e' un Ogg (frase in out) */
int ahi_ogg_info(const char *path, UBYTE *testa, ULONG n, char *out)
{
    struct Sorgente s;
    char *p = out;
    ULONG sec;
    int quale = e_ogg(testa, n);

    out[0] = 0;
    if (!quale) return 0;
    memset(&s, 0, sizeof(s));
    ahi_wav_motivo[0] = 0;
    s.f = Open((CONST_STRPTR)path, MODE_OLDFILE);
    if (!s.f || ogg_apri(&s, path, quale) <= 0) acat(out, ahi_wav_motivo);
    else {
        sec = s.ms_tot / 1000UL;
        p = acat(p, (quale == 4) ? "OGG Vorbis, " : "OGG Opus, ");
        p = anum(p, (long)s.rate);   p = acat(p, " Hz, ");
        p = anum(p, (long)s.flac_ch);
        p = acat(p, (s.flac_ch == 1) ? S(VS_W_CH1) : S(VS_W_CHN));
        p = anum(p, (long)(sec / 60)); p = acat(p, ":");
        if (sec % 60 < 10) p = acat(p, "0");
        p = anum(p, (long)(sec % 60));
    }
    ogg_chiudi(&s);
    if (s.pcm[0]) FreeVec(s.pcm[0]);
    if (s.f) Close(s.f);
    return 1;
}

/* ---------------------------------------------------------------- 8SVX */

/* 8SVX semplice per lo streaming su Arne: mono (niente CHAN 6), non
   compresso, una ottava sola. Tutto il resto (stereo, Fibonacci, ottave,
   PAN) resta al percorso che carica il file intero (main7.c). 1 = ok. */
static int e_8svx_semplice(UBYTE *f, ULONG n, ULONG tot, struct WavTesta *t)
{
    ULONG pos = 12, rate = 0, csize;
    UBYTE *vhdr = NULL, *body = NULL;
    ULONG bodylen = 0;

    if (n < 12 || memcmp(f, "FORM", 4) || memcmp(f + 8, "8SVX", 4)) return 0;
    while (pos + 8 <= n) {
        csize = be32(f + pos + 4);
        if (!memcmp(f + pos, "VHDR", 4) && csize >= 20 && pos + 8 + 20 <= n) vhdr = f + pos + 8;
        else if (!memcmp(f + pos, "CHAN", 4) && pos + 12 <= n && be32(f + pos + 8) == 6) return 0;
        else if (!memcmp(f + pos, "BODY", 4)) { body = f + pos + 8; bodylen = csize; break; }
        if (csize > tot) return 0;
        pos += 8 + csize + (csize & 1);
    }
    if (!vhdr || !body) return 0;
    if (vhdr[15] != 0) return 0;                /* compresso */
    if (vhdr[14] > 1) return 0;                 /* piu' ottave */
    rate = (ULONG)((vhdr[12] << 8) | vhdr[13]);
    if (rate < 1000) rate = 10000;
    if ((ULONG)(body - f) >= tot) return 0;
    if (!bodylen || bodylen > tot - (ULONG)(body - f)) bodylen = tot - (ULONG)(body - f);

    t->data = body; t->datalen = bodylen; t->rate = rate;
    t->formato = FMT_PCM_BE; t->canali = 1; t->bit = 8; t->bps = 1;
    return 1;
}

/* ------------------------------------------------------------ sorgente */

static void sorgente_chiudi(struct Sorgente *s)
{
    ogg_chiudi(s);                  /* Tremor legge ancora da s->f */
    if (s->f)      { Close(s->f); s->f = 0; }
    if (s->in)     { FreeVec(s->in); s->in = NULL; }
    if (s->ms)     { MPEGA_close(s->ms); s->ms = NULL; }
    flac_chiudi(s);
    if (s->pcm[0]) { FreeVec(s->pcm[0]); s->pcm[0] = s->pcm[1] = NULL; }
    if (MPEGABase) { CloseLibrary(MPEGABase); MPEGABase = NULL; }
}

/* 1 = pronta, 0 = non e' audio nostro (si prosegue come sempre),
   -1 = audio che non si puo' suonare (motivo in ahi_wav_motivo) */
static int sorgente_apri(struct Sorgente *s, const char *path, int arne)
{
    UBYTE *testa;
    LONG n, tot;

    memset(s, 0, sizeof(*s));
    if (!(s->f = Open((CONST_STRPTR)path, MODE_OLDFILE))) return 0;
    Seek(s->f, 0, OFFSET_END);
    tot = Seek(s->f, 0, OFFSET_BEGINNING);
    if (!(testa = AllocVec(WAV_TESTA_STREAM, MEMF_ANY))) { sorgente_chiudi(s); return 0; }
    n = Read(s->f, testa, WAV_TESTA_STREAM);
    if (n < 0) n = 0;

    if (n >= 12 && e_audio(testa, (ULONG)n)) {
        if (!wav_testata(testa, (ULONG)n, (ULONG)tot, &s->t)) {
            dtrace(ahi_wav_motivo); dtrace("\n");
            FreeVec(testa); sorgente_chiudi(s);
            return -1;
        }
    }
    else if (e_flac(testa, (ULONG)n, path)) {    /* PORT 1.1.2 */
        struct FLACDecInfo fi;
        int r;

        FreeVec(testa);
        Close(s->f); s->f = 0;                  /* il file lo apre la libreria */
        if ((r = flac_apri(s, path, &fi)) <= 0) {
            dtrace(ahi_wav_motivo); dtrace("\n");
            sorgente_chiudi(s);
        }
        return r;
    }
    else if (e_ogg(testa, (ULONG)n)) {           /* PORT 1.1.2 */
        int r, quale = e_ogg(testa, (ULONG)n);

        FreeVec(testa);
        if ((r = ogg_apri(s, path, quale)) <= 0) {
            dtrace(ahi_wav_motivo); dtrace("\n");
            sorgente_chiudi(s);
        }
        return r;
    }
    else if (e_mp3(testa, (ULONG)n, path)) {
        int r;

        FreeVec(testa);
        Close(s->f); s->f = 0;                  /* il file lo apre la libreria */
        if ((r = mp3_apri(s, path)) <= 0) {
            dtrace(ahi_wav_motivo); dtrace("\n");
            sorgente_chiudi(s);
        }
        return r;
    }
    else if (!arne || !e_8svx_semplice(testa, (ULONG)n, (ULONG)tot, &s->t)) {
        FreeVec(testa); sorgente_chiudi(s);
        return 0;                               /* non e' audio nostro: altri percorsi */
    }

    s->tipo   = 1;
    s->offset = (ULONG)(s->t.data - testa);
    FreeVec(testa);

    s->outch  = (UWORD)((s->t.canali > 2) ? 2 : s->t.canali);
    s->outbit = USCITA_BIT(&s->t);
    if (arne && s->outch == 2) s->outbit = 16;  /* Arne: stereo solo a 16 bit */
    s->rate   = s->t.rate;
    if (s->t.datalen < (ULONG)s->t.bps * s->t.canali) {
        wav_motivo(S(VS_W_NOSAMPLES), -1, NULL);
        sorgente_chiudi(s);
        return -1;
    }
    {
        ULONG fr = s->t.datalen / ((ULONG)s->t.bps * s->t.canali);
        s->ms_tot = (fr / s->rate) * 1000UL + ((fr % s->rate) * 1000UL) / s->rate;
    }
    Seek(s->f, (LONG)s->offset, OFFSET_BEGINNING);
    s->resto = s->t.datalen;
    return 1;
}

/* PORT 1.1.2: al punto `ms` del brano (0 = da capo). Serve a LoopPlay, e nel
   player a pausa e barra. */
static void sorgente_vai(struct Sorgente *s, ULONG ms)
{
    /* ms -> fotogrammi senza uscire dai 32 bit */
    ULONG fr = (ms / 1000UL) * s->rate + ((ms % 1000UL) * s->rate) / 1000UL;
    ogg_int64_t p = fr;

    switch (s->tipo) {
        case 2: MPEGA_seek(s->ms, ms); s->pcm_n = s->pcm_i = 0; break;
        case 3: FLACDecSeek(s->flac, fr); break;
        case 4: OvPcmSeek(s->vf, &p); break;
        case 5: OPF_PcmSeek(s->opus, &p); break;
        default: {
            ULONG fb = (ULONG)s->t.bps * s->t.canali, b;

            b = (fr < s->t.datalen / fb) ? fr * fb : 0;
            Seek(s->f, (LONG)(s->offset + b), OFFSET_BEGINNING);
            s->resto = s->t.datalen - b;
        }
    }
}

static void sorgente_riavvolgi(struct Sorgente *s) { sorgente_vai(s, 0); }

/* fino a `max` fotogrammi in `dst`, nel formato outch/outbit. 0 = finito. */
static ULONG sorgente_leggi(struct Sorgente *s, void *dst, ULONG max)
{
    if (s->tipo == 1) {
        ULONG fb = (ULONG)s->t.bps * s->t.canali, voglio, frames;
        LONG n;

        if (s->in_cap < max * fb) {
            if (s->in) FreeVec(s->in);
            s->in_cap = 0;
            if (!(s->in = AllocVec(max * fb, MEMF_ANY))) return 0;
            s->in_cap = max * fb;
        }
        voglio = (s->resto < max * fb) ? s->resto : max * fb;
        n = (voglio > 0) ? Read(s->f, s->in, voglio) : 0;
        frames = (n > 0) ? (ULONG)n / fb : 0;
        s->resto -= (n > 0) ? (ULONG)n : s->resto;
        if (frames) wav_converti(s->in, frames, &s->t, s->outch, s->outbit, dst);
        return frames;
    }
    else if (s->tipo == 3) return flac_leggi(s, (WORD *)dst, max);
    else if (s->tipo >= 4) return ogg_leggi(s, (WORD *)dst, max);
    else {
        WORD *d = (WORD *)dst;
        ULONG fatti = 0;
        int errori = 0;

        while (fatti < max) {
            if (s->pcm_i >= s->pcm_n) {
                LONG k = MPEGA_decode_frame(s->ms, (WORD *)s->pcm);   /* inline/MPEGA.h vuole WORD * */

                if (k == MPEGA_ERR_EOF) break;
                if (k < 0) {                    /* frame rovinato: si salta */
                    if (++errori > 64) break;
                    continue;
                }
                errori = 0;
                s->pcm_n = k; s->pcm_i = 0;
                continue;
            }
            if (s->outch == 2) {
                *d++ = s->pcm[0][s->pcm_i];
                *d++ = (s->ms->dec_channels == 2) ? s->pcm[1][s->pcm_i] : s->pcm[0][s->pcm_i];
            }
            else *d++ = s->pcm[0][s->pcm_i];
            s->pcm_i++;
            fatti++;
        }
        return fatti;
    }
}

/* PORT 1.1.2 (20/12/26): quello che serve al player in sottofondo (DOpus_Play).
   Il motore gira in un processo, la finestrella in un altro: qui ci sono solo
   numeri che uno scrive e l'altro legge. */
const char    *ahi_chi       = ARNE_CHI_DOPUS;  /* nome nel registro ArneCanali */
ULONG          ahi_inizio_ms = 0;               /* da dove partire */
int            ahi_respiro   = 0;               /* 1 = decodifica a pezzi */
ULONG          ahi_blocco_ms = 1000;            /* blocchi AHI (volume dal vivo) */
volatile UWORD ahi_inf_tipo = 0, ahi_inf_ch = 0, ahi_inf_bit = 0;
volatile ULONG ahi_inf_rate = 0;
static volatile ULONG pos_base = 0, pos_t0 = 0;
static volatile int   pos_va = 0;

static void pos_segna(ULONG ms)
{
    Forbid();
    pos_base = ms; pos_t0 = arne_ora(); pos_va = 1;
    Permit();
}

/* ms del brano che si sentono adesso */
ULONG ahi_posizione(void)
{
    ULONG b, t;
    int va;

    Forbid();
    b = pos_base; t = pos_t0; va = pos_va;
    Permit();
    if (!va) return b;
    t = arne_ora() - t;
    if (t > 1000UL) t = 1000UL;         /* un blocco: oltre, l'orologio sbaglia */
    b += t;
    if (ahi_last_atteso && b > ahi_last_atteso) b = ahi_last_atteso;
    return b;
}

/* volume 0..100 mentre suona: Arne subito, AHI dal prossimo blocco */
void ahi_volume_vivo(int pct)
{
    ULONG v;

    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    Forbid();
    ahi_volpct = pct;
    if (arne_modo && arne_acceso) {
        v = (ULONG)vol_pct(64) * 0x80UL / 64UL;
        ARNE_VOL = (UWORD)((v << 8) | v);
    }
    Permit();
}

int ahi_volume_ora(void) { leggi_volpct(); return ahi_volpct; }

/* legge `max` fotogrammi. Con ahi_respiro a pezzi, lasciando un attimo agli
   altri programmi e fermandosi subito se arriva Ctrl-C. */
static ULONG sorgente_riempi(struct Sorgente *s, UBYTE *d, ULONG max)
{
    ULONG fatti = 0, n, k, fb = (ULONG)s->outch * (s->outbit / 8);

    if (!ahi_respiro) return sorgente_leggi(s, d, max);
    while (fatti < max) {
        k = max - fatti;
        if (k > 8192UL) k = 8192UL;
        n = sorgente_leggi(s, d + fatti * fb, k);
        fatti += n;
        if (n < k) break;
        if (SetSignal(0, 0) & SIGBREAKF_CTRL_C) break;  /* resta alzato: lo vede chi suona */
        if (fatti < max) Delay(1);
    }
    return fatti;
}

/* ESC / clic in DOpus, Ctrl-C ovunque: 1 = fermare */
static int stream_fermare(ULONG presi)
{
    int ferma = (presi & SIGBREAKF_CTRL_C) ? 1 : 0;

    if (SetSignal(0, SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C) ferma = 1;
#ifndef AHIMODULE
    while (Window && getintuimsg()) {
        ULONG class = IMsg->Class;
        USHORT code = IMsg->Code;

        ReplyMsg((struct Message *)IMsg);
        if ((class == IDCMP_MOUSEBUTTONS && (code == SELECTDOWN || code == MENUDOWN)) ||
            (class == IDCMP_RAWKEY && (code == 0x45 || code == 0x40)))
            ferma = 1;
    }
#endif
    return ferma;
}

/* ======================================================================
 * PORT 1.1.1 (30/11/26): STREAMING SU ARNE, DOPPIO BUFFER A POLLING.
 *
 * Il canale suona in modo RIPETI. Quando Arne prende in carico un blocco
 * accende il nostro bit in INTREQ2R: a quel punto si scrivono PTR/LEN del
 * blocco SUCCESSIVO (Arne li usa alla fine di quello in corso) e si cancella
 * il bit. Il blocco appena finito si riempie di nuovo. Blocchi da ~1 s: c'e'
 * un secondo intero per leggere, convertire o decodificare l'MP3.
 * Alla fine si mette in coda un pezzetto di silenzio: quando Arne lo prende,
 * l'ultimo blocco vero e' suonato tutto e il canale si ferma.
 * Niente interrupt (vettori non documentati), INTENA2 non si tocca, i
 * registri del canale si scrivono soltanto. Canale prenotato in ArneCanali.
 * ====================================================================== */
#define ARNE_SILENZIO 64

static int arne_riempi(struct Sorgente *s, UBYTE *b, ULONG blk, ULONG salto, ULONG fb,
                       ULONG unita, int loop, ULONG *lun, ULONG *frames);

static int arne_stream(struct Sorgente *s, int loop)
{
    UBYTE *buf[3] = { NULL, NULL, NULL };
    ULONG lun[3] = { 0, 0, ARNE_SILENZIO }, fr[3] = { 0, 0, 0 };
    ULONG fb, unita, salto = 1, rate_out, blk, cap, per, base, l, r, fatti = 0;
    ULONG t_evento, ms_blk, eventi = 0;
    UWORD ctrl;
    int suona = -1, prossimo, coda_b, fine = 0, ferma = 0, esito = -1, i, preso = 0;
    const char *come = "finito";

    /* PORT 1.1.1 (30/11/26, revisione): un eventuale suono Arne precedente
       (file intero) si ferma e libera il suo canale e il suo buffer PRIMA di
       prenotare: cosi' non restano due canali nostri, uno dimenticato */
    arne_ferma();

    fb = (ULONG)s->outch * (s->outbit / 8);
    if (s->outbit == 8)      { ctrl = 0; unita = 2; }   /* 8 bit mono   */
    else if (s->outch == 1)  { ctrl = 1; unita = 4; }   /* 16 bit mono  */
    else                     { ctrl = 5; unita = 8; }   /* 16 bit stereo */
    while (s->rate / salto > 60000UL) salto++;          /* Arne arriva a ~60 kHz */
    rate_out = s->rate / salto;
    blk = rate_out;                                     /* ~1 s per blocco */
    cap = blk * salto * fb + unita;
    ms_blk = 1000;

    for (i = 0; i < 2; i++)
        if (!(buf[i] = AllocMem(cap, MEMF_PUBLIC | MEMF_CLEAR))) break;
    if (i < 2 || !(buf[2] = AllocMem(ARNE_SILENZIO, MEMF_PUBLIC | MEMF_CLEAR))) {
        wav_motivo(S(VS_W_NOMEMS), -1, NULL);
        goto via;
    }
    CacheClearE(buf[2], ARNE_SILENZIO, CACRF_ClearD);

    ahi_last_atteso = s->ms_tot;
    ahi_last_bytes  = 0;

    /* riempie il blocco b; 0 = dati finiti */
#define RIEMPI(b) arne_riempi(s, buf[(b)], blk, salto, fb, unita, loop, &lun[(b)], &fr[(b)])

    if (!RIEMPI(0)) { wav_motivo(S(VS_W_NOSAMPLES), -1, NULL); goto via; }
    coda_b = RIEMPI(1) ? 1 : 2;
    if (coda_b == 2) fine = 1;

    if (!arne_prendi_canale()) { wav_motivo(S(VS_W_ARNEBUSY), -1, NULL); goto via; }
    preso = 1;

    per = (ARNE_CLOCK + rate_out / 2) / rate_out;
    if (per < 59) per = 59;
    if (per > 65535) per = 65535;
    base = (ULONG)vol_pct(64) * 0x80UL / 64UL;
    l = r = base;

    ARNE_DMACON2 = ARNE_BIT;                            /* fermo, poi si imposta */
    for (i = 0; i < 50; i++) (void)ARNE_CIAAPRA;
    ARNE_INTREQ2 = ARNE_BIT;                            /* il nostro bit, spento */
    ARNE_PTR  = (ULONG)buf[0];
    ARNE_LEN  = lun[0] / unita;
    ARNE_VOL  = (UWORD)((l << 8) | r);
    ARNE_CTRL = ctrl;                                   /* RIPETI (bit 1 spento) */
    ARNE_PER  = (UWORD)per;
    ARNE_DMACON2 = (UWORD)(0x8000U | ARNE_BIT);
    ARNE_DMACON  = 0x8200;
    arne_acceso = 1;
    arne_visto  = 1;
    prossimo = 0;                                       /* nei registri, in attesa */
    t_evento = arne_ora();
    esito = 1;

    {
        char msg[140], *q = msg;
        q = acat(q, "audio: Arne streaming, canale "); q = anum(q, (long)arne_canale);
        q = acat(q, ", ctrl ");      q = anum(q, (long)ctrl);
        q = acat(q, ", per ");       q = anum(q, (long)per);
        q = acat(q, ", blocchi da "); q = anum(q, (long)(cap / 1024));
        q = acat(q, " KB, salto ");  q = anum(q, (long)salto);
        q = acat(q, "\n");
        dtrace(msg);
    }

    for (;;) {
        ULONG ora;

        if (stream_fermare(0)) { ferma = 1; come = "fermato"; break; }

        if (ARNE_INTREQ2R & ARNE_BIT) {
            int finito = suona;                         /* il blocco appena suonato */

            suona = prossimo;                           /* quello che Arne ha preso */
            eventi++;
            if (finito >= 0 && finito != 2) {
                fatti += fr[finito];
                ahi_last_bytes += fr[finito] * fb;
            }
            if (suona == 2) { ARNE_INTREQ2 = ARNE_BIT; break; }  /* tutto suonato */

            if (fine) prossimo = 2;
            else if (finito < 0) prossimo = coda_b;     /* il B, gia' pieno */
            else if (RIEMPI(finito)) prossimo = finito;
            else { prossimo = 2; fine = 1; }
            if (prossimo == 2) fine = 1;

            ARNE_PTR = (ULONG)buf[prossimo];
            ARNE_LEN = lun[prossimo] / unita;
            ARNE_INTREQ2 = ARNE_BIT;
            t_evento = arne_ora();
            {
                ULONG ms = ahi_inizio_ms + (fatti / rate_out) * 1000UL + ((fatti % rate_out) * 1000UL) / rate_out;
                if (loop && s->ms_tot) ms %= s->ms_tot;
                pos_segna(ms);
            }

            if (ahi_avanza) {
                ULONG ms = (fatti / rate_out) * 1000UL + ((fatti % rate_out) * 1000UL) / rate_out;
                if (loop && s->ms_tot) ms %= s->ms_tot;
                ahi_avanza(ms, s->ms_tot);
            }
            continue;                                   /* subito un altro sguardo */
        }
        if (eventi && !(ARNE_DMACON2R & ARNE_BIT)) { come = "canale spento da altri"; break; }
        ora = arne_ora();
        if (ora - t_evento > 3UL * ms_blk + 2000UL) { come = "fine per tempo"; break; }
        Delay(1);
    }

    {
        char msg[120], *q = msg;
        q = acat(q, "audio: Arne streaming "); q = acat(q, come);
        q = acat(q, ", blocchi "); q = anum(q, (long)eventi);
        q = acat(q, "\n");
        dtrace(msg);
    }

via:
    if (preso) {
        arne_ferma();                                   /* DMA spento, canale libero */
        ARNE_INTREQ2 = ARNE_BIT;                        /* solo il NOSTRO bit */
    }
    for (i = 0; i < 3; i++)
        if (buf[i]) FreeMem(buf[i], (i == 2) ? ARNE_SILENZIO : cap);
    (void)ferma;
    return esito;
#undef RIEMPI
}

/* legge `blk` fotogrammi (dopo il salto), li stringe se si salta, riempie
   di zeri fino a un multiplo di `unita`. 1 = c'e' qualcosa. */
static int arne_riempi(struct Sorgente *s, UBYTE *b, ULONG blk, ULONG salto, ULONG fb,
                       ULONG unita, int loop, ULONG *lun, ULONG *frames)
{
    ULONG n, k, byte, pieno;

    n = sorgente_riempi(s, b, blk * salto);
    if (!n && loop) { sorgente_riavvolgi(s); n = sorgente_riempi(s, b, blk * salto); }
    if (!n) { *lun = 0; *frames = 0; return 0; }
    if (salto > 1) {
        n /= salto;
        for (k = 1; k < n; k++) CopyMem(b + k * salto * fb, b + k * fb, fb);
    }
    if (!n) n = 1;
    byte  = n * fb;
    pieno = ((byte + unita - 1) / unita) * unita;
    if (pieno > byte) memset(b + byte, 0, pieno - byte);
    CacheClearE(b, pieno, CACRF_ClearD);                /* il DMA legge la RAM */
    *lun = pieno;
    *frames = n;
    return 1;
}

/* ======================================================================
 * Streaming via AHI (come dall'11/11, ora sopra la sorgente comune):
 * due richieste collegate con ahir_Link, blocchi da ~1 s.
 * ====================================================================== */
static int ahi_stream(struct Sorgente *s, int loop)
{
    ULONG inviati = 0;
    struct AHIRequest *req[2] = { NULL, NULL };
    void *out[2] = { NULL, NULL };
    ULONG blk_frames, out_bytes, tipo;
    ULONG fr_blk[2] = { 0, 0 }, suonati = 0;
    int esito = -1, cur, attive[2] = { 0, 0 }, fine_dati = 0, ferma = 0, vuoti = 0;

    if (s->outbit == 8) tipo = (s->outch == 2) ? AHIST_S8S  : AHIST_M8S;
    else                tipo = (s->outch == 2) ? AHIST_S16S : AHIST_M16S;

    blk_frames = (s->rate / 100UL) * (ahi_blocco_ms / 10UL);    /* ~1 s per blocco; meno nel player */
    if (blk_frames < 64) blk_frames = 64;
    out_bytes  = blk_frames * s->outch * (s->outbit / 8);
    ahi_last_atteso = s->ms_tot;
    ahi_last_bytes  = 0;

    if (!(out[0] = AllocVec(out_bytes, MEMF_PUBLIC | MEMF_CLEAR)) ||
        !(out[1] = AllocVec(out_bytes, MEMF_PUBLIC | MEMF_CLEAR))) {
        wav_motivo(S(VS_W_NOMEMS), -1, NULL);
        goto via;
    }
    if (!ahi_open()) { wav_motivo(S(VS_W_NOAHI), -1, NULL); goto via; }
    /* PORT (12/11/26): req[0] e' ahi_req: se un suono precedente e' ancora in
       volo lo si chiude qui, poi lo streaming gestisce req[0]/req[1] con
       attive[] e ahi_in_volo resta 0 */
    if (ahi_in_volo) ahi_abort();

    /* la seconda richiesta e' una COPIA della prima, aperta (regola di AHI) */
    req[0] = ahi_req;
    if (!(req[1] = AllocVec(sizeof(struct AHIRequest), MEMF_PUBLIC | MEMF_CLEAR))) {
        wav_motivo(S(VS_W_NOMEM2), -1, NULL);
        goto via;
    }
    CopyMem(ahi_req, req[1], sizeof(struct AHIRequest));

    {
        char msg[160], *p = msg;
        p = acat(p, (s->tipo >= 4) ? "OGG streaming AHI: tipo " :
                    (s->tipo == 3) ? "FLAC streaming AHI: tipo " :
                    (s->tipo == 2) ? "MP3 streaming AHI: tipo " : "WAV streaming: tipo ");
        p = anum(p, (long)tipo);
        p = acat(p, ", ");                   p = anum(p, (long)s->rate);
        p = acat(p, " Hz, blocchi da ");     p = anum(p, (long)(out_bytes / 1024));
        p = acat(p, " KB\n");
        dtrace(msg);
    }

    cur = 0;
    esito = 1;
    {
        struct DateStamp ds;    /* NB: l'orologio di sistema qui corre ~1,2x */
        DateStamp(&ds);
        ahi_last_ms = ds_ms(&ds);
    }

    for (;;) {
        /* 1. riempi e manda il blocco `cur`, se c'e' ancora qualcosa */
        if (!fine_dati && !attive[cur]) {
            ULONG frames = sorgente_riempi(s, out[cur], blk_frames);

            if (!frames && loop && vuoti++ < 1) {       /* LoopPlay: da capo */
                sorgente_riavvolgi(s);
                inviati = 0;
                suonati = 0;
                continue;
            }
            if (!frames) fine_dati = 1;
            else {
                struct AHIRequest *r = req[cur];
                ULONG bytes = frames * s->outch * (s->outbit / 8);

                vuoti = 0;
                fr_blk[cur] = frames;
                CacheClearE(out[cur], bytes, CACRF_ClearD);   /* il DMA legge dalla RAM */
                /* il blocco appena mandato suona DOPO quello in corso: si
                   mostra il tempo fino all'inizio di questo blocco */
                if (ahi_avanza) ahi_avanza((inviati / s->rate) * 1000UL + ((inviati % s->rate) * 1000UL) / s->rate,
                                           ahi_last_atteso);
                inviati += frames;
                ahi_last_bytes += bytes;

                r->ahir_Std.io_Message.mn_Node.ln_Type = NT_MESSAGE;
                r->ahir_Std.io_Command = CMD_WRITE;
                r->ahir_Std.io_Data    = out[cur];
                r->ahir_Std.io_Length  = bytes;
                r->ahir_Std.io_Offset  = 0;
                r->ahir_Std.io_Flags   = 0;
                r->ahir_Std.io_Error   = 0;
                r->ahir_Type      = tipo;
                r->ahir_Frequency = s->rate;
                r->ahir_Volume    = (LONG)(0x10000UL * (ULONG)ahi_volpct / 100UL);   /* PORT 1.1.1 */
                r->ahir_Position  = 0x8000;
                /* collegata all'altra se sta ancora suonando: parte in coda */
                r->ahir_Link      = attive[cur ^ 1] ? req[cur ^ 1] : NULL;
                SendIO((struct IORequest *)r);
                attive[cur] = 1;
                if (!attive[cur ^ 1]) pos_segna(ahi_inizio_ms + (suonati / s->rate) * 1000UL + ((suonati % s->rate) * 1000UL) / s->rate);
                cur ^= 1;
                if (!attive[cur]) continue;         /* subito il secondo blocco */
            }
        }

        if (!attive[0] && !attive[1]) break;        /* tutto suonato */

        /* 2. aspetta: fine di un blocco, Ctrl-C, oppure ESC/clic in DOpus */
        {
            ULONG attesa = SIGBREAKF_CTRL_C | (1L << ahi_port->mp_SigBit), presi;
            int i;

#ifndef AHIMODULE
            if (Window) attesa |= 1L << Window->UserPort->mp_SigBit;
#endif
            presi = Wait(attesa);
            if (stream_fermare(presi)) { ferma = 1; break; }

            /* raccogli le richieste finite (la porta e' in comune) */
            for (i = 0; i < 2; i++) {
                if (attive[i] && CheckIO((struct IORequest *)req[i])) {
                    WaitIO((struct IORequest *)req[i]);
                    ahi_last_error = req[i]->ahir_Std.io_Error;
                    attive[i] = 0;
                    suonati += fr_blk[i];
                    pos_segna(ahi_inizio_ms + (suonati / s->rate) * 1000UL + ((suonati % s->rate) * 1000UL) / s->rate);
                    /* PORT 1.1.2: un altro programma ci ha tolto l'unita'.
                       Prima si continuava a vuoto fino in fondo al file. */
                    if (ahi_last_error) ferma = 1;
                }
            }
            if (ferma) break;
            /* il prossimo da riempire e' quello appena liberato */
            if (!attive[cur ^ 1] && attive[cur]) cur ^= 1;
        }
    }

    {
        struct DateStamp ds;
        DateStamp(&ds);
        ahi_last_ms = ds_ms(&ds) - ahi_last_ms;
    }

    if (ferma) {
        int i;

        for (i = 0; i < 2; i++)
            if (attive[i]) {
                AbortIO((struct IORequest *)req[i]);
                WaitIO((struct IORequest *)req[i]);
                attive[i] = 0;
            }
        dtrace("streaming AHI: fermato\n");
    }
    else dtrace("streaming AHI: finito\n");

via:
    /* req[1] e' una copia: non si chiude, si libera soltanto */
    if (req[1]) FreeVec(req[1]);
    if (ferma) {
        ahi_reset();            /* chiude e riapre l'unita': il flusso si spegne */
        Delay(2);               /* solo dopo si liberano i buffer del DMA */
    }
    if (out[0]) FreeVec(out[0]);
    if (out[1]) FreeVec(out[1]);
    return esito;
}

/* Play di un file audio in streaming. 1 = suonato (o fermato), 0 = non e'
   audio nostro, -1 = non si puo' suonare (motivo in ahi_wav_motivo). */
int ahi_wav_play_file(const char *path, int loop)
{
    struct Sorgente s;
    int r, arne;

    ahi_wav_motivo[0] = 0;
    arne = ahi_open() && arne_modo;
    if ((r = sorgente_apri(&s, path, arne)) <= 0) return r;
    ahi_inf_rate = s.rate;                      /* per la finestrella del player */
    ahi_inf_ch   = (s.tipo == 1) ? s.t.canali : (s.tipo == 2) ? s.outch : s.flac_ch;
    ahi_inf_bit  = (s.tipo == 1) ? (UWORD)(s.t.bps * 8) : 0;
    ahi_inf_tipo = (UWORD)s.tipo;
    if (ahi_inizio_ms) {
        if (s.ms_tot && ahi_inizio_ms >= s.ms_tot) ahi_inizio_ms = 0;
        else sorgente_vai(&s, ahi_inizio_ms);
    }
    ahi_last_atteso = s.ms_tot;
    Forbid(); pos_base = ahi_inizio_ms; pos_va = 0; Permit();
    r = arne ? arne_stream(&s, loop) : ahi_stream(&s, loop);
    { ULONG fin = ahi_posizione(); Forbid(); pos_base = fin; pos_va = 0; Permit(); }
    sorgente_chiudi(&s);
    return r;
}

#ifndef AHIMODULE
/* PORT 1.1.1 (30/11/26): comando interno "MP3" (pulsante, menu, ARexx):
   accende o spegne gli MP3 (ENV:DOpusMP3 e ENVARC:DOpusMP3, come il
   pulsante del Vampire Center) e lo dice nella riga di stato. */
static void formato_scrivi_var(const char *nome, const char *val)
{
    static const char *dove[2] = { "ENV:", "ENVARC:" };
    char path[40];
    BPTR f;
    int i;

    for (i = 0; i < 2; i++) {
        strcpy(path, dove[i]); strcat(path, nome);
        if ((f = Open((CONST_STRPTR)path, MODE_NEWFILE))) { Write(f, (APTR)val, 1); Close(f); }
    }
}

void ahi_mp3_interruttore(void)
{
    char ver[80], frase[160];

    if (ahi_mp3_acceso()) {
        formato_scrivi_var("DOpusMP3", "0");
        dtrace("MP3: spento (comando MP3)\n");
        dostatustext(S(VS_MP3_CMD_OFF));
        return;
    }
    formato_scrivi_var("DOpusMP3", "1");
    dtrace("MP3: acceso (comando MP3)\n");
    if (!ahi_mp3_versione(ver, sizeof(ver))) { dostatustext(S(VS_AU_MP3NONE)); return; }
    lsprintf(frase, S(VS_MP3_CMD_ON), ver);
    dostatustext(frase);
}

/* PORT 1.1.2 (20/12/26): un suono che sappiamo suonare? Serve al doppio clic
   sui file senza classe (MP3 e FLAC finivano nel lettore di testo). Con
   l'interruttore spento, o senza libreria, resta l'azione di prima. */
int ahi_e_suono(const char *path)
{
    UBYTE *testa;
    char ver[80];
    BPTR f;
    LONG n;
    int si = 0;

    if (!(testa = AllocVec(4096, MEMF_ANY))) return 0;
    if ((f = Open((CONST_STRPTR)path, MODE_OLDFILE))) {
        n = Read(f, testa, 4096);
        Close(f);
        if (n >= 12) {
            int og;

            if (e_audio(testa, (ULONG)n)) si = 1;
            else if ((og = e_ogg(testa, (ULONG)n)) > 0)
                si = lib_versione((og == 4) ? "tremor.library" : "opusfile.library", ver, sizeof(ver));
            else if (e_flac(testa, (ULONG)n, path))
                si = ahi_flac_acceso() && ahi_flac_versione(ver, sizeof(ver));
            else if (e_mp3(testa, (ULONG)n, path))
                si = ahi_mp3_acceso() && ahi_mp3_versione(ver, sizeof(ver));
        }
    }
    FreeVec(testa);
    return si;
}

/* PORT 1.1.2: comando interno "FLAC", come "MP3" */
void ahi_flac_interruttore(void)
{
    char ver[80], frase[160];

    if (ahi_flac_acceso()) {
        formato_scrivi_var("DOpusFLAC", "0");
        dtrace("FLAC: spento (comando FLAC)\n");
        dostatustext(S(VS_FLAC_CMD_OFF));
        return;
    }
    formato_scrivi_var("DOpusFLAC", "1");
    dtrace("FLAC: acceso (comando FLAC)\n");
    if (!ahi_flac_versione(ver, sizeof(ver))) { dostatustext(S(VS_AU_FLACNONE)); return; }
    lsprintf(frase, S(VS_FLAC_CMD_ON), ver);
    dostatustext(frase);
}
#endif
