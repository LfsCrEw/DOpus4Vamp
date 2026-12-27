/* agent_req.c - PORT ADDITION (11/11/26)  v0.8
 *
 * Modulo "AgenteIA" per Directory Opus 4: requester sulla finestra di DOpus,
 * in stile 1992. **v0.8**: lo strato grafico e' in `port/gui1992.c` (uno solo
 * per tutti i moduli), qui resta la LOGICA: preferenze, bus, versioni, prompt,
 * log.
 *
 * REGOLA D'ORO (pagata con DOpus_Print): ogni uscita passa da gui_chiudi();
 * senza CloseRequester la finestra di DOpus resta bloccata.
 */
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <exec/types.h>
#include <dos/dos.h>
#include <workbench/startup.h>
#include <proto/all.h>
#include <proto/asl.h>
#include <proto/dopus.h>
#ifndef FILEBUF_SIZE
#define FILEBUF_SIZE 108
#endif
#include <dopus/dopusmessage.h>
#include <dopus/agent.h>

#include "trace.h"
#include "gui1992.h"
#include "vloc.h"
#include "agent_gadget_ids.h"
#include "amigent.h"   /* PORT 1.1: amigentd 1.5.0 (facoltativo) */
#include "asl_pos.h"  /* PORT 1.1: finestre ASL ricordate */
/* PORT 1.1 (26/11/26): numero di versione per il comando Version */
static const char vamp_ver[] __attribute__((used)) = "$VER: DOpus_AgenteIA 1.1.5 (26.12.2026)";


struct Library *AslBase = NULL;

#include "../port/busporta.h"
static char *ag_porta = NULL;
static int   ag_chiede = 1;             /* ENV:DOpusAgentAsk, lo legge DOpus_Tasti */
static int   ag_agente = 1, ag_async = 1, ag_trace = 0;
static int   ag_scroll = 0;

#define LOG_RIGHE 64
static char ag_log[LOG_RIGHE][220];
static int  ag_log_n = 0;

static struct AgentStatus ag_st;
static int ag_st_ok = 0;

/* ------------------------------------------------------------ piccoli aiuti */
static char *app_str(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }

static char *app_num(char *d, long v)
{
    char b[16];
    int i = 0, neg = (v < 0);
    unsigned long u = neg ? (unsigned long)(-(v + 1)) + 1UL : (unsigned long)v;

    do { b[i++] = (char)('0' + (u % 10UL)); u /= 10UL; } while (u);
    if (neg) *d++ = '-';
    while (i) *d++ = b[--i];
    *d = 0;
    return d;
}

static void scrivi_env(const char *nome, const char *val)
{
    char path[80];
    BPTR f;

    strcpy(path, "ENV:");    strcat(path, nome);
    if ((f = Open((CONST_STRPTR)path, MODE_NEWFILE))) { Write(f, (APTR)val, strlen(val)); Close(f); }
    strcpy(path, "ENVARC:"); strcat(path, nome);
    if ((f = Open((CONST_STRPTR)path, MODE_NEWFILE))) { Write(f, (APTR)val, strlen(val)); Close(f); }
}

static int leggi_env_testo(const char *nome, char *out, int max)
{
    char path[80];
    BPTR f;
    int n;

    out[0] = 0;
    strcpy(path, "ENV:"); strcat(path, nome);
    if (!(f = Open((CONST_STRPTR)path, MODE_OLDFILE))) {
        strcpy(path, "ENVARC:"); strcat(path, nome);
        f = Open((CONST_STRPTR)path, MODE_OLDFILE);
    }
    if (!f) return 0;
    n = Read(f, out, max - 1);
    Close(f);
    if (n < 0) n = 0;
    out[n] = 0;
    return (n > 0);
}

static int leggi_env_flag(const char *nome, int def)
{
    char b[8];

    if (!leggi_env_testo(nome, b, sizeof(b))) return def;
    return (b[0] == '0') ? 0 : 1;
}

/* -------------------------------------------------------------------- bus */
static int bus_chiedi(int comando, APTR dati)
{
    struct DOpusMessage msg;
    struct MsgPort *porta, *risposta;
    char nome[32];
    int esito = 0;

    if (ag_porta && ag_porta[0]) { strncpy(nome, ag_porta, 31); nome[31] = 0; }
    else if (bus_trova_porta(nome) != 1) return 0;   /* PORT 1.1.2: mai alla cieca */

    if (!(risposta = CreateMsgPort())) return 0;

    msg.msg.mn_Node.ln_Type = NT_MESSAGE;
    msg.msg.mn_Node.ln_Name = NULL;
    msg.msg.mn_ReplyPort    = risposta;
    msg.msg.mn_Length       = (UWORD)sizeof(struct DOpusMessage);
    msg.command = comando;
    msg.data    = dati;

    /* FindPort e PutMsg dentro Forbid (la porta non puo' sparire in mezzo) */
    Forbid();
    if (!(porta = FindPort((CONST_STRPTR)nome))) {
        Permit();
        DeleteMsgPort(risposta);
        return 0;
    }
    PutMsg(porta, (struct Message *)&msg);
    Permit();
    WaitPort(risposta);
    if (GetMsg(risposta)) esito = 1;
    DeleteMsgPort(risposta);
    return esito;
}

/* versione letta dal file (cerca "$VER:"), come fa il comando Version */
static int versione_da_file(const char *path, char *out, int max)
{
    BPTR f;
    UBYTE *buf;
    long n, i;
    int k;

    out[0] = 0;
    if (!(f = Open((CONST_STRPTR)path, MODE_OLDFILE))) return 0;
    if (!(buf = AllocMem(131072, MEMF_ANY))) { Close(f); return 0; }
    n = Read(f, buf, 131072);
    Close(f);
    if (n < 8) { FreeMem(buf, 131072); return 0; }

    for (i = 0; i + 5 < n; i++) {
        if (buf[i] == '$' && buf[i+1] == 'V' && buf[i+2] == 'E' &&
            buf[i+3] == 'R' && buf[i+4] == ':') {
            i += 5;
            while (i < n && (buf[i] == ' ' || buf[i] == '\t')) i++;
            for (k = 0; i < n && k < max - 1 && buf[i] && buf[i] != '\n' && buf[i] != '\r'; i++)
                out[k++] = (char)buf[i];
            out[k] = 0;
            FreeMem(buf, 131072);
            return (k > 0);
        }
    }
    FreeMem(buf, 131072);
    return 0;
}

static void versione_tool_ai(char *out, int max)
{
    static const char *cand[] = {
        "C:amigentd", "SYS:C/amigentd",
        "C:amiagent", "SYS:C/amiagent", "C:AmiAgent",
        "C:Amigent",  "SYS:C/Amigent", NULL };
    char path[256];
    int i;

    if (leggi_env_testo("DOpusToolAIPath", path, sizeof(path)) && path[0]) {
        if (versione_da_file(path, out, max)) return;
        strcpy(out, S(VS_AG_BADPATH));
        return;
    }
    for (i = 0; cand[i]; i++)
        if (versione_da_file(cand[i], out, max)) return;
    strcpy(out, S(VS_AG_NOTFOUND));
}

/* ------------------------------------------------------------------- log */
static void logmsg(const char *s)
{
    struct DateStamp ds;
    char *riga, *d;
    int hh, mm;

    DateStamp(&ds);
    hh = (int)((ds.ds_Minute / 60) % 24);
    mm = (int)(ds.ds_Minute % 60);

    riga = ag_log[ag_log_n % LOG_RIGHE];
    d = riga;
    *d++ = (char)('0' + hh / 10); *d++ = (char)('0' + hh % 10); *d++ = ':';
    *d++ = (char)('0' + mm / 10); *d++ = (char)('0' + mm % 10);
    *d++ = ' '; *d++ = ' '; *d = 0;

    while (*s && d < &riga[218]) *d++ = *s++;
    *d = 0;

    ag_log_n++;
    ag_scroll = 0;
    TraceLine(s);
}

/* ---------------------------------------------------------------- disegno */
/* PORT 1.1.1 (29/11/26): come gui_spunta, ma con il LED verde/rosso davanti
   allo stato (regola del Vampire Center: verde = acceso, rosso = spento).
   LED a AG_COL_STATO, stato 3 colonne dopo, nota a AG_COL_STATO+13 (la piu'
   lunga, in francese, e' di 44 caratteri: arriva alla colonna 76). */
static void spunta_led(int riga, const char *etichetta, int stato, const char *nota)
{
    gui_testo_esteso(AG_COL_ETICH, riga, etichetta, 0, 2, 12);
    gui_led(AG_COL_STATO, riga, stato);
    gui_testo_esteso(AG_COL_STATO + 3, riga, stato ? S(VS_GUI_ON) : S(VS_GUI_OFF), stato, 2, 9);
    if (nota) gui_testo_esteso(AG_COL_STATO + 13, riga, nota, 0, 2, 45);
}

static void disegna_contenuto(void)
{
    char buf[400], *d, amig[120], tool[300];
    int i, da, a;

    if (!gui_attiva()) return;

    versione_tool_ai(amig, sizeof(amig) - 1);
    tool[0] = 0;
    if (!leggi_env_testo("DOpusToolAIPath", tool, 150)) strcpy(tool, "auto");
    strcat(tool, "  -  "); strncat(tool, amig, 100);

    /* PORT 1.1 (25/11/26): spia di amigentd 1.5.0 (porta ARexx AMIGENT):
       attivo? versione? c'e' un agente collegato (non 127.0.0.1)? */
    {
        char v[24], ind[48], riga[120];
        if (!amigent_presente()) strcpy(riga, S(VS_AG_AM_NO));
        else {
            amigent_versione(v, sizeof(v));
            if (amigent_agenti(ind, sizeof(ind)) > 0) sprintf(riga, S(VS_AG_AM_ON), v, ind);
            else sprintf(riga, S(VS_AG_AM_OFF), v);
        }
        gui_campo(AG_RIGA_INST + 4, 3, AG_COL_VAL, "amigent:", riga);
    }

    gui_campo(AG_RIGA_INST + 0, 3, AG_COL_VAL, S(VS_AG_L_MODULE),
              S(VS_AG_MODULE));
    /* PORT 1.1: la riga "Chi lo usa" (testo fisso) lascia il posto alla
       spia di amigent, scritta piu' sotto */
    gui_campo(AG_RIGA_INST + 2, 3, AG_COL_VAL, S(VS_AG_L_TOOL), tool);

    /* PORT 1.1 (25/11/26): stato di DOpus e dei lister su due righe distinte
       (prima tutto su una riga sola: "busy=0  requester=0 ... lister 1: ...") */
    if (ag_st_ok) {
        sprintf(buf, S(VS_AG_DOPUSST), (long)ag_st.busy, (long)ag_st.requester,
                (long)ag_st.active_window);
        gui_campo(AG_RIGA_INST + 6, 3, AG_COL_VAL, "DOpus:", buf);
        sprintf(buf, S(VS_AG_LISTERS), (long)ag_st.entries[0], (long)ag_st.filesel[0],
                (long)ag_st.entries[1], (long)ag_st.filesel[1]);
        gui_campo(AG_RIGA_INST + 8, 3, AG_COL_VAL, S(VS_AG_L_LISTER), buf);
    }
    else {
        gui_campo(AG_RIGA_INST + 6, 3, AG_COL_VAL, "DOpus:", S(VS_AG_NOBUS));
        gui_campo(AG_RIGA_INST + 8, 3, AG_COL_VAL, S(VS_AG_L_LISTER), "-");
    }

    spunta_led(AG_RIGA_CHK1, S(VS_AG_C_AGENT), ag_agente, S(VS_AG_C_AGENT_N));
    spunta_led(AG_RIGA_CHKC, S(VS_AG_C_ASK), ag_chiede, S(VS_AG_C_ASK_N));
    spunta_led(AG_RIGA_CHK2, S(VS_AG_C_ASYNC), ag_async, S(VS_AG_C_ASYNC_N));
    spunta_led(AG_RIGA_CHK3, S(VS_AG_C_TRACE), ag_trace, S(VS_AG_C_TRACE_N));

    /* PRIMA si bonificano tutte e quattro le righe: il log si accorcia (dopo
       "Pulisci log"), e le righe di prima resterebbero sullo schermo perche' si
       cancella solo cio' che si scrive */
    for (i = 0; i < 4; i++)
        gui_testo_esteso(3, AG_RIGA_LOG + i, "", 0, AG_DY_LOG, AG_LARG_SEZ - 6);

    da = ag_log_n - 4 + ag_scroll;
    if (da < 0) da = 0;
    if (ag_log_n && da > ag_log_n - 1) da = ag_log_n - 1;
    a = da + 4; if (a > ag_log_n) a = ag_log_n;
    for (i = da; i < a; i++) {
        int r = i % LOG_RIGHE;

        if (ag_log[r][0])
            gui_testo_esteso(3, AG_RIGA_LOG + (i - da), ag_log[r], 0, AG_DY_LOG,
                             AG_LARG_SEZ - 6);
    }
    if (!ag_log_n)
        gui_testo_esteso(3, AG_RIGA_LOG, S(VS_AG_NOLOG), 0,
                         AG_DY_LOG, AG_LARG_SEZ - 6);
}

/* ---------------------------------------------------------- stato del bus */
static void aggiorna(void)
{
    ag_st_ok = bus_chiedi(DOPUSMSG_AGENT_STATUS, &ag_st) ? 1 : 0;
    if (!ag_st_ok) {
        logmsg(S(VS_AG_NOREPLY));
        return;
    }
    logmsg(S(VS_AG_READ));
}

static void chiudi_visori(void)
{
    struct AgentClose ac;
    char buf[80], *d;

    ac.closed = 0;
    if (!bus_chiedi(DOPUSMSG_AGENT_CLOSEVIEWERS, &ac)) {
        logmsg(S(VS_AG_NOCLOSE));
        return;
    }
    d = app_str(buf, S(VS_AG_CLOSED)); d = app_num(d, ac.closed);
    logmsg(buf);
}

/* ------------------------------------------------------------------- ASL */
/* PORT (12/11/26): richiesta dell'utente: il requester del prompt aveva il
   titolo generico di ASL e sembrava un CARICAMENTO. Ora ha un titolo che dice
   cosa si fa ("Salva il prompt in:"), il pulsante giusto e, per il salvataggio,
   ASLFR_DoSaveMode. Si usano i tag invece di scrivere rf_File/rf_Dir a mano. */
static int scegli_file(char *path, int max, const char *nomefile, const char *cartella,
                       const char *titolo, const char *pulsante, int salva)
{
    struct FileRequester *fr;
    struct TagItem tags[] = {
        { ASLFR_TitleText,     0 },
        { ASLFR_PositiveText,  0 },
        { ASLFR_InitialFile,   0 },
        { ASLFR_InitialDrawer, 0 },
        { ASLFR_DoSaveMode,    0 },
        { TAG_DONE,            0 }
    };

    tags[0].ti_Data = (ULONG)titolo;
    tags[1].ti_Data = (ULONG)pulsante;
    tags[2].ti_Data = (ULONG)(nomefile ? nomefile : "");
    tags[3].ti_Data = (ULONG)(cartella ? cartella : "");
    tags[4].ti_Data = (ULONG)(salva ? TRUE : FALSE);

    if (!AslBase) AslBase = OpenLibrary((CONST_STRPTR)"asl.library", 37);
    if (!AslBase) return 0;
    if (!(fr = (struct FileRequester *)AllocAslRequest(ASL_FileRequest, tags))) return 0;

    {
        int r = AslRequest(fr, asl_pos_tags("DOpusASL", gui_finestra()));
        asl_pos_salva("DOpusASL", fr->fr_LeftEdge, fr->fr_TopEdge, fr->fr_Width, fr->fr_Height);
        if (!r) { FreeAslRequest(fr); return 0; }
    }
    {
        strncpy(path, fr->rf_Dir, max - 1); path[max - 1] = 0;
        AddPart((STRPTR)path, (STRPTR)fr->rf_File, max - 1);
    }
    FreeAslRequest(fr);
    return (path[0] != 0);
}

static void scegli_tool_ai(void)
{
    char path[300];

    path[0] = 0;
    if (scegli_file(path, sizeof(path), "amigentd", "C:",
                    S(VS_AG_ASL_TOOL), S(VS_AG_ASL_OKTOOL), 0)) {
        scrivi_env("DOpusToolAIPath", path);
        logmsg(S(VS_AG_PATHSAVED));
        aggiorna();
    }
    else logmsg(S(VS_AG_PATHCANCEL));
}

/* ------------------------------------------------- prompt per la propria IA */
/* PORT (12/11/26): prompt v2 (coda, -w, comandi Intuition) */
static int prompt_ids[] = {
    VS_PB_00,
    -1,
    VS_PB_01,
    VS_PB_02,
    -1,
    VS_PB_03,
    VS_PB_04,
    VS_PB_05,
    VS_PB_06,
    VS_PB_07,
    VS_PB_08,
    VS_PB_09,
    VS_PB_10,
    VS_PB_11,
    -1,
    VS_PB_12,
    VS_PB_13,
    VS_PB_14,
    VS_PB_15,
    VS_PB_16,
    VS_PB_17,
    -1,
    VS_PB_18,
    VS_PB_19,
    VS_PB_20,
    VS_PB_21,
    VS_PB_22,
    VS_PB_23,
    VS_PB_24,
    VS_PB_25,
    VS_PB_26,
    VS_PB_27,
    VS_PB_28,
    -1,
    VS_PB_29,
    VS_PB_30,
    VS_PB_31,
    -1,
    VS_PB_32,
    VS_PB_33,
    VS_PB_34,
    VS_PB_35,
    VS_PB_36,
    VS_PB_37,
    -1,
    VS_PB_T0, VS_PB_T1, VS_PB_T2, VS_PB_T3, VS_PB_T4, VS_PB_T5, VS_PB_T6, VS_PB_T7, VS_PB_T8, VS_PB_T9, VS_PB_TA, VS_PB_TB, VS_PB_TC,    /* PORT 1.1.5 */
    -2 };


static void scrivi_prompt(void)
{
    char path[300];
    BPTR f;
    int i;

    path[0] = 0;
    /* PORT 1.1: proposto in PROGDIR: (RAM: si perdeva al riavvio) */
    if (!scegli_file(path, sizeof(path), "AgenteIA-Prompt.txt", "PROGDIR:",
                     S(VS_AG_ASL_SAVE), S(VS_AG_ASL_OKSAVE), 1)) {
        logmsg(S(VS_AG_PRCANCEL));
        return;
    }
    if (!(f = Open((CONST_STRPTR)path, MODE_NEWFILE))) {
        logmsg(S(VS_AG_NOWRITE));
        return;
    }
    for (i = 0; prompt_ids[i] != -2; i++) {
        const char *r = (prompt_ids[i] >= 0) ? S(prompt_ids[i]) : "";

        Write(f, (APTR)r, strlen(r));
        Write(f, (APTR)"\n", 1);
    }
    /* PORT 1.1: cosa c'e' di amigent su QUESTO Amiga, adesso */
    {
        char v[24], riga[400];
        Write(f, (APTR)"\n", 1);
        if (amigent_presente() && amigent_versione(v, sizeof(v))) {
            sprintf(riga, S(VS_PB_AM1), v);
            Write(f, (APTR)riga, strlen(riga)); Write(f, (APTR)"\n", 1);
            Write(f, (APTR)S(VS_PB_AM2), strlen(S(VS_PB_AM2))); Write(f, (APTR)"\n", 1);
        }
        else {
            Write(f, (APTR)S(VS_PB_AM0), strlen(S(VS_PB_AM0))); Write(f, (APTR)"\n", 1);
        }
    }
    Close(f);
    logmsg(S(VS_AG_PRSAVED));
    logmsg(path);
}

/* ------------------------------------------------------------------- main */
int main(int argc, char *argv[])
{
    char **dummy = NULL;
    int arg, uscita = 0;

    if (argc == 0 && argv) {                    /* lancio da DOpus (WBStartup) */
        struct WBStartup *st = (struct WBStartup *)argv[0];

        if (st && st->sm_NumArgs > 0) {
            if (!(dummy = AllocMem(sizeof(char *) * 16, MEMF_CLEAR))) return 0;
            for (arg = 0; arg < st->sm_NumArgs && arg < 16; arg++)
                dummy[arg] = st->sm_ArgList[arg].wa_Name;
            argc = st->sm_NumArgs;
            argv = dummy;
        }
    }
    for (arg = 1; arg < argc; arg++)
        if (argv[arg][0] == '&') ag_porta = &argv[arg][1];

    TraceInit("dopus_agenteia");

    ag_agente = leggi_env_flag("DOpusAgent", 0);   /* PORT (13/11/26): spento di default */
    ag_chiede = leggi_env_flag("DOpusAgentAsk", 1);
    ag_async  = leggi_env_flag("DOpusAsync", 1);
    ag_trace  = leggi_env_flag("DOpusTrace", 0);

    if (!gui_apri("AgenteIA", AG_LARG, AG_ALT, ag_porta)) {
        if (dummy) FreeMem(dummy, sizeof(char *) * 16);
        return 0;
    }

    gui_sezione(1, AG_RIGA_SEZ1, AG_LARG_SEZ, 13, S(VS_AG_S_INSTALL));
    gui_sezione(1, AG_RIGA_SEZ2, AG_LARG_SEZ, 11, S(VS_AG_S_PREFS));
    gui_sezione(1, AG_RIGA_SEZ3, AG_LARG_SEZ, 6, "Log");

    {   /* etichette dei pulsanti nella lingua dell'utente */
        static const struct { int g, id; } et[] = {
            { AG_BTN_PATH, VS_AG_B_PATH }, { AG_BTN_PROMPT, VS_AG_B_PROMPT },
            { AG_BTN_VISORI, VS_AG_B_VIEWERS }, { AG_BTN_PULISCI, VS_AG_B_CLEAR },
            { AG_BTN_AGG, VS_AG_B_UPDATE }, { AG_BTN_CHIUDI, VS_AG_B_CLOSE } };
        int k;
        struct TagItem *t;

        for (k = 0; k < 6; k++)
            for (t = ag_tags[et[k].g]; t->ti_Tag != TAG_END; t++)
                if (t->ti_Tag == RO_Text) t->ti_Data = (ULONG)S(et[k].id);
    }
    if (!gui_gadget(ag_tags, AG_NUM_GADGETS)) {
        gui_chiudi();
        if (dummy) FreeMem(dummy, sizeof(char *) * 16);
        return 0;
    }

    /* le spunte devono mostrare le preferenze VERE, non il valore predefinito */
    gui_gadget_stato(AG_CHK_AGENTE, ag_agente);
    gui_gadget_stato(AG_CHK_CHIEDI, ag_chiede);
    gui_gadget_stato(AG_CHK_ASYNC,  ag_async);
    gui_gadget_stato(AG_CHK_TRACE,  ag_trace);

    gui_refresh();
    logmsg(S(VS_AG_STARTED));
    aggiorna();
    disegna_contenuto();

    while (!uscita) {
        struct IntuiMessage *msg;
        ULONG classe = 0;
        UWORD codice = 0;
        int id = -1;

        while ((msg = gui_msg())) {
            classe = msg->Class;
            codice = msg->Code;
            if (classe == IDCMP_GADGETUP && msg->IAddress)
                id = (int)((struct Gadget *)msg->IAddress)->GadgetID;
            gui_reply(msg);

            switch (classe) {
                case IDCMP_REFRESHWINDOW:
                    gui_ridisegna();
                    disegna_contenuto();
                    break;

                case IDCMP_GADGETUP:
                    switch (id) {
                        case AG_CHK_AGENTE:
                            ag_agente = (gui_gadget_n(AG_CHK_AGENTE)->Flags & GFLG_SELECTED) ? 1 : 0;
                            scrivi_env("DOpusAgent", ag_agente ? "1" : "0");
                            logmsg(ag_agente ? S(VS_AG_BUSON) : S(VS_AG_BUSRO));
                            disegna_contenuto();
                            break;
                        case AG_CHK_CHIEDI:
                            ag_chiede = (gui_gadget_n(AG_CHK_CHIEDI)->Flags & GFLG_SELECTED) ? 1 : 0;
                            scrivi_env("DOpusAgentAsk", ag_chiede ? "1" : "0");
                            logmsg(ag_chiede ? S(VS_AG_ASKON) : S(VS_AG_ASKOFF));
                            disegna_contenuto();
                            break;
                        case AG_CHK_ASYNC:
                            ag_async = (gui_gadget_n(AG_CHK_ASYNC)->Flags & GFLG_SELECTED) ? 1 : 0;
                            scrivi_env("DOpusAsync", ag_async ? "1" : "0");
                            logmsg(ag_async ? S(VS_AG_ASYNCON) : S(VS_AG_ASYNCOFF));
                            disegna_contenuto();
                            break;
                        case AG_CHK_TRACE:
                            ag_trace = (gui_gadget_n(AG_CHK_TRACE)->Flags & GFLG_SELECTED) ? 1 : 0;
                            scrivi_env("DOpusTrace", ag_trace ? "1" : "0");
                            logmsg(ag_trace ? S(VS_AG_TRON) : S(VS_AG_TROFF));
                            disegna_contenuto();
                            break;
                        case AG_BTN_PULISCI:
                            ag_log_n = 0;
                            ag_scroll = 0;
                            logmsg(S(VS_AG_CLEARED));
                            disegna_contenuto();
                            break;
                        case AG_BTN_AGG:
                            aggiorna();
                            disegna_contenuto();
                            break;
                        case AG_BTN_PATH:
                            scegli_tool_ai();
                            disegna_contenuto();
                            break;
                        case AG_BTN_PROMPT:
                            scrivi_prompt();
                            disegna_contenuto();
                            break;
                        case AG_BTN_VISORI:
                            chiudi_visori();
                            disegna_contenuto();
                            break;
                        case AG_BTN_CHIUDI:
                            uscita = 1;
                            break;
                    }
                    break;

                case IDCMP_CLOSEWINDOW:
                    uscita = 1;
                    break;

                case IDCMP_VANILLAKEY:
                    if (codice == 0x1b) uscita = 1;
                    break;
            }
        }
        if (!uscita) gui_attendi();
    }

    gui_chiudi();

    if (AslBase) CloseLibrary(AslBase);
    if (dummy) FreeMem(dummy, sizeof(char *) * 16);
    if (DOpusBase) CloseLibrary((struct Library *)DOpusBase);
    vloc_chiudi();
    return 0;
}
