/* agent_gadget_ids.h - PORT ADDITION (11/11/26)
 *
 * Identificatori e geometria del requester "AgenteIA" (stile 1992).
 * Tutto in caratteri: si adatta al font di sistema.
 *
 * Griglia: 80 x 32 caratteri (640 px di contenuto a 8 px per carattere).
 * I titoli stanno A CAVALLO della cornice, come nei riquadri di gruppo.
 *
 *   riga  0        ├ Installazione ───────────────────────────────────────
 *   righe 2..5     Modulo / Chi lo usa / Tool AI / DOpus     (valore a col 17)
 *   riga  6        └──
 *   riga  7        ├ Preferenze ──────────────────────────────────────────
 *   righe 9,11,13  spunta + etichetta (col 7) + stato (col 19) + nota (col 29)
 *   riga 14        └──
 *   riga 15        ├ Log ─────────────────────────────────────────────────
 *   righe 17..20   quattro righe di log con orario
 *   riga 21        └──
 *   righe 27,29    pulsanti (riquadri alti 12 px: due righe di font l'uno)
 */
#ifndef AGENT_GADGET_IDS_H
#define AGENT_GADGET_IDS_H

#include <dopus/requesters.h>

enum {
    AG_CHK_AGENTE,
    AG_CHK_CHIEDI,         /* 1.1.5: conferma prima di sostituire o cancellare pulsanti */
    AG_CHK_ASYNC,
    AG_CHK_TRACE,
    AG_BTN_PATH,
    AG_BTN_PROMPT,
    AG_BTN_VISORI,
    AG_BTN_PULISCI,
    AG_BTN_AGG,
    AG_BTN_CHIUDI,
    AG_NUM_GADGETS
};

#define AG_LARG        80      /* larghezza in caratteri */
#define AG_ALT         39      /* altezza in caratteri (PORT 1.1: era 32) */
#define AG_LARG_SEZ    78      /* riquadri: da 1 a 78    */
#define AG_COL_VAL     17      /* colonna dei valori     */

#define AG_RIGA_CHK1   16
#define AG_RIGA_CHKC   18
#define AG_RIGA_CHK2   20
#define AG_RIGA_CHK3   22

#define AG_COL_CHK     3
#define AG_COL_ETICH   7
#define AG_COL_STATO   19
#define AG_COL_NOTA    29

#define AG_RIGA_SEZ1   1
#define AG_RIGA_SEZ2   14
#define AG_RIGA_SEZ3   25
#define AG_RIGA_LOG    26
#define AG_RIGA_INST   3       /* prima riga dei valori in Installazione */

/* correzioni verticali: spostare un blocco di testo e' un numero solo */
#define AG_DY_TESTO    0
#define AG_DY_TITOLO   (-3)    /* titoli a cavallo della cornice */
#define AG_DY_LOG      0

static struct TagItem
    ag_sez_installazione[] = {
        {RO_Type, OBJECT_BORDER}, {RO_BorderType, BORDER_NORMAL},
        {RO_Left, 1}, {RO_Top, AG_RIGA_SEZ1}, {RO_Width, AG_LARG_SEZ}, {RO_Height, 13},
        {TAG_END, 0}},

    ag_sez_preferenze[] = {
        {RO_Type, OBJECT_BORDER}, {RO_BorderType, BORDER_NORMAL},
        {RO_Left, 1}, {RO_Top, AG_RIGA_SEZ2}, {RO_Width, AG_LARG_SEZ}, {RO_Height, 11},
        {TAG_END, 0}},

    ag_sez_log[] = {
        {RO_Type, OBJECT_BORDER}, {RO_BorderType, BORDER_NORMAL},
        {RO_Left, 1}, {RO_Top, AG_RIGA_SEZ3}, {RO_Width, AG_LARG_SEZ}, {RO_Height, 6},
        {TAG_END, 0}},

    /* niente RO_Text sulle spunte: la libreria non lo disegna per GADGET_CHECK
       (verificato dal vivo), quindi etichetta e stato li scrive il modulo */
    ag_chk_agente[] = {
        {RO_Type, OBJECT_GADGET}, {RO_GadgetType, GADGET_CHECK},
        {RO_GadgetID, AG_CHK_AGENTE},
        {RO_Left, AG_COL_CHK}, {RO_Top, AG_RIGA_CHK1}, {RO_BoolOn, TRUE},
        {TAG_END, 0}},

    ag_chk_chiedi[] = {
        {RO_Type, OBJECT_GADGET}, {RO_GadgetType, GADGET_CHECK},
        {RO_GadgetID, AG_CHK_CHIEDI},
        {RO_Left, AG_COL_CHK}, {RO_Top, AG_RIGA_CHKC}, {RO_BoolOn, TRUE},
        {TAG_END, 0}},

    ag_chk_async[] = {
        {RO_Type, OBJECT_GADGET}, {RO_GadgetType, GADGET_CHECK},
        {RO_GadgetID, AG_CHK_ASYNC},
        {RO_Left, AG_COL_CHK}, {RO_Top, AG_RIGA_CHK2}, {RO_BoolOn, TRUE},
        {TAG_END, 0}},

    ag_chk_trace[] = {
        {RO_Type, OBJECT_GADGET}, {RO_GadgetType, GADGET_CHECK},
        {RO_GadgetID, AG_CHK_TRACE},
        {RO_Left, AG_COL_CHK}, {RO_Top, AG_RIGA_CHK3},
        {TAG_END, 0}},

    /* i pulsanti: altezza 1 carattere + 4 px, come i requester del 1992 */
    ag_btn_path[] = {
        {RO_Type, OBJECT_GADGET}, {RO_GadgetType, GADGET_BOOLEAN},
        {RO_GadgetID, AG_BTN_PATH},
        {RO_Left, 3}, {RO_Top, 34}, {RO_Width, 17}, {RO_Height, 1},
        {RO_HeightFine, 4},
        {RO_Text, (ULONG)"Percorso tool AI"},
        {RO_TextPos, TEXTPOS_CENTER}, {RO_HighRecess, TRUE},
        {TAG_END, 0}},

    ag_btn_prompt[] = {
        {RO_Type, OBJECT_GADGET}, {RO_GadgetType, GADGET_BOOLEAN},
        {RO_GadgetID, AG_BTN_PROMPT},
        {RO_Left, 22}, {RO_Top, 34}, {RO_Width, 17}, {RO_Height, 1},
        {RO_HeightFine, 4},
        {RO_Text, (ULONG)"Prompt per l'IA"},
        {RO_TextPos, TEXTPOS_CENTER}, {RO_HighRecess, TRUE},
        {TAG_END, 0}},

    ag_btn_visori[] = {
        {RO_Type, OBJECT_GADGET}, {RO_GadgetType, GADGET_BOOLEAN},
        {RO_GadgetID, AG_BTN_VISORI},
        {RO_Left, 41}, {RO_Top, 34}, {RO_Width, 17}, {RO_Height, 1},
        {RO_HeightFine, 4},
        {RO_Text, (ULONG)"Chiudi visori"},
        {RO_TextPos, TEXTPOS_CENTER}, {RO_HighRecess, TRUE},
        {TAG_END, 0}},

    ag_btn_pulisci[] = {
        {RO_Type, OBJECT_GADGET}, {RO_GadgetType, GADGET_BOOLEAN},
        {RO_GadgetID, AG_BTN_PULISCI},
        {RO_Left, 60}, {RO_Top, 34}, {RO_Width, 17}, {RO_Height, 1},
        {RO_HeightFine, 4},
        {RO_Text, (ULONG)"Pulisci log"},
        {RO_TextPos, TEXTPOS_CENTER}, {RO_HighRecess, TRUE},
        {TAG_END, 0}},

    ag_btn_agg[] = {
        {RO_Type, OBJECT_GADGET}, {RO_GadgetType, GADGET_BOOLEAN},
        {RO_GadgetID, AG_BTN_AGG},
        {RO_Left, 3}, {RO_Top, 36}, {RO_Width, 14}, {RO_Height, 1},
        {RO_HeightFine, 4},
        {RO_Text, (ULONG)"Aggiorna"},
        {RO_TextPos, TEXTPOS_CENTER}, {RO_HighRecess, TRUE},
        {TAG_END, 0}},

    ag_btn_chiudi[] = {
        {RO_Type, OBJECT_GADGET}, {RO_GadgetType, GADGET_BOOLEAN},
        {RO_GadgetID, AG_BTN_CHIUDI},
        {RO_Left, 63}, {RO_Top, 36}, {RO_Width, 14}, {RO_Height, 1},
        {RO_HeightFine, 4},
        {RO_Text, (ULONG)"Chiudi"},
        {RO_TextPos, TEXTPOS_CENTER}, {RO_HighRecess, TRUE},
        {TAG_END, 0}};

static struct TagItem *ag_tags[AG_NUM_GADGETS] = {
    ag_chk_agente, ag_chk_chiedi, ag_chk_async, ag_chk_trace,
    ag_btn_path, ag_btn_prompt, ag_btn_visori, ag_btn_pulisci,
    ag_btn_agg, ag_btn_chiudi };

#endif
