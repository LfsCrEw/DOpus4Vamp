/* DOpus_Vamp.c - "Vampire Center" per Directory Opus 4 Vampire Edition
 *
 * PORT ADDITION (non e' codice originale).
 *
 * v0.4 (11/11/26) - NIENTE PIU' MUI. Il centro e' un requester in stile 1992
 * sulla finestra di DOpus, costruito su port/gui1992 (v2), come AgenteIA:
 * un solo aspetto per tutto DOpus. La versione MUI (0.3) e' archiviata in
 * DOpus/attic/vamp_mui/DOpus_Vamp_mui.c.
 *
 * Pagine (colonna di pulsanti a sinistra, come ConfigOpus):
 *   Macchina        carta d'identita' letta dai registri Apollo ($DFF3xx)  [fatta]
 *   Diagnostica     traccia: livello e cartella (ENV/ENVARC)                [fatta]
 *   Ottimizzazioni  misure ExAll / confronto / ordinamento                  [fatta]
 *   Audio           prove 8 bit / tono / tre note / ferma + WAV info        [fatta]
 *   Immagine        visore: finestra o schermo dedicato + prova IFF         [fatta]
 *
 * Tutte e cinque le pagine sono convertite (11/11/26) e provate sull'Amiga.
 *
 * Il valore di questo programma e' che i numeri sono LETTI dalla macchina,
 * non scritti a mano: modello, revisione del core, clock, chip id, memoria.
 *
 * REGOLA D'ORO (pagata con DOpus_Print): ogni uscita passa da gui_chiudi();
 * senza CloseRequester la finestra di DOpus resta bloccata.
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/execbase.h>
#include <dos/dos.h>
#include <workbench/startup.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <libraries/Picasso96.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/Picasso96.h>
#include <proto/asl.h>
#include <devices/timer.h>   /* PORT 1.1.1: mappa dei canali viva */
#include <libraries/asl.h>
#include <stdio.h>
#include <string.h>

struct Library *P96Base = NULL;   /* per le inline di Picasso96 */

#include "do_vamp_misura.h"
#include "do_vamp_audio.h"
#include "do_vamp_img.h"
#include "do_vamp_ammx.h"   /* PORT 1.1: pagina AMMX */
#include "ammx_uso.h"       /* PORT 1.1: interruttori AMMX di DOpus */
#include "trace.h"
#include "gui1992.h"
#include "vloc.h"
#include "vampid.h"    /* PORT (13/11/26): c'e' un Vampire? */
#include "amigent.h"   /* PORT 1.1: pausa di amigentd durante le misure */
#include "vamp_gadget_ids.h"
#include "asl_pos.h"   /* PORT 1.1: finestre ASL ricordate */

#define VAMP_VERSIONE "1.1.4"
static const char vamp_ver[] = "$VER: DOpus_Vamp " VAMP_VERSIONE " (24.12.2026)";

/* Registri Apollo (SAGA-doc: "index" -> mappa registri).
   Sono a 16 BIT: leggere un longword a $DFF3FC coinvolge anche $DFF3FE e
   restituisce spazzatura (misurato: 0x8001 invece di 0x050D). */
#define APOLLO_CORE_REV   ((volatile UWORD *)0x00DFF3EA)
#define APOLLO_SAGA_CTRL  ((volatile UWORD *)0x00DFF3EC)
#define APOLLO_CHIPID0    ((volatile UWORD *)0x00DFF3F0)
#define APOLLO_VAMPIRE    ((volatile UWORD *)0x00DFF3FC)

static char *vm_porta = NULL;
static int   vm_pagina = VG_PAG_MACCHINA;
/* PORT 1.1.1: timer della mappa dei canali (pagina Audio) */
static struct MsgPort     *tm_porta = NULL;
static struct timerequest *tm_req = NULL;
static int tm_ok = 0, tm_inviato = 0;

/* ---------------------------------------------------------------- Macchina */
static char t_scheda[80], t_core[80], t_clock[80], t_chipid[80],
            t_chip[80], t_fast[80], t_sistema[80], t_schermo[80], t_libreria[80];

static const char *card_name(ULONG v)
{
    switch (v & 0xFF) {
        case 1:  return "V600";
        case 2:  return "V500";
        case 3:  return "V4 (Firebird/Salamander/Phoenix)";
        case 4:  return "V4-1200 (Icedrake)";
        case 5:  return "V4SA";
        case 6:  return "V1200";
        case 7:  return "V4-600 (Manticore)";
        case 8:  return "A6000 (V4 UniCorn)";      /* PORT 1.1.3 */
        default: return "Apollo";                  /* scheda nuova, comunque un 68080 */
    }
}

static void leggi_schermo_pubblico(void)
{
    struct Screen *ps = LockPubScreen(NULL);

    t_schermo[0] = 0;
    if (!ps) { strcpy(t_schermo, S(VS_NO_PUBSCREEN)); return; }
    {
        struct BitMap *bm = ps->RastPort.BitMap;
        struct Library *p96 = OpenLibrary((CONST_STRPTR)"Picasso96API.library", 0);
        ULONG bpp = 0;

        if (p96) {
            P96Base = p96;
            bpp = p96GetBitMapAttr(bm, P96BMA_BITSPERPIXEL);
            P96Base = NULL;
            CloseLibrary(p96);
        }
        if (bpp)
            sprintf(t_schermo, S(VS_SCREEN_RTG),
                    (long)ps->Width, (long)ps->Height, (long)bpp);
        else
            sprintf(t_schermo, S(VS_SCREEN_PLANES),
                    (long)ps->Width, (long)ps->Height, (long)bm->Depth);
    }
    UnlockPubScreen(NULL, ps);
}

static void leggi_macchina(void)
{
    /* PORT (13/11/26): i registri Apollo si leggono SOLO se c'e' un Vampire
       (port/vampid.h); fuori dal Vampire restano a 0 e la pagina lo dice. */
    UWORD v = 0;
    int apollo = vamp_rilevato(&v);
    ULONG card = (v >> 8) & 0xFF, mult = v & 0xFF;  /* alto = scheda, basso = moltiplicatore */
    UWORD core = apollo ? *APOLLO_CORE_REV : 0;
    UWORD ctrl = apollo ? *APOLLO_SAGA_CTRL : 0;
    UWORD c0 = apollo ? *APOLLO_CHIPID0 : 0, c1 = apollo ? *(APOLLO_CHIPID0 + 1) : 0,
          c2 = apollo ? *(APOLLO_CHIPID0 + 2) : 0, c3 = apollo ? *(APOLLO_CHIPID0 + 3) : 0;
    ULONG chip = AvailMem(MEMF_CHIP), chiptot = AvailMem(MEMF_CHIP | MEMF_TOTAL),
          chipbig = AvailMem(MEMF_CHIP | MEMF_LARGEST);
    ULONG fast = AvailMem(MEMF_FAST), fasttot = AvailMem(MEMF_FAST | MEMF_TOTAL),
          fastbig = AvailMem(MEMF_FAST | MEMF_LARGEST);

    if (apollo) sprintf(t_scheda, S(VS_CARD_68080), card_name(card));
    else        sprintf(t_scheda, S(VS_NO_VAMPIRE),
                        (SysBase->AttnFlags & AFF_68040) ? "68040/68060" : "68k");

    sprintf(t_core, S(VS_CORE_REV), (unsigned long)core);
    if (apollo) {
        /* base PAL 7,09379 MHz per il moltiplicatore: e' una stima */
        ULONG khz = mult * 7094UL;

        sprintf(t_clock, S(VS_CLOCK2),
                (unsigned long)mult, (unsigned long)((khz + 500) / 1000));
    }
    else sprintf(t_clock, S(VS_CLOCK_UNKNOWN), (unsigned long)v);

    sprintf(t_chipid, "%04lx %04lx %04lx %04lx  SAGA %04lx  $DFF3FC %04lx",
            (unsigned long)c0, (unsigned long)c1, (unsigned long)c2,
            (unsigned long)c3, (unsigned long)ctrl, (unsigned long)v);
    /* PORT 1.1.3: non riconosciuta: i due valori che lo spiegano (bit 10 di
       AttnFlags = 68080, byte alto di $DFF3FC = scheda) */
    if (!apollo) sprintf(t_chipid, "AttnFlags %04lx   $DFF3FC %04lx",
            (unsigned long)SysBase->AttnFlags, (unsigned long)*APOLLO_VAMPIRE);

    sprintf(t_chip, S(VS_MEM_FREE),
            (unsigned long)(chip / 1024), (unsigned long)(chiptot / 1024),
            (unsigned long)(chipbig / 1024));
    sprintf(t_fast, S(VS_MEM_FREE),
            (unsigned long)(fast / 1024), (unsigned long)(fasttot / 1024),
            (unsigned long)(fastbig / 1024));

    sprintf(t_sistema, "exec %ld.%ld, Kickstart %ld",
            (long)SysBase->LibNode.lib_Version, (long)SysBase->LibNode.lib_Revision,
            (long)SysBase->SoftVer);

    if (DOpusBase)
        sprintf(t_libreria, "dopus4vamp.library %ld.%ld",
                (long)DOpusBase->LibNode.lib_Version, (long)DOpusBase->LibNode.lib_Revision);
    else strcpy(t_libreria, S(VS_NOT_OPEN));

    leggi_schermo_pubblico();
}

/* ------------------------------------------------------------- Diagnostica */
static int leggi_traccia(void)
{
    char buf[8];
    LONG n = GetVar((CONST_STRPTR)"DOpusTrace", (STRPTR)buf, sizeof(buf) - 1, 0);
    int v;

    if (n < 0) return 0;
    buf[n] = 0;
    v = (int)(buf[0] - '0');
    return (v == 1 || v == 2) ? v : 0;
}

/* scrive una variabile in ENV: e ENVARC: (file: non dipende da come SetVar
   tratta un nome nuovo, locale contro globale; lezione della 0.3) */
static void scrivi_var(const char *nome, const char *val)
{
    char path[80];
    BPTR f;

    strcpy(path, "ENV:");    strcat(path, nome);
    if ((f = Open((CONST_STRPTR)path, MODE_NEWFILE))) { Write(f, (APTR)val, strlen(val)); Close(f); }
    strcpy(path, "ENVARC:"); strcat(path, nome);
    if ((f = Open((CONST_STRPTR)path, MODE_NEWFILE))) { Write(f, (APTR)val, strlen(val)); Close(f); }
}

static void imposta_traccia(int livello)
{
    char txt[2];

    txt[0] = (char)('0' + livello);
    txt[1] = 0;
    scrivi_var("DOpusTrace", txt);
}

static void leggi_cartella_tracce(char *out, int max)
{
    LONG n = GetVar((CONST_STRPTR)"DOpusTracePath", (STRPTR)out, max - 1, 0);

    if (n < 0) n = 0;
    out[n] = 0;
    while (n > 0 && (out[n-1] == '\n' || out[n-1] == ' ')) out[--n] = 0;
}

/* ASL "solo cartelle", con la finestra del centro addormentata (lezione di
   DockAwesome: una richiesta che blocca il task deve dirlo, e i clic fatti
   intanto non devono ripartire dopo). Scrive la variabile `var` in ENV: e
   ENVARC:. 1 = scelta fatta. */
static int scegli_cartella(const char *titolo, const char *var, const char *predef)
{
    struct Library *AslBase;
    struct FileRequester *fr;
    struct TagItem t[6];
    char attuale[200];
    LONG n;
    int ok = 0;

    if (!(AslBase = OpenLibrary((CONST_STRPTR)"asl.library", 38))) return 0;
    n = GetVar((CONST_STRPTR)var, (STRPTR)attuale, sizeof(attuale) - 1, 0);
    if (n <= 0) strcpy(attuale, predef);
    else attuale[n] = 0;

    t[0].ti_Tag = ASLFR_TitleText;     t[0].ti_Data = (ULONG)titolo;
    t[1].ti_Tag = ASLFR_DrawersOnly;   t[1].ti_Data = TRUE;
    t[2].ti_Tag = ASLFR_InitialDrawer; t[2].ti_Data = (ULONG)attuale;
    t[3].ti_Tag = ASLFR_Window;        t[3].ti_Data = (ULONG)gui_finestra();
    t[4].ti_Tag = ASLFR_SleepWindow;   t[4].ti_Data = TRUE;
    t[5].ti_Tag = TAG_DONE;            t[5].ti_Data = 0;

    gui_occupato(S(VS_BUSY_DRAWER));
    if ((fr = (struct FileRequester *)AllocAslRequest(ASL_FileRequest, t))) {
        int r = AslRequest(fr, asl_pos_tags("DOpusASL", gui_finestra()));
        asl_pos_salva("DOpusASL", fr->fr_LeftEdge, fr->fr_TopEdge, fr->fr_Width, fr->fr_Height);
        if (r && fr->fr_Drawer && fr->fr_Drawer[0]) {
            scrivi_var(var, (const char *)fr->fr_Drawer);
            ok = 1;
        }
        FreeAslRequest(fr);
    }
    gui_occupato(NULL);
    CloseLibrary(AslBase);
    return ok;
}

static int scegli_cartella_tracce(void)
{
    return scegli_cartella(S(VS_ASL_TRACE), "DOpusTracePath", "RAM:");
}

static int leggi_schermo_immagini(void)
{
    char buf[8];
    LONG n = GetVar((CONST_STRPTR)"DOpusSchermoImmagini", (STRPTR)buf, sizeof(buf) - 1, 0);

    if (n < 0) return 0;
    buf[n] = 0;
    return (buf[0] == '1') ? 1 : 0;
}

/* ---------------------------------------------------------------- disegno */
#define LARG_VAL(colv)  (VG_COL_FINE - (colv) + 1)
#define LARG_RIGA       (VG_COL_FINE - VG_COL_ETICH + 1)

/* bonifica le righe della pagina: si cancellano solo le celle interne */
static void pulisci_pagina(void)
{
    int r;

    for (r = VG_RIGA_TESTO; r < VG_RIGA_SEZ + VG_ALT_SEZ - 1; r++)
        gui_testo_esteso(VG_COL_ETICH, r, "", 0, 0, LARG_RIGA);
    /* 27/11/26: anche le cornici della pagina AMMX (fuori dalle righe di testo) */
    gui_pulisci_area(VG_COL_ETICH - 1, VG_RIGA_TESTO - 1, VX_LARG_RIQ, VG_RIGA_SEZ + VG_ALT_SEZ - VG_RIGA_TESTO + 1);   /* -1: il titolo della cornice sale di mezza riga */
    gui_ridisegna_gadget_pagina();
}

/* testo lungo, spezzato a parole fra la colonna `col` e il bordo della
   pagina, al massimo `max` righe (0 = senza limite) */
static int paragrafo_da(int col, int riga, const char *s, int max)
{
    char b[80];
    int larg = VG_COL_FINE - col + 1, n, taglio, fatte = 0;

    while (*s && (!max || fatte < max)) {
        n = (int)strlen(s);
        if (n > larg) {
            taglio = larg;
            while (taglio > 0 && s[taglio] != ' ') taglio--;
            if (taglio == 0) taglio = larg;
        }
        else taglio = n;
        memcpy(b, s, (size_t)taglio);
        b[taglio] = 0;
        gui_testo_esteso(col, riga++, b, 0, 0, larg);
        fatte++;
        s += taglio;
        while (*s == ' ') s++;
    }
    return riga;
}

static int paragrafo(int riga, const char *s)
{
    return paragrafo_da(VG_COL_ETICH, riga, s, 0);
}

static void segno_pagina(void)
{
    int p;

    for (p = 0; p < VG_NUM_PAGINE; p++)
        gui_testo_esteso(VG_COL_SEGNO, VG_RIGA_PAG + p * 2,
                         (p == vm_pagina) ? ">" : " ", 1, 2, 1);
}

static void pagina_macchina(void)
{
    /* PORT 1.1 (25/11/26): un dato per riga, a gruppi separati da una riga
       vuota (richiesta utente: "facciamo respirare i dati"). I numeri dei
       registri stanno in fondo, su una riga loro. -1 = riga vuota. */
    const char *et[] = {
        S(VS_L_BOARD), S(VS_L_CORE), S(VS_L_CLOCK), S(VS_L_CHIPRAM), S(VS_L_FASTRAM),
        S(VS_L_SYSTEM), S(VS_L_SCREEN), S(VS_L_LIBRARY), S(VS_L_CHIPID), NULL };
    static const int riga[] = { 0, 2, 4, 6, 8, 10, 12, 14, 16 };
    const char *val[9];
    int colv = gui_colonna_valori(VG_COL_ETICH, et), i;

    val[0] = t_scheda; val[1] = t_core; val[2] = t_clock;
    val[3] = t_chip;   val[4] = t_fast;
    val[5] = t_sistema; val[6] = t_schermo; val[7] = t_libreria;
    val[8] = t_chipid;

    for (i = 0; et[i]; i++)
        gui_campo_largo(VG_RIGA_TESTO + riga[i], VG_COL_ETICH, colv, et[i], val[i], LARG_VAL(colv));

    paragrafo_da(VG_COL_ETICH, VG_RIGA_TESTO + 18, S(VS_P_MACHINE), 3);
}

static int avvio_ultime(void)
{
    char b[4];

    return GetVar((CONST_STRPTR)"DOpusAvvio", (STRPTR)b, sizeof(b), 0) > 0 && b[0] == '1';
}

static void pagina_diagnostica(void)
{
    const char *et[] = { S(VS_L_TRACE), S(VS_L_DRAWER), S(VS_L_FILE), NULL };
    const char *stato[] = { S(VS_TRACE_OFF), S(VS_TRACE_ON), S(VS_TRACE_DETAIL) };
    char dir[200], file[240];
    int colv = gui_colonna_valori(VG_COL_ETICH, et), lv = leggi_traccia();

    leggi_cartella_tracce(dir, sizeof(dir));
    if (!dir[0]) strcpy(dir, S(VS_T_DEFAULT));

    if (lv) {
        int k;

        leggi_cartella_tracce(file, 200);
        if (!file[0]) strcpy(file, "RAM:");   /* PORT (13/11/26): default RAM: */
        k = (int)strlen(file);
        if (k && file[k-1] != ':' && file[k-1] != '/') strcat(file, "/");
        strcat(file, "dopus*.trace");
    }
    else strcpy(file, "-");

    /* PORT 1.1 (29/11/26): LED verde = traccia accesa (come AMMX e Audio) */
    gui_campo_largo(VG_RIGA_TESTO,     VG_COL_ETICH, colv + 3, et[0], stato[lv], LARG_VAL(colv + 3));
    gui_led(colv, VG_RIGA_TESTO, lv != 0);
    gui_campo_largo(VG_RIGA_TESTO + 2, VG_COL_ETICH, colv, et[1], dir,       LARG_VAL(colv));
    gui_campo_largo(VG_RIGA_TESTO + 4, VG_COL_ETICH, colv, et[2], file,      LARG_VAL(colv));

    paragrafo(VG_RIGA_AZIONI + 3,
              S(VS_P_TRACE1));
    paragrafo(VG_RIGA_AZIONI + 7,
              S(VS_P_TRACE2));
}

/* PORT 1.1.3 (23/12/26): dove si aprono le finestre dei comandi lanciati in
   sottofondo e di NewCLI: 1 = schermo di DOpus, altrimenti Workbench */
static int uscita_dopus(void)
{
    char b[4];

    return GetVar((CONST_STRPTR)"DOpusUscita", (STRPTR)b, sizeof(b), 0) > 0 && b[0] == '1';
}

/* PORT 1.1.2 (20/12/26): pagina Miste: da quali cartelle parte DOpus */
static void pagina_miste(void)
{
    const char *et[] = { S(VS_L_AVVIO), NULL };
    int colv = gui_colonna_valori(VG_COL_ETICH, et);

    gui_campo_largo(VT_RIGA_AVVIO, VG_COL_ETICH, colv, et[0],
                    avvio_ultime() ? S(VS_AVVIO_ULT) : S(VS_AVVIO_CFG), LARG_VAL(colv));
    paragrafo(VT_RIGA_AVVIO + 5, S(VS_P_AVVIO));

    et[0] = S(VS_L_USCITA);
    colv = gui_colonna_valori(VG_COL_ETICH, et);
    gui_campo_largo(VT_RIGA_USCITA, VG_COL_ETICH, colv, et[0],
                    uscita_dopus() ? S(VS_USCITA_DOPUS) : S(VS_USCITA_WB), LARG_VAL(colv));
    paragrafo(VT_RIGA_USCITA + 5, S(VS_P_USCITA));
}

/* ------------------------------------------------------- Ottimizzazioni */
static int vm_misurato = 0;

static void cartella_misure(char *out, int max)
{
    LONG n = GetVar((CONST_STRPTR)"DOpusVampDir", (STRPTR)out, max - 1, 0);

    if (n <= 0) strcpy(out, "SYS:C");
    else out[n] = 0;
}

static void fai_misura(void)
{
    char dir[200];

    cartella_misure(dir, sizeof(dir));
    gui_occupato(S(VS_BUSY_MEASURE));
    /* PORT 1.1: se c'e' amigentd 1.5, smette di leggere lo schermo durante
       la misura (altrimenti ruba tempo e i numeri escono peggiori) */
    amigent_pausa(30);
    misura_tutte(dir);
    amigent_pausa(0);
    gui_occupato(NULL);
    vm_misurato = 1;
    TraceLine(r_exall); TraceLine(r_cmp); TraceLine(r_sort); TraceLine(r_note);
}

static void pagina_misure(void)
{
    const char *et[] = { S(VS_L_DRAWER), NULL };
    char dir[200];
    int colv = gui_colonna_valori(VG_COL_ETICH, et), r;

    cartella_misure(dir, sizeof(dir));
    gui_campo_largo(VG_RIGA_TESTO, VG_COL_ETICH, colv, et[0], dir, LARG_VAL(colv));
    paragrafo_da(VG_COL_ETICH, VG_RIGA_TESTO + 2,
                 S(VS_P_OPT), 2);

    r = VG_RIGA_AZIONI + 3;
    if (!vm_misurato) {
        paragrafo_da(VG_COL_ETICH, r,
                     S(VS_P_OPT2), 3);
        return;
    }
    paragrafo_da(VG_COL_ETICH, r,     r_exall, 2);
    paragrafo_da(VG_COL_ETICH, r + 3, r_cmp,   2);
    paragrafo_da(VG_COL_ETICH, r + 6, r_sort,  2);
    paragrafo_da(VG_COL_ETICH, r + 9, r_note,  2);
}

/* ---------------------------------------------------------------- Audio */
extern int ahi_wav_info(UBYTE *testa, ULONG len, ULONG lung_vera, char *out);
extern int ahi_mp3_info(const char *path, UBYTE *testa, ULONG n, char *out);   /* PORT 1.1.1 */
extern int ahi_flac_info(const char *path, UBYTE *testa, ULONG n, char *out);  /* PORT 1.1.2 */
extern int ahi_ogg_info(const char *path, UBYTE *testa, ULONG n, char *out);
extern int ahi_flac_acceso(void);
extern int ahi_flac_versione(char *out, int max);
extern int ahi_mp3_acceso(void);
extern int ahi_mp3_versione(char *out, int max);

static char vm_audio_esito[320] = "";
static int vm_audio_ahi = 0;   /* PORT 1.1: l'ultima prova e' passata da AHI */
static char vm_wav_cartella[200] = "";

static void audio_esito(const char *s)
{
    strncpy(vm_audio_esito, s ? s : "", sizeof(vm_audio_esito) - 1);
    vm_audio_esito[sizeof(vm_audio_esito) - 1] = 0;
    TraceLine(vm_audio_esito);
}

static void audio_prova_gui(int quale, const char *stato)
{
    gui_occupato(stato);
    vm_audio_ahi = (quale == 8 || quale == 16 || quale == 1000);
    audio_esito(audio_prova(quale));
    gui_occupato(NULL);
}

/* WAV info: si sceglie un file, se ne legge l'inizio e si dice che cos'e' e
   se DOpus lo sa suonare (stesso codice del PLAY: Program/ahiaudio.c). */
#define WAV_TESTA (256UL * 1024UL)

/* ASL per un FILE, finestra del centro addormentata. `cartella` (200 byte)
   ricorda l'ultimo cassetto. Lascia il puntatore occupato: chi chiama fa il
   lavoro e poi gui_occupato(NULL). 1 = file scelto (in path). */
static int scegli_file(const char *titolo, const char *filtro, char *cartella,
                       char *path, int max)
{
    struct Library *AslBase;
    struct FileRequester *fr;
    struct TagItem t[8];

    path[0] = 0;
    if (!(AslBase = OpenLibrary((CONST_STRPTR)"asl.library", 38))) return 0;
    if (!cartella[0]) strcpy(cartella, "SYS:");

    t[0].ti_Tag = ASLFR_TitleText;      t[0].ti_Data = (ULONG)titolo;
    t[1].ti_Tag = ASLFR_InitialDrawer;  t[1].ti_Data = (ULONG)cartella;
    t[2].ti_Tag = ASLFR_DoPatterns;     t[2].ti_Data = TRUE;
    t[3].ti_Tag = ASLFR_InitialPattern; t[3].ti_Data = (ULONG)filtro;
    t[4].ti_Tag = ASLFR_Window;         t[4].ti_Data = (ULONG)gui_finestra();
    t[5].ti_Tag = ASLFR_SleepWindow;    t[5].ti_Data = TRUE;
    t[6].ti_Tag = TAG_DONE;             t[6].ti_Data = 0;

    gui_occupato(titolo);
    if ((fr = (struct FileRequester *)AllocAslRequest(ASL_FileRequest, t))) {
        int r = AslRequest(fr, asl_pos_tags("DOpusASL", gui_finestra()));
        asl_pos_salva("DOpusASL", fr->fr_LeftEdge, fr->fr_TopEdge, fr->fr_Width, fr->fr_Height);
        if (r && fr->fr_File && fr->fr_File[0]) {
            strncpy(cartella, (char *)fr->fr_Drawer, 199);
            cartella[199] = 0;
            strncpy(path, (char *)fr->fr_Drawer, max - 1);
            path[max - 1] = 0;
            AddPart((STRPTR)path, (STRPTR)fr->fr_File, max - 1);
        }
        FreeAslRequest(fr);
    }
    CloseLibrary(AslBase);
    return path[0] != 0;
}

static void wav_info_scegli(void)
{
    vm_audio_ahi = 0;
    char path[300], frase[200];
    UBYTE *buf;
    BPTR f;
    LONG n, tot;

    scegli_file(S(VS_ASL_WAV), "#?.(wav|wave|aif|aiff|aifc|mp3|mp2|flac|ogg|oga|opus)",   /* PORT 1.1.1: + AIFF, MP3; 1.1.2: FLAC */
                vm_wav_cartella, path, sizeof(path));

    if (path[0]) {
        if (!(f = Open((CONST_STRPTR)path, MODE_OLDFILE))) {
            audio_esito(S(VS_FILE_NOT_OPEN));
        }
        else {
            Seek(f, 0, OFFSET_END);
            tot = Seek(f, 0, OFFSET_BEGINNING);
            if ((buf = AllocVec(WAV_TESTA, MEMF_ANY))) {
                n = Read(f, buf, WAV_TESTA);
                if (n < 0) n = 0;
                if (!ahi_flac_info(path, buf, (ULONG)n, frase) &&
                    !ahi_ogg_info(path, buf, (ULONG)n, frase) &&
                    !ahi_mp3_info(path, buf, (ULONG)n, frase))     /* PORT 1.1.1 */
                    ahi_wav_info(buf, (ULONG)n, (ULONG)tot, frase);
                FreeVec(buf);
                strcpy(vm_audio_esito, FilePart((STRPTR)path));
                strcat(vm_audio_esito, ": ");
                strcat(vm_audio_esito, frase);
                TraceLine(vm_audio_esito);
            }
            else audio_esito(S(VS_NO_MEMORY));
            Close(f);
        }
    }
    gui_occupato(NULL);
}

static int audio_arne_scelto(void);
static int audio_canale(void);
static int audio_volpct(void);   /* PORT 1.1.1 */

/* PORT 1.1.1 (29/11/26): la pagina Audio era lenta e "sporca": a ogni clic
   rileggeva tutti i file di DEVS:AudioModes (nome del modo AHI) e cancellava
   e ridisegnava la pagina intera, pulsanti compresi. Ora il modo AHI si legge
   una volta (di nuovo con "Aggiorna" o tornando sulla pagina) e i pulsanti
   piccoli (volume, canale, AHI/Arne, bip) ridisegnano solo le loro righe. */
static char vm_ahi_modo[120];
static int  vm_ahi_bassa = 0, vm_ahi_letto = 0;

static void audio_leggi_modo(void)
{
    vm_ahi_bassa = audio_ahi_unita0(vm_ahi_modo, sizeof(vm_ahi_modo));
    vm_ahi_letto = 1;
}

/* Mappa dei canali. LED verde = il canale sta suonando ADESSO, rosso =
   fermo. Il canale del Play di DOpus e' in grassetto e scritto a destra.
   PORT 1.1.1: viva. Si ridisegna da sola ogni 1/5 di secondo (timer nel
   ciclo principale) e durante le prove (audio_durante), ma solo se qualcosa
   e' cambiato: niente sfarfallio. forza = 1 ridisegna comunque. */
static void audio_disegna_mappa(int forza)
{
    static ULONG m_prima = 0xFFFFFFFFUL;
    static int ch_prima = -1;
    ULONG m;
    int nc = audio_saga() ? 16 : 4, ch = audio_canale(), i;
    char num[12];

    if (!gui_attiva() || vm_pagina != VG_PAG_AUDIO) return;
    m = audio_mappa_canali();
    if (!forza && m == m_prima && ch == ch_prima) return;
    for (i = 0; i < nc; i++) {
        int col = VG_COL_ETICH + i * 3;
        if (forza || ch != ch_prima) {
            sprintf(num, "%2ld", (long)i);
            gui_testo_esteso(col, VG_RIGA_AZIONI + 6, num, (i == ch), 0, 2);
        }
        if (forza || ((m ^ m_prima) >> i) & 1)
            gui_led(col, VG_RIGA_AZIONI + 7, (m >> i) & 1);
    }
    if (forza || ch != ch_prima) {
        sprintf(num, "DOpus:%ld", (long)ch);
        gui_testo_esteso(VG_COL_ETICH + 16 * 3 + 1, VG_RIGA_AZIONI + 6, num, 1, 0, 8);
        gui_testo_esteso(VG_COL_ETICH + 16 * 3 + 1, VG_RIGA_AZIONI + 7, S(VS_L_CANALI), 0, 0, 8);
    }
    m_prima = m;
    ch_prima = ch;
}

static void audio_mappa_durante(void) { audio_disegna_mappa(0); }

/* volume, mappa dei canali e riga del Play: cambiano con i pulsanti */
static void audio_righe_vive(void)
{
    /* volume del Play (ENV:DOpusAudioVol), accanto ai suoi < > */
    {
        static char t_vol[40];

        sprintf(t_vol, S(VS_AU_VOL), (long)audio_volpct());
        gui_testo_esteso(VG_COL_AZ(2) + 8, VG_RIGA_AZIONI + 4, t_vol, 0, 2, 20);
    }

    audio_disegna_mappa(1);

    /* chi suona il Play di DOpus, AHI o Arne diretto (ENV:DOpusAudio 1/2).
       LED verde = Arne. Senza SAGA resta AHI comunque. */
    {
        const char *ep[] = { S(VS_L_PLAYDOPUS), NULL };
        int cp = gui_colonna_valori(VG_COL_ETICH, ep), arne = audio_arne_scelto();
        static char t_arne[64];

        sprintf(t_arne, S(VS_AU_ARNECH), (long)audio_canale());
        gui_campo_largo(VG_RIGA_AZIONI + 14, VG_COL_ETICH, cp + 3, ep[0],
                        arne ? t_arne : S(VS_AU_AHI), LARG_VAL(cp + 3));
        gui_led(cp, VG_RIGA_AZIONI + 14, arne);
    }

    /* PORT 1.1.1 (30/11/26): MP3 con mpega.library. Versione della libreria
       e interruttore ENV:DOpusMP3; LED verde = acceso, rosso = spento o
       libreria assente (regola dei LED: verde = la via nuova attiva). */
    {
        const char *ep[] = { S(VS_L_PLAYDOPUS), NULL };
        int cp = gui_colonna_valori(VG_COL_ETICH, ep);
        static char ver[80], t_mp3[120];
        int c_ok = ahi_mp3_versione(ver, sizeof(ver)), acceso = ahi_mp3_acceso();

        if (!c_ok) strcpy(t_mp3, S(VS_AU_MP3NONE));
        else sprintf(t_mp3, acceso ? S(VS_AU_MP3ON) : S(VS_AU_MP3OFF), ver);
        gui_campo_largo(VG_RIGA_AZIONI + 15, VG_COL_ETICH, cp + 3, S(VS_L_MP3), t_mp3, LARG_VAL(cp + 3));
        gui_led(cp, VG_RIGA_AZIONI + 15, c_ok && acceso);

        /* PORT 1.1.2 (20/12/26): FLAC con flacdec.library, stesse regole */
        c_ok = ahi_flac_versione(ver, sizeof(ver)); acceso = ahi_flac_acceso();
        if (!c_ok) strcpy(t_mp3, S(VS_AU_FLACNONE));
        else sprintf(t_mp3, acceso ? S(VS_AU_MP3ON) : S(VS_AU_MP3OFF), ver);
        gui_campo_largo(VG_RIGA_AZIONI + 16, VG_COL_ETICH, cp + 3, S(VS_L_FLAC), t_mp3, LARG_VAL(cp + 3));
        gui_led(cp, VG_RIGA_AZIONI + 16, c_ok && acceso);
    }
}

/* esito dell'ultima prova e, per le prove via AHI, chi suona davvero */
static void audio_righe_esito(void)
{
    gui_pulisci_area(VG_COL_ETICH, VG_RIGA_AZIONI + 9, VG_COL_FINE - VG_COL_ETICH + 1, 5);
    gui_testo_esteso(VG_COL_ETICH, VG_RIGA_AZIONI + 8, S(VS_L_RESULT), 1, 0, 12);
    paragrafo_da(VG_COL_ETICH, VG_RIGA_AZIONI + 9, vm_audio_esito[0] ? vm_audio_esito : S(VS_AUDIO_NONE), 4);
    /* PORT 1.1: "8 bit AHI" dice il FORMATO del campione; chi suona davvero
       e' il driver dietro AHI (ARNE sul Vampire): lo si scrive a parte */
    if (vm_audio_ahi) {
        const char *eo[] = { S(VS_L_OUTPUT2), NULL };
        int co = gui_colonna_valori(VG_COL_ETICH, eo);
        gui_campo_largo(VG_RIGA_AZIONI + 13, VG_COL_ETICH, co, eo[0], vm_ahi_modo, LARG_VAL(co));
    }
}

static void pagina_audio(void)
{
    /* PORT 1.1: chipset, unita' AHI e registri su tre righe distinte */
    const char *et[] = { S(VS_L_CHIPSET), S(VS_L_AHI0), S(VS_L_REGS), NULL };
    int colv = gui_colonna_valori(VG_COL_ETICH, et);

    if (!vm_ahi_letto) audio_leggi_modo();
    gui_campo_largo(VG_RIGA_TESTO,     VG_COL_ETICH, colv, et[0], audio_chipset(),  LARG_VAL(colv));
    gui_campo_largo(VG_RIGA_TESTO + 2, VG_COL_ETICH, colv, et[1], vm_ahi_modo,      LARG_VAL(colv));
    gui_campo_largo(VG_RIGA_TESTO + 4, VG_COL_ETICH, colv, et[2], audio_registri(), LARG_VAL(colv));
    if (vm_ahi_bassa) paragrafo_da(VG_COL_ETICH, VG_RIGA_TESTO + 6, S(VS_AHI_LOW), 2);

    /* pulsanti a VG_RIGA_AZIONI + 2 e + 4 (vamp_gadget_ids.h) */
    audio_righe_vive();
    audio_righe_esito();
    paragrafo_da(VG_COL_ETICH, VG_RIGA_AZIONI + 19, S(VS_P_AUDIOSEL), 1);
    paragrafo_da(VG_COL_ETICH, VG_RIGA_AZIONI + 20, S(VS_P_AUDIOCH), 1);
}

/* PORT 1.1.1 (29/11/26): volume del Play di DOpus in percento,
   ENV:DOpusAudioVol 0..100, altrimenti 100 (stessa regola di ahiaudio.c) */
static int audio_volpct(void)
{
    char b[8];
    LONG n = GetVar((CONST_STRPTR)"DOpusAudioVol", (STRPTR)b, sizeof(b) - 1, 0);
    int v = 0, k;

    if (n <= 0) return 100;
    b[n] = 0;
    for (k = 0; b[k] >= '0' && b[k] <= '9'; k++) v = v * 10 + (b[k] - '0');
    return (k > 0 && v >= 0 && v <= 100) ? v : 100;
}

/* canale Arne del Play di DOpus: ENV:DOpusAudioCh 4..15, altrimenti 15
   (stessa regola di ahiaudio.c in DirectoryOpus) */
static int audio_canale(void)
{
    char b[8];
    LONG n = GetVar((CONST_STRPTR)"DOpusAudioCh", (STRPTR)b, sizeof(b) - 1, 0);
    int v = 0, k;

    if (n <= 0) return 15;
    b[n] = 0;
    for (k = 0; b[k] >= '0' && b[k] <= '9'; k++) v = v * 10 + (b[k] - '0');
    return (k > 0 && v >= 4 && v <= 15) ? v : 15;
}

/* 1 = il Play di DOpus usa Arne diretto (ENV:DOpusAudio = 2 e c'e' il SAGA) */
static int audio_arne_scelto(void)
{
    char b[8];
    LONG n = GetVar((CONST_STRPTR)"DOpusAudio", (STRPTR)b, sizeof(b) - 1, 0);

    return n > 0 && b[0] == '2' && audio_saga();
}

/* ------------------------------------------------------------- Immagine */
static char vm_img_cartella[200] = "";
static char vm_img_esito[400] = "";

/* Dove DOpus mostra le immagini ferme: 0 = finestra sul Workbench
   (predefinito), 1 = schermo dedicato del 1992. La legge DirectoryOpus
   (Program/ifwin.c) a ogni apertura: il cambio vale subito. */
static void imposta_schermo_immagini(int dedicato)
{
    scrivi_var("DOpusSchermoImmagini", dedicato ? "1" : "0");
}

static void prova_iff(void)
{
    char path[300];

    if (scegli_file(S(VS_ASL_IFF), "#?",
                    vm_img_cartella, path, sizeof(path))) {
        gui_occupato(S(VS_BUSY_DECODE));
        img_prova(path);
        strcpy(vm_img_esito, FilePart((STRPTR)path));
        strcat(vm_img_esito, ": ");
        strncat(vm_img_esito, img_esito, 200);
        if (conv_esito[0]) {
            strcat(vm_img_esito, "  ");
            strncat(vm_img_esito, conv_esito, sizeof(vm_img_esito) - strlen(vm_img_esito) - 1);
        }
        TraceLine(vm_img_esito);
    }
    gui_occupato(NULL);
}

static void pagina_immagine(void)
{
    const char *et[] = { S(VS_L_PICTURES), NULL };
    int colv = gui_colonna_valori(VG_COL_ETICH, et);

    /* PORT 1.1 (29/11/26): LED verde = finestra sul Workbench (la novita'
       rispetto al 1992), rosso = schermo dedicato come in origine (scelta utente) */
    gui_campo_largo(VG_RIGA_TESTO, VG_COL_ETICH, colv + 3, et[0],
                    leggi_schermo_immagini() ? S(VS_PIC_SCREEN)
                                             : S(VS_PIC_WINDOW),
                    LARG_VAL(colv + 3));
    gui_led(colv, VG_RIGA_TESTO, !leggi_schermo_immagini());
    paragrafo_da(VG_COL_ETICH, VG_RIGA_TESTO + 2,
                 S(VS_P_PIC), 3);

    gui_testo_esteso(VG_COL_ETICH, VG_RIGA_AZIONI + 3, S(VS_L_IFFTEST), 1, 0, 14);
    paragrafo_da(VG_COL_ETICH, VG_RIGA_AZIONI + 4,
                 vm_img_esito[0] ? vm_img_esito :
                 S(VS_P_IFF), 6);
}

/* ---------------------------------------------------------------- AMMX */
/* PORT 1.1 (25/11/26): prima fase - informazioni, prova di identita' e
   misura di ogni lavoro (ammx.c / ammx080.asm). */
static void ammx_num(char *b, ULONG dms, ULONG r)
{
    ULONG v = r ? dms / r : dms;        /* decimi di ms per una passata */

    if (!r) r = 1;
    if (v == 0 && dms) {                /* sotto 0,1 ms: centesimi */
        ULONG c = (dms * 10) / r;
        sprintf(b, "0.%02lu", (unsigned long)c);
    }
    else sprintf(b, "%lu.%lu", (unsigned long)(v / 10), (unsigned long)(v % 10));
}

static int ammx_acceso(int bit)
{
    return ammx_c_e() && (ammx_flussi_impostati() & bit);
}

static const char *ammx_stato(int bit)
{
    if (!ammx_c_e()) return S(VS_AX_NO080);
    return (ammx_flussi_impostati() & bit) ? S(VS_AX_ON) : S(VS_AX_OFF);
}

/* PORT 1.1 (25/11/26): righe distanziate, valori brevi (richiesta utente:
   la frase lunga di "Usato da DOpus" si tagliava e il paragrafo finiva
   sotto il pulsante). Righe: 0 AMMX, 2 Audio, 4 Visore, 6-8 paragrafo,
   10 pulsanti, 12 tabella (intestazione), 14.. lavori, poi la nota. */
static void pagina_ammx(void)
{
    const char *et[] = { S(VS_L_AMMX), S(VS_L_AX_AUDIO), S(VS_L_AX_PIC), NULL };
    char b[100];
    int colv = gui_colonna_valori(VG_COL_ETICH, et), k, r;
    static const int col[5] = { VG_COL_ETICH, VG_COL_ETICH + 21, VG_COL_ETICH + 30,
                                VG_COL_ETICH + 39, VG_COL_ETICH + 48 };

    if (ammx_presente()) sprintf(b, S(VS_AMMX_YES), (unsigned long)*APOLLO_CORE_REV);
    else strcpy(b, S(VS_AMMX_NO));
    /* riquadro 1: cosa usa DOpus (gli interruttori agiscono solo qui) */
    gui_cornice(VG_COL_ETICH - 1, VX_RIQ1, VX_LARG_RIQ, VX_RIQ2 - VX_RIQ1 - 1, S(VS_AX_SEZ_USO));
    gui_campo_largo(VX_RIQ1 + 1, VG_COL_ETICH, colv, et[0], b, LARG_VAL(colv));
    /* PORT 1.1: LED verde/rosso davanti allo stato (richiesta utente) */
    gui_campo_largo(VX_RIQ1 + 3, VG_COL_ETICH, colv + 3, et[1], ammx_stato(AMMX_AUDIO), LARG_VAL(colv + 3));
    gui_led(colv, VX_RIQ1 + 3, ammx_acceso(AMMX_AUDIO));
    gui_campo_largo(VX_RIQ1 + 5, VG_COL_ETICH, colv + 3, et[2], ammx_stato(AMMX_VISORE), LARG_VAL(colv + 3));
    gui_led(colv, VX_RIQ1 + 5, ammx_acceso(AMMX_VISORE));
    paragrafo_da(VG_COL_ETICH, VX_RIGA_SW + 2, S(VS_P_AMMX4), 2);
    /* riquadro 2: la prova di velocita', sempre 68k contro AMMX */
    gui_cornice(VG_COL_ETICH - 1, VX_RIQ2, VX_LARG_RIQ, VG_RIGA_SEZ + VG_ALT_SEZ - 1 - VX_RIQ2, S(VS_AX_SEZ_PROVA));

    r = VX_RIGA_AZ + 2;
    if (!ammx_fatto) {
        if (ammx_presente()) paragrafo_da(VG_COL_ETICH, r, S(VS_P_AMMX2), 2);
        return;
    }
    gui_testo_esteso(col[0], r, S(VS_AX_JOB),  1, 0, 20);
    gui_testo_esteso(col[1], r, S(VS_AX_68K),  1, 0, 8);
    gui_testo_esteso(col[2], r, S(VS_AX_AMMX), 1, 0, 8);
    gui_testo_esteso(col[3], r, S(VS_AX_GAIN), 1, 0, 8);
    gui_testo_esteso(col[4], r, S(VS_AX_RES),  1, 0, 9);
    for (k = 0; k < AMMX_LAVORI; k++) {
        struct AmmxRiga *x = &ammx_righe[k];
        int y = r + 1 + k;   /* 27/11/26: righe subito sotto l'intestazione */

        if (!x->nome_id) continue;
        gui_testo_esteso(col[0], y, S(x->nome_id), 0, 0, 20);
        if (x->nomem) {
            gui_testo_esteso(col[1], y, S(VS_AX_NOMEM), 0, 0, 20);
            continue;
        }
        ammx_num(b, x->dms_68k, x->ripeti);  gui_testo_esteso(col[1], y, b, 0, 0, 8);
        ammx_num(b, x->dms_ammx, x->ripeti); gui_testo_esteso(col[2], y, b, 0, 0, 8);
        if (x->dms_ammx) {
            ULONG g = (x->dms_68k * 10) / x->dms_ammx;
            sprintf(b, "x%lu.%lu", (unsigned long)(g / 10), (unsigned long)(g % 10));
        }
        else strcpy(b, "-");
        gui_testo_esteso(col[3], y, b, 0, 0, 8);
        gui_testo_esteso(col[4], y, x->uguale ? S(VS_AX_SAME) : S(VS_AX_DIFF), !x->uguale, 0, 9);
    }
    /* 26/11/26: una riga sola, la seconda finiva sulla cornice (foto utente) */
    paragrafo_da(VG_COL_ETICH, r + 1 + AMMX_LAVORI, S(VS_P_AMMX5), 1);
}

/* interruttore di un flusso: ENV:DOpusAMMX e ENVARC:DOpusAMMX */
static void ammx_cambia(int bit)
{
    char b[8];
    int v = ammx_flussi_impostati() ^ bit;

    /* %ld + (long): lo sprintf di amiga.lib (RawDoFmt) legge %d a 16 bit e
       scriveva sempre "0" -> i flussi si spegnevano ma non si riaccendevano */
    sprintf(b, "%ld", (long)v);
    scrivi_var("DOpusAMMX", b);
    TraceLine((v & bit) ? "vamp: AMMX acceso per un flusso" : "vamp: AMMX spento per un flusso");
}

static void ammx_prova_gui(void)
{
    if (!ammx_presente()) return;
    gui_occupato(S(VS_BUSY_AMMX));
    amigent_pausa(30);
    ammx_prova_tutto();
    amigent_pausa(0);
    gui_occupato(NULL);
}

static void disegna_pagina(void)
{
    if (!gui_attiva()) return;
    segno_pagina();
    pulisci_pagina();
    switch (vm_pagina) {
        case VG_PAG_MACCHINA:    pagina_macchina();    break;
        case VG_PAG_DIAGNOSTICA: pagina_diagnostica(); break;
        case VG_PAG_MISURE:      pagina_misure();      break;
        case VG_PAG_AUDIO:       pagina_audio();       break;
        case VG_PAG_IMMAGINE:    pagina_immagine();    break;
        case VG_PAG_AMMX:        pagina_ammx();        break;
        case VG_PAG_MISTE:       pagina_miste();       break;
    }
    gui_ridisegna_gadget_pagina();   /* pulisci_pagina ha cancellato anche loro */
}

static void vai_pagina(int p)
{
    if (p < 0 || p >= VG_NUM_PAGINE) return;
    vm_pagina = p;
    if (p == VG_PAG_AUDIO) vm_ahi_letto = 0;   /* PORT 1.1.1: modo AHI letto entrando */
    gui_mostra_pagina(p);            /* prima i gadget: la pagina vecchia libera l'area */
    gui_sezione_titolo(0, vg_titoli_s(p));
    disegna_pagina();
}

/* ------------------------------------------------- localizzazione gadget */
/* la scorciatoia e' la lettera dopo '_' nell'etichetta GIA' TRADOTTA: cosi'
   vale in ogni lingua senza tabelle di tasti da tenere allineate */
static char tasto_di(const char *s)
{
    while (s && *s) { if (*s == '_' && s[1]) return s[1]; s++; }
    return 0;
}

static void testo_tag(struct TagItem *t, const char *s)
{
    for (; t->ti_Tag != TAG_END; t++)
        if (t->ti_Tag == RO_Text) { t->ti_Data = (ULONG)s; return; }
}

static void localizza_gadget(void)
{
    int i;

    for (i = 0; i < VG_NUM_GADGETS; i++) testo_tag(vg_tags[i], S(vg_ids[i]));
    for (i = 0; i < VD_NUM; i++) vd_testi[i] = S(vd_ids[i]);
    for (i = 0; i < VA_NUM; i++) va_testi[i] = S(va_ids[i]);
    for (i = 0; i < VO_NUM; i++) vo_testi[i] = S(vo_ids[i]);
    for (i = 0; i < VI_NUM; i++) vi_testi[i] = S(vi_ids[i]);
    for (i = 0; i < VX_NUM; i++) vx_testi[i] = S(vx_ids[i]);
    for (i = 0; i < VT_NUM; i++) vt_testi[i] = S(vt_ids[i]);
}

/* ------------------------------------------- collaudi senza finestra (CLI) */
/* ENV:DOpusVampAudioTest = 8 | 16 | t | 9  e  ENV:DOpusVampImageTest = file:
   eseguono la prova e ne scrivono l'esito (traccia o stdout). Restano dalla
   0.3: servono a misurare su una macchina dove non si puo' cliccare.
   Ritorna 1 se il programma deve uscire subito. */
static int collaudi_cli(void)
{
    char tv[8], ip[256];

    if (GetVar((CONST_STRPTR)"DOpusVampAudioTest", (STRPTR)tv, sizeof(tv) - 1, 0) >= 0) {
        int b;

        if (tv[0] == '9')                      b = -1;
        else if (tv[0] == '1' && tv[1] == '6') b = 16;
        else if (tv[0] == 't' || tv[0] == 'T') b = 1000;
        else                                   b = 8;
        TraceLine("audio: prova automatica");
        TraceLine(audio_prova(b));
    }
    /* PORT 1.1: ENV:DOpusVampAMMXTest = qualsiasi valore -> prove AMMX in
       traccia e su stdout, poi esce */
    if (GetVar((CONST_STRPTR)"DOpusVampAMMXTest", (STRPTR)tv, sizeof(tv) - 1, 0) >= 0) {
        int k;

        if (!ammx_presente()) { printf("ammx: non presente\n"); return 1; }
        ammx_prova_tutto();
        for (k = 0; k < AMMX_LAVORI; k++) {
            struct AmmxRiga *x = &ammx_righe[k];
            printf("%-20s x%-4lu 68k %6lu  ammx %6lu (decimi ms, tutte le ripetizioni)  %s\n",
                   S(x->nome_id), (unsigned long)x->ripeti, (unsigned long)x->dms_68k,
                   (unsigned long)x->dms_ammx, x->nomem ? "NOMEM" : (x->uguale ? "uguale" : "DIVERSO"));
        }
        fflush(stdout);
        return 1;
    }
    if (GetVar((CONST_STRPTR)"DOpusVampImageTest", (STRPTR)ip, sizeof(ip) - 1, 0) >= 0) {
        ip[sizeof(ip) - 1] = 0;
        TraceLine("img: prova automatica");
        TraceLine(img_prova(ip));
        printf("img: %s\n%s\n", img_esito, conv_esito);
        fflush(stdout);
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------- main */
int main(int argc, char *argv[])
{
    char **dummy = NULL;
    int arg, i, uscita = 0;

    if (argc == 0 && argv) {                    /* lancio da DOpus (WBStartup) */
        struct WBStartup *st = (struct WBStartup *)argv[0];

        if (st && st->sm_NumArgs > 0) {
            if (!(dummy = AllocMem(sizeof(char *) * 16, MEMF_CLEAR))) return 0;
            for (arg = 0; arg < st->sm_NumArgs && arg < 16; arg++)
                dummy[arg] = (char *)st->sm_ArgList[arg].wa_Name;
            argc = st->sm_NumArgs;
            argv = dummy;
        }
    }
    for (arg = 1; arg < argc; arg++)
        if (argv[arg] && argv[arg][0] == '&') vm_porta = &argv[arg][1];

    TraceInit("dopus_vamp");
    TraceLine("== vamp " VAMP_VERSIONE ": avviato (stile 1992, senza MUI)");
    (void)vamp_ver;

    misura_init();
    audio_init();
    img_init();

    if (collaudi_cli()) goto fine;

    if (!gui_apri("Vampire Center " VAMP_VERSIONE, VG_LARG, VG_ALT, vm_porta)) {
        TraceLine("vamp: il requester non si apre (DOpus avviato?)");
        goto fine;
    }

    leggi_macchina();
    TraceLine("vamp: macchina letta");

    localizza_gadget();
    gui_sezione(VG_COL_SEZ, VG_RIGA_SEZ, VG_LARG_SEZ, VG_ALT_SEZ, vg_titoli_s(vm_pagina));

    if (!gui_gadget(vg_tags, VG_NUM_GADGETS)) {
        TraceLine("vamp: gadget non creati");
        gui_chiudi();
        goto fine;
    }
    for (i = 0; i < VG_NUM_GADGETS; i++) gui_tasto(i, tasto_di(S(vg_ids[i])));

    if (!gui_gadget_pagina(VG_PAG_DIAGNOSTICA, vd_tags, vd_testi, VD_NUM)) {
        TraceLine("vamp: gadget della Diagnostica non creati");
        gui_chiudi();
        goto fine;
    }
    for (i = 0; i < VD_NUM; i++) gui_tasto_pagina(VD_SPENTA + i, tasto_di(vd_testi[i]));

    if (!gui_gadget_pagina(VG_PAG_AUDIO, va_tags, va_testi, VA_NUM)) {
        TraceLine("vamp: gadget dell'Audio non creati");
        gui_chiudi();
        goto fine;
    }
    for (i = 0; i < VA_NUM; i++) gui_tasto_pagina(VA_8BIT + i, tasto_di(va_testi[i]));

    if (!gui_gadget_pagina(VG_PAG_MISURE, vo_tags, vo_testi, VO_NUM)) {
        TraceLine("vamp: gadget delle Ottimizzazioni non creati");
        gui_chiudi();
        goto fine;
    }
    for (i = 0; i < VO_NUM; i++) gui_tasto_pagina(VO_MISURA + i, tasto_di(vo_testi[i]));

    if (!gui_gadget_pagina(VG_PAG_IMMAGINE, vi_tags, vi_testi, VI_NUM)) {
        TraceLine("vamp: gadget dell'Immagine non creati");
        gui_chiudi();
        goto fine;
    }
    for (i = 0; i < VI_NUM; i++) gui_tasto_pagina(VI_FINESTRA + i, tasto_di(vi_testi[i]));

    if (!gui_gadget_pagina(VG_PAG_AMMX, vx_tags, vx_testi, VX_NUM)) {
        TraceLine("vamp: gadget dell'AMMX non creati");
        gui_chiudi();
        goto fine;
    }
    for (i = 0; i < VX_NUM; i++) gui_tasto_pagina(VX_PROVA + i, tasto_di(vx_testi[i]));

    if (!gui_gadget_pagina(VG_PAG_MISTE, vt_tags, vt_testi, VT_NUM)) {
        TraceLine("vamp: gadget delle Miste non creati");
        gui_chiudi();
        goto fine;
    }
    for (i = 0; i < VT_NUM; i++) gui_tasto_pagina(VT_AVVIOCFG + i, tasto_di(vt_testi[i]));
    gui_mostra_pagina(vm_pagina);

    /* ordine di disegno: cornici + gadget -> refresh -> solo ora i testi */
    gui_refresh();
    disegna_pagina();
    TraceLine("vamp: finestra pronta");

    /* PORT 1.1.1 (29/11/26): timer da 1/5 di secondo per la mappa dei
       canali della pagina Audio (gira solo mentre si e' su quella pagina) */
    {
        tm_porta = CreateMsgPort();
        if (tm_porta && (tm_req = (struct timerequest *)CreateIORequest(tm_porta, sizeof(struct timerequest)))) {
            if (OpenDevice((CONST_STRPTR)TIMERNAME, UNIT_VBLANK, (struct IORequest *)tm_req, 0) == 0) tm_ok = 1;
        }
        audio_durante = audio_mappa_durante;
    }

    while (!uscita) {
        struct GuiEvento ev;

        while (!uscita && gui_evento(&ev)) {
            switch (ev.tipo) {
                case GUI_EV_RIDISEGNA:
                    disegna_pagina();
                    break;

                case GUI_EV_CHIUDI:
                    uscita = 1;
                    break;

                case GUI_EV_GADGET:
                    if (ev.id >= VG_PAG_MACCHINA && ev.id < VG_PAG_MACCHINA + VG_NUM_PAGINE) {
                        vai_pagina(ev.id - VG_PAG_MACCHINA);
                        TraceLine(vg_titoli_s(vm_pagina));
                    }
                    else if (ev.id == VG_BTN_AGG) {
                        vm_ahi_letto = 0;      /* PORT 1.1.1: rileggi il modo AHI */
                        if (vm_pagina == VG_PAG_AUDIO) {   /* PORT 1.1.1: chi tiene i canali */
                            char l[200];
                            audio_prenotati(l, sizeof(l));
                            sprintf(vm_audio_esito, S(VS_AU_PRENOTATI), l[0] ? l : S(VS_AU_NESSUNO));
                            vm_audio_ahi = 0;
                        }
                        gui_occupato(S(VS_BUSY_MACHINE));
                        leggi_macchina();
                        gui_occupato(NULL);
                        disegna_pagina();
                        TraceLine("vamp: aggiornato");
                    }
                    else if (ev.id == VG_BTN_CHIUDI) uscita = 1;
                    else if (ev.id >= VD_SPENTA && ev.id <= VD_DETTAGLIATA) {
                        imposta_traccia(ev.id - VD_SPENTA);
                        TraceLine("vamp: livello traccia cambiato");
                        disegna_pagina();
                    }
                    else if (ev.id >= VA_8BIT && ev.id < VA_FINE) {
                        /* PORT 1.1.1: 0 = pagina intera, 1 = righe vive, 2 = anche l'esito */
                        int rid = 2;

                        switch (ev.id) {
                            case VA_8BIT:  audio_prova_gui(8,    S(VS_BUSY_8BIT)); break;
                            case VA_TONO:  audio_prova_gui(1000, S(VS_BUSY_TONE)); break;
                            case VA_NOTE:  audio_prova_gui(16,   S(VS_BUSY_NOTES)); break;
                            case VA_FERMA: audio_prova_gui(-1,   S(VS_BUSY_STOP)); break;
                            case VA_WAV:   wav_info_scegli(); rid = 0; break;
                            case VA_AHI:
                            case VA_ARNE:
                                scrivi_var("DOpusAudio", ev.id == VA_ARNE ? "2" : "1");
                                TraceLine(ev.id == VA_ARNE ? "vamp: Play di DOpus su Arne diretto"
                                                           : "vamp: Play di DOpus su AHI");
                                rid = 1;
                                break;
                            case VA_CANMENO:
                            case VA_CANPIU: {
                                int c = audio_canale() + (ev.id == VA_CANPIU ? 1 : -1);
                                char cb[4];

                                if (c < 4)  c = 15;     /* giro: 4..15 */
                                if (c > 15) c = 4;
                                sprintf(cb, "%ld", (long)c);   /* %d qui legge 16 bit: usciva sempre "0" */
                                scrivi_var("DOpusAudioCh", cb);
                                TraceLine("vamp: canale Arne cambiato");
                                rid = 1;
                                break;
                            }
                            case VA_VOLMENO:            /* PORT 1.1.1: passi di 10, 0..100 */
                            case VA_VOLPIU: {
                                int v = audio_volpct() + (ev.id == VA_VOLPIU ? 10 : -10);
                                char vb[6];

                                v = (v / 10) * 10;
                                if (v < 0)   v = 0;
                                if (v > 100) v = 100;
                                sprintf(vb, "%ld", (long)v);
                                scrivi_var("DOpusAudioVol", vb);
                                TraceLine("vamp: volume del Play cambiato");
                                rid = 1;
                                break;
                            }
                            case VA_MP3:                /* PORT 1.1.1: MP3 acceso/spento */
                                scrivi_var("DOpusMP3", ahi_mp3_acceso() ? "0" : "1");
                                TraceLine(ahi_mp3_acceso() ? "vamp: MP3 acceso" : "vamp: MP3 spento");
                                rid = 1;
                                break;
                            case VA_FLAC:               /* PORT 1.1.2: FLAC acceso/spento */
                                scrivi_var("DOpusFLAC", ahi_flac_acceso() ? "0" : "1");
                                TraceLine(ahi_flac_acceso() ? "vamp: FLAC acceso" : "vamp: FLAC spento");
                                rid = 1;
                                break;
                            case VA_BIP:
                                gui_occupato(S(VS_BUSY_TONE));
                                vm_audio_ahi = 0;
                                audio_esito(audio_bip_canale(audio_canale(), audio_volpct()));
                                gui_occupato(NULL);
                                break;
                        }
                        if (rid == 0 || vm_pagina != VG_PAG_AUDIO) disegna_pagina();
                        else {
                            audio_righe_vive();
                            if (rid == 2) audio_righe_esito();
                        }
                    }
                    else if (ev.id == VI_FINESTRA || ev.id == VI_SCHERMO) {
                        imposta_schermo_immagini(ev.id == VI_SCHERMO);
                        TraceLine(ev.id == VI_SCHERMO ? "vamp: immagini su schermo dedicato"
                                                      : "vamp: immagini in finestra");
                        disegna_pagina();
                    }
                    else if (ev.id == VI_PROVA) {
                        prova_iff();
                        disegna_pagina();
                    }
                    else if (ev.id == VX_PROVA) {
                        ammx_prova_gui();
                        disegna_pagina();
                    }
                    else if (ev.id == VX_AUDIO || ev.id == VX_VISORE) {
                        if (ammx_c_e()) ammx_cambia(ev.id == VX_AUDIO ? AMMX_AUDIO : AMMX_VISORE);
                        disegna_pagina();
                    }
                    else if (ev.id == VO_MISURA) {
                        fai_misura();
                        disegna_pagina();
                    }
                    else if (ev.id == VO_CARTELLA) {
                        if (scegli_cartella(S(VS_ASL_MEASURE), "DOpusVampDir", "SYS:C"))
                            vm_misurato = 0;
                        disegna_pagina();
                    }
                    else if (ev.id == VT_AVVIOCFG || ev.id == VT_AVVIOULT) {
                        scrivi_var("DOpusAvvio", (ev.id == VT_AVVIOULT) ? "1" : "0");
                        disegna_pagina();
                    }
                    else if (ev.id == VT_USCITAWB || ev.id == VT_USCITADOPUS) {
                        scrivi_var("DOpusUscita", (ev.id == VT_USCITADOPUS) ? "1" : "0");
                        disegna_pagina();
                    }
                    else if (ev.id == VD_CARTELLA) {
                        if (scegli_cartella_tracce()) TraceLine("vamp: cartella tracce cambiata");
                        disegna_pagina();
                    }
                    break;
            }
        }
        if (!uscita) {
            /* PORT 1.1.1: finestra + timer della mappa (prima solo la finestra) */
            ULONG sw = 1UL << gui_finestra()->UserPort->mp_SigBit, st = 0;

            if (tm_ok) {
                if (!tm_inviato && vm_pagina == VG_PAG_AUDIO) {
                    tm_req->tr_node.io_Command = TR_ADDREQUEST;
                    tm_req->tr_time.tv_secs  = 0;
                    tm_req->tr_time.tv_micro = 200000;
                    SendIO((struct IORequest *)tm_req);
                    tm_inviato = 1;
                }
                st = 1UL << tm_porta->mp_SigBit;
            }
            Wait(sw | st);
            if (tm_inviato && CheckIO((struct IORequest *)tm_req)) {
                WaitIO((struct IORequest *)tm_req);
                tm_inviato = 0;
                audio_disegna_mappa(0);
            }
        }
    }

    audio_durante = NULL;
    if (tm_inviato) { AbortIO((struct IORequest *)tm_req); WaitIO((struct IORequest *)tm_req); tm_inviato = 0; }
    if (tm_ok) CloseDevice((struct IORequest *)tm_req);
    if (tm_req) DeleteIORequest((struct IORequest *)tm_req);
    if (tm_porta) DeleteMsgPort(tm_porta);
    tm_ok = 0; tm_req = NULL; tm_porta = NULL;

    TraceLine("vamp: chiudo");
    gui_chiudi();

fine:
    misura_fine();
    audio_fine();
    img_fine();
    if (dummy) FreeMem(dummy, sizeof(char *) * 16);
    if (DOpusBase) CloseLibrary((struct Library *)DOpusBase);
    vloc_chiudi();
    TraceLine("vamp: fine");
    return 0;
}
