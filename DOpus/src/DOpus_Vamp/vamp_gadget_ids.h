/* vamp_gadget_ids.h - PORT ADDITION (11/11/26)
 *
 * Identificatori e geometria del Vampire Center in stile 1992 (gui1992 v2).
 * Tutto in caratteri: si adatta al font di sistema.
 *
 * Griglia: 80 x 24 caratteri.
 *
 *   col 2..16       colonna delle pagine (sette pulsanti, righe 2,4..14)
 *   col 0           segno ">" accanto alla pagina mostrata
 *   col 18..77      riquadro della pagina, righe 1..20, titolo = nome pagina
 *   riga 22         Aggiorna (sinistra) ........................ Chiudi (destra)
 *
 * Margini (come AgenteIA, misurati in pixel con font 8): 8 px fra il riquadro
 * e i pulsanti, 4 px sotto i pulsanti.
 *
 * REGOLA: l'ordine di VG_* deve combaciare con vg_tags[], altrimenti un
 * pulsante ne attiva un altro (trappola pagata con AgenteIA).
 */
#ifndef VAMP_GADGET_IDS_H
#define VAMP_GADGET_IDS_H

#include <dopus/requesters.h>
#include "vloc.h"

enum {
    VG_PAG_MACCHINA,
    VG_PAG_DIAGNOSTICA,
    VG_PAG_MISURE,
    VG_PAG_AUDIO,
    VG_PAG_IMMAGINE,
    VG_PAG_AMMX,          /* PORT 1.1 (25/11/26) */
    VG_PAG_MISTE,         /* PORT 1.1.2 (20/12/26) */
    VG_BTN_AGG,
    VG_BTN_CHIUDI,
    VG_NUM_GADGETS
};

#define VG_NUM_PAGINE  7

#define VG_LARG        80
#define VG_ALT         34      /* PORT 1.1: era 24; 34 per la pagina AMMX (righe distanziate) */

#define VG_COL_PAG     2       /* pulsanti delle pagine          */
#define VG_LARG_PAG    15
#define VG_RIGA_PAG    2       /* prima riga; poi ogni 2 righe   */
#define VG_COL_SEGNO   0       /* ">" accanto alla pagina attiva */

#define VG_COL_SEZ     18      /* riquadro della pagina          */
#define VG_LARG_SEZ    60
#define VG_RIGA_SEZ    1
#define VG_ALT_SEZ     30

#define VG_COL_ETICH   20      /* etichette dentro il riquadro   */
#define VG_COL_FINE    76      /* ultima colonna utile           */
#define VG_RIGA_TESTO  3       /* prima riga di contenuto        */

#define VG_RIGA_BTN    32

#define VG_PAGINA(id, riga, testo) \
    {RO_Type, OBJECT_GADGET}, {RO_GadgetType, GADGET_BOOLEAN}, \
    {RO_GadgetID, (id)}, \
    {RO_Left, VG_COL_PAG}, {RO_Top, (riga)}, {RO_Width, VG_LARG_PAG}, {RO_Height, 1}, \
    {RO_HeightFine, 4}, \
    {RO_Text, (ULONG)(testo)}, \
    {RO_TextPos, TEXTPOS_CENTER}, {RO_HighRecess, TRUE}, \
    {TAG_END, 0}

static struct TagItem
    vg_pag_macchina[]    = { VG_PAGINA(VG_PAG_MACCHINA,    VG_RIGA_PAG + 0, "_Macchina") },
    vg_pag_diagnostica[] = { VG_PAGINA(VG_PAG_DIAGNOSTICA, VG_RIGA_PAG + 2, "_Diagnostica") },
    vg_pag_misure[]      = { VG_PAGINA(VG_PAG_MISURE,      VG_RIGA_PAG + 4, "_Ottimizzazioni") },
    vg_pag_audio[]       = { VG_PAGINA(VG_PAG_AUDIO,       VG_RIGA_PAG + 6, "_Audio") },
    vg_pag_immagine[]    = { VG_PAGINA(VG_PAG_IMMAGINE,    VG_RIGA_PAG + 8, "_Immagine") },
    vg_pag_ammx[]        = { VG_PAGINA(VG_PAG_AMMX,        VG_RIGA_PAG + 10, "AMM_X") },
    vg_pag_miste[]       = { VG_PAGINA(VG_PAG_MISTE,       VG_RIGA_PAG + 12, "Mist_e") },

    vg_btn_agg[] = {
        {RO_Type, OBJECT_GADGET}, {RO_GadgetType, GADGET_BOOLEAN},
        {RO_GadgetID, VG_BTN_AGG},
        {RO_Left, VG_COL_PAG}, {RO_Top, VG_RIGA_BTN}, {RO_Width, 14}, {RO_Height, 1},
        {RO_HeightFine, 4},
        {RO_Text, (ULONG)"A_ggiorna"},
        {RO_TextPos, TEXTPOS_CENTER}, {RO_HighRecess, TRUE},
        {TAG_END, 0}},

    vg_btn_chiudi[] = {
        {RO_Type, OBJECT_GADGET}, {RO_GadgetType, GADGET_BOOLEAN},
        {RO_GadgetID, VG_BTN_CHIUDI},
        {RO_Left, VG_COL_SEZ + VG_LARG_SEZ - 14}, {RO_Top, VG_RIGA_BTN}, {RO_Width, 14}, {RO_Height, 1},
        {RO_HeightFine, 4},
        {RO_Text, (ULONG)"_Chiudi"},
        {RO_TextPos, TEXTPOS_CENTER}, {RO_HighRecess, TRUE},
        {TAG_END, 0}};

static struct TagItem *vg_tags[VG_NUM_GADGETS] = {
    vg_pag_macchina, vg_pag_diagnostica, vg_pag_misure, vg_pag_audio, vg_pag_immagine,
    vg_pag_ammx, vg_pag_miste, vg_btn_agg, vg_btn_chiudi };

/* etichette dei gadget fissi (RO_Text si sostituisce a runtime) */
static const int vg_ids[VG_NUM_GADGETS] = {
    VS_G_MACHINE, VS_G_DIAG, VS_G_OPT, VS_G_AUDIO, VS_G_PICTURE, VS_G_AMMX, VS_G_MISC, VS_G_UPDATE, VS_G_CLOSE };

/* ------------------------------------------------- gadget di pagina
 * ID da 20 in su (non si confondono con VG_*). Niente RO_Text: l'etichetta
 * la disegna AddGadgets dai testi qui sotto (vedi gui_gadget_pagina). */
#define VG_RIGA_AZIONI  (VG_RIGA_TESTO + 7)   /* riga dei pulsanti di pagina */
#define VG_LARG_AZ      13
#define VG_COL_AZ(n)    (VG_COL_ETICH + (n) * (VG_LARG_AZ + 1))

#define VG_AZIONE(id, n) \
    {RO_Type, OBJECT_GADGET}, {RO_GadgetType, GADGET_BOOLEAN}, \
    {RO_GadgetID, (id)}, \
    {RO_Left, VG_COL_AZ(n)}, {RO_Top, VG_RIGA_AZIONI}, {RO_Width, VG_LARG_AZ}, {RO_Height, 1}, \
    {RO_HeightFine, 4}, {RO_HighRecess, TRUE}, \
    {TAG_END, 0}

#define VG_AZIONE_R(id, n, riga) \
    {RO_Type, OBJECT_GADGET}, {RO_GadgetType, GADGET_BOOLEAN}, \
    {RO_GadgetID, (id)}, \
    {RO_Left, VG_COL_AZ(n)}, {RO_Top, (riga)}, {RO_Width, VG_LARG_AZ}, {RO_Height, 1}, \
    {RO_HeightFine, 4}, {RO_HighRecess, TRUE}, \
    {TAG_END, 0}

enum {
    VD_SPENTA = 20,
    VD_ATTIVA,
    VD_DETTAGLIATA,
    VD_CARTELLA,
    VD_FINE
};
#define VD_NUM (VD_FINE - VD_SPENTA)

static struct TagItem
    vd_spenta[]      = { VG_AZIONE(VD_SPENTA,      0) },
    vd_attiva[]      = { VG_AZIONE(VD_ATTIVA,      1) },
    vd_dettagliata[] = { VG_AZIONE(VD_DETTAGLIATA, 2) },
    vd_cartella[]    = { VG_AZIONE(VD_CARTELLA,    3) };

static struct TagItem *vd_tags[VD_NUM] = { vd_spenta, vd_attiva, vd_dettagliata, vd_cartella };
static const int   vd_ids[VD_NUM]   = { VS_G_TOFF, VS_G_TON, VS_G_TDET, VS_G_DRAWER };
static const char *vd_testi[VD_NUM];

/* ------------------------------------------------- pagina Audio */
/* come VG_AZIONE_R ma con colonna e larghezza (in caratteri) scelte */
#define VG_AZIONE_L(id, col, riga, larg) \
    {RO_Type, OBJECT_GADGET}, {RO_GadgetType, GADGET_BOOLEAN}, \
    {RO_GadgetID, (id)}, \
    {RO_Left, (col)}, {RO_Top, (riga)}, {RO_Width, (larg)}, {RO_Height, 1}, \
    {RO_HeightFine, 4}, {RO_HighRecess, TRUE}, \
    {TAG_END, 0}


enum {
    VA_8BIT = 30,
    VA_TONO,
    VA_NOTE,
    VA_FERMA,
    VA_WAV,
    VA_AHI,             /* PORT 1.1 (28/11/26): chi suona il Play di DOpus */
    VA_ARNE,
    VA_CANMENO,         /* PORT 1.1 (29/11/26): canale Arne, 4..15 */
    VA_CANPIU,
    VA_BIP,             /* PORT 1.1.1 (29/11/26): bip sul canale Arne */
    VA_VOLMENO,         /* PORT 1.1.1: volume del Play, 0..100% */
    VA_VOLPIU,
    VA_MP3,             /* PORT 1.1.1 (30/11/26): MP3 con mpega.library on/off */
    VA_FLAC,            /* PORT 1.1.2 (20/12/26): FLAC con flacdec.library on/off */
    VA_FINE             /* deve restare sotto VO_MISURA */
};
#define VA_NUM (VA_FINE - VA_8BIT)

static struct TagItem
    va_8bit[]  = { VG_AZIONE_R(VA_8BIT,  0, VG_RIGA_AZIONI + 2) },
    va_tono[]  = { VG_AZIONE_R(VA_TONO,  1, VG_RIGA_AZIONI + 2) },
    va_note[]  = { VG_AZIONE_R(VA_NOTE,  2, VG_RIGA_AZIONI + 2) },
    va_ferma[] = { VG_AZIONE_R(VA_FERMA, 3, VG_RIGA_AZIONI + 2) },
    va_wav[]   = { VG_AZIONE_R(VA_WAV,   0, VG_RIGA_AZIONI + 4) },
    va_ahi[]   = { VG_AZIONE_L(VA_AHI,  VG_COL_ETICH,      VG_RIGA_AZIONI + 17, 14) },
    va_arne[]  = { VG_AZIONE_L(VA_ARNE, VG_COL_ETICH + 15, VG_RIGA_AZIONI + 17, 14) },
    va_canmeno[] = { VG_AZIONE_L(VA_CANMENO, VG_COL_ETICH + 30, VG_RIGA_AZIONI + 17, 3) },
    va_canpiu[]  = { VG_AZIONE_L(VA_CANPIU,  VG_COL_ETICH + 34, VG_RIGA_AZIONI + 17, 3) },
    /* PORT 1.1.1: sulla riga di Info WAV: bip, poi volume < > e il valore a +36 */
    va_bip[]     = { VG_AZIONE_R(VA_BIP, 1, VG_RIGA_AZIONI + 4) },
    va_volmeno[] = { VG_AZIONE_L(VA_VOLMENO, VG_COL_AZ(2),     VG_RIGA_AZIONI + 4, 3) },
    va_volpiu[]  = { VG_AZIONE_L(VA_VOLPIU,  VG_COL_AZ(2) + 4, VG_RIGA_AZIONI + 4, 3) },
    /* PORT 1.1.1 (30/11/26): in fondo alla riga di Usa AHI / Usa Arne / < > */
    va_mp3[]     = { VG_AZIONE_L(VA_MP3, VG_COL_ETICH + 38, VG_RIGA_AZIONI + 17, 9) },
    va_flac[]    = { VG_AZIONE_L(VA_FLAC, VG_COL_ETICH + 48, VG_RIGA_AZIONI + 17, 9) };

static struct TagItem *va_tags[VA_NUM] = { va_8bit, va_tono, va_note, va_ferma, va_wav, va_ahi, va_arne,
                                           va_canmeno, va_canpiu, va_bip, va_volmeno, va_volpiu, va_mp3, va_flac };
static const int   va_ids[VA_NUM]   = { VS_G_8BIT, VS_G_TONE, VS_G_NOTES, VS_G_STOP, VS_G_WAVINFO,
                                        VS_G_USEAHI, VS_G_USEARNE, VS_G_CHDOWN, VS_G_CHUP,
                                        VS_G_BIP, VS_G_CHDOWN, VS_G_CHUP, VS_G_MP3S, VS_G_FLAC };
static const char *va_testi[VA_NUM];

/* ------------------------------------------- pagina Ottimizzazioni */
enum {
    VO_MISURA = 45,     /* PORT 1.1.1: era 40, la pagina Audio ha 12 pulsanti */
    VO_CARTELLA,
    VO_FINE
};
#define VO_NUM (VO_FINE - VO_MISURA)

static struct TagItem
    vo_misura[]   = { VG_AZIONE_R(VO_MISURA,   0, VG_RIGA_AZIONI) },
    vo_cartella[] = { VG_AZIONE_R(VO_CARTELLA, 1, VG_RIGA_AZIONI) };

static struct TagItem *vo_tags[VO_NUM] = { vo_misura, vo_cartella };
static const int   vo_ids[VO_NUM]   = { VS_G_MEASURE, VS_G_DRAWER };
static const char *vo_testi[VO_NUM];

/* ------------------------------------------------- pagina Immagine */
enum {
    VI_FINESTRA = 50,
    VI_SCHERMO,
    VI_PROVA,
    VI_FINE
};
#define VI_NUM (VI_FINE - VI_FINESTRA)

static struct TagItem
    vi_finestra[] = { VG_AZIONE_R(VI_FINESTRA, 0, VG_RIGA_AZIONI) },
    vi_schermo[]  = { VG_AZIONE_R(VI_SCHERMO,  1, VG_RIGA_AZIONI) },
    vi_prova[]    = { VG_AZIONE_R(VI_PROVA,    2, VG_RIGA_AZIONI) };

static struct TagItem *vi_tags[VI_NUM] = { vi_finestra, vi_schermo, vi_prova };
static const int   vi_ids[VI_NUM]   = { VS_G_WINDOW, VS_G_SCREEN, VS_G_IFFTEST };
static const char *vi_testi[VI_NUM];

/* ------------------------------------------------- pagina AMMX (1.1) */
/* 27/11/26 (utente): pagina in DUE riquadri. Sopra "Cosa usa DOpus" (stato,
   LED, interruttori), sotto la prova di velocita' (Prova tutto + tabella):
   si vede che gli interruttori non cambiano la prova. */
#define VX_RIQ1     VG_RIGA_TESTO          /* riquadro 1: righe 3..13  */
#define VX_RIGA_SW  (VX_RIQ1 + 7)          /* interruttori Audio/Visore */
#define VX_RIQ2     (VX_RIQ1 + 12)         /* riquadro 2: righe 15..30 */
#define VX_RIGA_AZ  (VX_RIQ2 + 1)          /* Prova tutto               */
#define VX_LARG_RIQ (VG_COL_SEZ + VG_LARG_SEZ - VG_COL_ETICH + 1)  /* colonne 19..77 */
enum {
    VX_PROVA = 60,
    VX_AUDIO,
    VX_VISORE,
    VX_FINE
};
#define VX_NUM (VX_FINE - VX_PROVA)

static struct TagItem
    vx_prova[]  = { VG_AZIONE_R(VX_PROVA,  0, VX_RIGA_AZ) },
    /* 26/11/26: larghi 21 (foto utente: "Visore si'/no" toccava il bordo;
       in francese "Visionneuse oui/non" non ci stava proprio) */
    vx_audio[]  = { VG_AZIONE_L(VX_AUDIO,  VG_COL_ETICH,      VX_RIGA_SW, 21) },
    vx_visore[] = { VG_AZIONE_L(VX_VISORE, VG_COL_ETICH + 22, VX_RIGA_SW, 21) };

static struct TagItem *vx_tags[VX_NUM] = { vx_prova, vx_audio, vx_visore };
static const int   vx_ids[VX_NUM]   = { VS_G_AMMXTEST, VS_G_AX_AUDIO, VS_G_AX_PIC };
static const char *vx_testi[VX_NUM];

/* ------------------------------------------------- pagina Miste (1.1.2)
 * 20/12/26 (utente): le scelte generali che non c'entrano con le altre
 * pagine. La prima: da quali cartelle parte DOpus (era in Diagnostica). */
#define VT_RIGA_AVVIO VG_RIGA_TESTO
#define VT_RIGA_USCITA (VT_RIGA_AVVIO + 11)   /* PORT 1.1.3 */
enum {
    VT_AVVIOCFG = 70,
    VT_AVVIOULT,
    VT_USCITAWB,        /* PORT 1.1.3: finestre dei comandi */
    VT_USCITADOPUS,
    VT_FINE
};
#define VT_NUM (VT_FINE - VT_AVVIOCFG)

static struct TagItem
    vt_avviocfg[] = { VG_AZIONE_R(VT_AVVIOCFG, 0, VT_RIGA_AVVIO + 2) },
    vt_avvioult[] = { VG_AZIONE_R(VT_AVVIOULT, 1, VT_RIGA_AVVIO + 2) },
    vt_uscitawb[] = { VG_AZIONE_R(VT_USCITAWB, 0, VT_RIGA_USCITA + 2) },
    vt_uscitadopus[] = { VG_AZIONE_R(VT_USCITADOPUS, 1, VT_RIGA_USCITA + 2) };

static struct TagItem *vt_tags[VT_NUM] = { vt_avviocfg, vt_avvioult, vt_uscitawb, vt_uscitadopus };
static const int   vt_ids[VT_NUM]   = { VS_G_AVVIOCFG, VS_G_AVVIOULT, VS_G_USCITAWB, VS_G_USCITADOPUS };
static const char *vt_testi[VT_NUM];

static const int vg_titoli_ids[VG_NUM_PAGINE] = {
    VS_T_MACHINE, VS_T_DIAG, VS_T_OPT, VS_T_AUDIO, VS_T_PICTURE, VS_T_AMMX, VS_T_MISC };
#define vg_titoli_s(p) S(vg_titoli_ids[p])

#endif
