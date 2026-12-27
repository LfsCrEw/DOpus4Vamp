/* agent.c - PORT ADDITION (11/11/26): il lato DOpus del "bus" (vedi
 * include/dopus/agent.h per il perche' e per il protocollo).
 *
 * Queste funzioni girano NEL TASK DI DOpus, chiamate da rexx_dispatch(),
 * quindi possono leggere `dopus_curwin`, `status_flags` e `Window` senza
 * rischi di rientranza. Non modificano niente: solo lettura.
 */
#include "dopus.h"
#include <dopus/agent.h>
#include "tastiporta.h"

static void agent_copy(char *dst, const char *src, int max)
{
    int i = 0;

    if (!dst || max < 1) return;
    while (src && src[i] && i < max - 1) { dst[i] = src[i]; ++i; }
    dst[i] = 0;
}

/* ultima funzione lanciata dal bus (per lo stato e il log del modulo) */
static char agent_lastfunc[64];

/* PORT (12/11/26): stato della coda dei comandi (vedi agent_esegui) */
static int   agent_testa = 0, agent_n = 0, agent_occupato = 0;
static ULONG agent_seq_dato = 0, agent_seq_fatto = 0;
static ULONG agent_seq_ora = 0;            /* quello in esecuzione */
static int   agent_fermo = 0;              /* DOpus sta tornando dall'icona: la coda aspetta */

void agent_fill_status(void *arg)
{
    struct AgentStatus *st = (struct AgentStatus *)arg;
    int w;

    if (!st) return;

    st->version      = AGENT_VERSION;
    st->active_window= data_active_window;
    /* v2: occupato anche finche' c'e' qualcosa in coda o in esecuzione */
    /* 1.1.5: da icona STATUS_BUSY puo' essere rimasto dal comando Iconify */
    st->busy         = ((!status_iconified && (status_flags & STATUS_BUSY)) || agent_n > 0 || agent_occupato) ? 1 : 0;
    st->queued       = agent_n + (agent_occupato ? 1 : 0);
    st->seq_done     = agent_seq_fatto;
    st->seq_last     = agent_seq_dato;
    st->requester    = (Window && Window->FirstRequest) ? 1 : 0;
    st->iconified    = status_iconified ? 1 : 0;
    agent_copy(st->dopusver, str_version_string, 32);
    agent_copy(st->lastfunc, agent_lastfunc, 64);
    st->libver = DOpusBase->LibNode.lib_Version;
    st->librev = DOpusBase->LibNode.lib_Revision;

    for (w = 0; w < 2; w++) {
        st->entries[w] = st->filesel[w] = st->bytestot[w] = 0;
        st->dir[w][0]  = 0;
        if (dopus_curwin[w]) {
            agent_copy(st->dir[w], dopus_curwin[w]->directory, 256);
            st->entries[w]  = dopus_curwin[w]->total;
            st->filesel[w]  = dopus_curwin[w]->filesel + dopus_curwin[w]->dirsel;
            st->bytestot[w] = (dopus_curwin[w]->bytestot > 0x7FFFFFFFLL) ? 0x7FFFFFFF
                              : (LONG)dopus_curwin[w]->bytestot;   /* PORT 1.1.1 */
        }
    }
}

/* PORT (11/11/26): niente lsprintf per comporre le righe del list.
 * `lsprintf` (RawDoFmt del 1992) con `%c` restituiva una stringa VUOTA: il
 * buffer arrivava al chiamante vuoto pur con count giusto (visto dal vivo).
 * Qui si scrive a mano: nessuna dipendenza dal formattatore. */
static char *agent_num(long v, char *d)
{
    char b[16];
    int i = 0, neg = (v < 0);
    ULONG u = neg ? (ULONG)(-v) : (ULONG)v;

    do { b[i++] = (char)('0' + (u % 10)); u /= 10; } while (u);
    if (neg) *d++ = '-';
    while (i) *d++ = b[--i];
    return d;
}

void agent_fill_list(void *arg)
{
    struct AgentList *al = (struct AgentList *)arg;
    struct DirectoryWindow *dw;
    struct Directory *entry;
    ULONG used = 0;
    LONG n = 0, tag;

    if (!al) return;
    al->count = 0;
    al->truncated = 0;
    if (!al->buf || al->buflen < 8) return;
    al->buf[0] = 0;
    if (al->win < 0 || al->win > 1) return;

    dw = dopus_curwin[al->win];
    if (!dw) return;

    for (entry = dw->firstentry; entry; entry = entry->next) {
        char line[512];
        int len;

        if (al->only_selected && !entry->selected) continue;

        /* PORT (11/11/26): in DOpus 4 i FILE hanno type < 0 (ENTRY_FILE = -1)
           e le cartelle type > 0. Prima ogni file usciva come 'D' e ogni
           cartella come '?': l'agente leggeva una lista di sole cartelle. */
        if (entry->type < 0)                     tag = 'F';
        else if (entry->type == ENTRY_DEVICE ||
                 entry->type >= ENTRY_CUSTOM)    tag = '?';
        else                                     tag = 'D';

        {
            char *d = line;
            int k = 0;

            *d++ = (char)tag;
            *d++ = '|';
            d = agent_num((entry->size > 0x7FFFFFFFLL) ? 0x7FFFFFFFL : (long)entry->size, d);
            *d++ = '|';
            d = agent_num(entry->selected, d);
            *d++ = '|';
            while (entry->name[k] && d < &line[sizeof(line) - 2]) *d++ = entry->name[k++];
            *d++ = '\n';
            *d = 0;
        }
        len = strlen(line);

        if (used + (ULONG)len + 1 >= al->buflen) { al->truncated = 1; break; }
        CopyMem(line, &al->buf[used], len);
        used += len;
        ++n;
    }

    al->buf[used] = 0;
    al->count = n;
}

static int agent_match(const char *name, struct AgentSelect *as)
{
    int i;

    if (as->all) return 1;
    if (!name || !as->name[0]) return 0;
    for (i = 0; as->name[i] && name[i]; i++) {
        char a = as->name[i], b = name[i];
        if (a >= 'a' && a <= 'z') a -= 32;
        if (b >= 'a' && b <= 'z') b -= 32;
        if (a != b) return 0;
    }
    return (as->name[i] == 0 && name[i] == 0);
}

void agent_do_select(void *arg)
{
    struct AgentSelect *as = (struct AgentSelect *)arg;
    struct DirectoryWindow *dw;
    struct Directory *e;

    if (!as) return;
    as->count = 0;
    if (as->win < 0 || as->win > 1) return;
    dw = dopus_curwin[as->win];
    if (!dw) return;

    for (e = dw->firstentry; e; e = e->next) {
        if (!agent_match(e->name, as)) continue;
        if (as->deselect) {
            if (!e->selected) continue;
            e->selected = FALSE;
        }
        else {
            if (e->selected) continue;
            e->selected = TRUE;
        }
        updateselectinfo(e, as->win, 1);
        ++as->count;
    }
    refreshwindow(as->win, 0);
}

/* PORT (11/11/26): ATTENZIONE, qui c'e' un cambio di modello rispetto alla
 * prima versione. Chiamare `dofunctionstring()` **dentro** il dispatcher
 * bloccava DOpus e la risposta al chiamante arrivava solo alla fine della
 * funzione. La funzione viene quindi eseguita nel ciclo principale, sulla
 * strada dei tasti rapidi (`dopus_globalhotkey` + `INPUTSIG_HOTKEY`).
 *
 * PORT (12/11/26): CODA VERA. Prima c'era UN solo posto (`agent_funcbuf` e
 * un solo `dopus_globalhotkey`): due `func` mandate di fila prima che DOpus
 * eseguisse la prima facevano perdere la prima (visto dal vivo: *OtherWindow
 * sparito, Print partito sul pannello sbagliato). Ora i comandi (func, cd,
 * active) entrano in una coda ordinata da AGENT_CODA posti; ognuno ha un
 * numero di sequenza. Il ciclo principale ne esegue UNO per volta
 * (agent_esegui) e riarma il segnale per il successivo. Lo stato riporta
 * busy=1 finche' la coda non e' vuota (C7: waitidle non risponde piu' "idle"
 * prima che il comando sia partito).
 */
#define AGENT_CODA   16
#define AQ_FUNC      1
#define AQ_CD        2
#define AQ_ACTIVE    3
#define AQ_APRI      5       /* PORT 1.1.5: OpenFile, come un doppio clic */
#define AQ_TASTO     4       /* PORT 1.1.5: pulsante di un pannello (tasti.c) */

struct agent_voce {
    int   tipo, win;
    ULONG seq;
    char  testo[256];
    char  nome[TASTO_NOME];         /* AQ_TASTO */
    struct dopusfuncpar par;        /* AQ_TASTO */
    char  file[256];                /* AQ_TASTO: file lasciato sul pulsante */
};

static struct agent_voce agent_coda[AGENT_CODA];
/* (contatori della coda dichiarati in cima al file) */
static struct dopushotkey agent_hotkey;    /* solo un segnaposto riconoscibile */

/* arma il ciclo principale per il prossimo comando, se il posto e' libero
   (un tasto rapido dell'utente puo' occuparlo: si riprova dopo di lui) */
void agent_kick(void)
{
    if (agent_n > 0 && !agent_occupato && !agent_fermo && !dopus_globalhotkey) {
        dopus_globalhotkey = &agent_hotkey;
        Signal((struct Task *)main_proc, INPUTSIG_HOTKEY);
    }
}

/* PORT 1.1.5 (27/12/26): da iconify(). Mandata dalla coda (func "*Iconify", o un
   pulsante di un pannello), iconify() torna solo quando DOpus si riapre: senza
   questo il comando restava "in corso" e la coda ferma, UnIconify compreso.
   1 = icona pronta, 0 = finestra riaperta, -1 = UnIconify: i comandi dopo
   aspettano la finestra (cd e active da icona andrebbero persi). */
void agent_icona(int come)
{
    agent_fermo = (come < 0);
    if (come > 0 && agent_occupato) {
        agent_seq_fatto = agent_seq_ora;
        agent_occupato = 0;
        status_flags &= ~STATUS_FROMHOTKEY;
    }
    agent_kick();
}

int agent_e_suo(struct dopushotkey *h)
{
    return (h == &agent_hotkey);
}

static ULONG agent_accoda(int tipo, int win, const char *testo, int max)
{
    struct agent_voce *v;
    int i;

    if (agent_n >= AGENT_CODA) return 0;              /* coda piena */
    v = &agent_coda[(agent_testa + agent_n) % AGENT_CODA];
    v->tipo = tipo;
    v->win  = win;
    v->nome[0] = v->file[0] = 0;
    for (i = 0; testo && i < max && i < (int)sizeof(v->testo) - 1 && testo[i]; i++)
        v->testo[i] = testo[i];
    v->testo[i] = 0;
    v->seq = ++agent_seq_dato;
    if (!v->seq) v->seq = ++agent_seq_dato;           /* 0 vuol dire "rifiutato" */
    agent_n++;

    if (tipo == AQ_FUNC) {
        for (i = 0; i < 63 && v->testo[i]; i++) agent_lastfunc[i] = v->testo[i];
        agent_lastfunc[i] = 0;
    }
    agent_kick();
    return v->seq;
}

/* PORT 1.1.5: un pulsante di un pannello esterno, coi suoi flag, stack... */
int agent_accoda_tasto(struct TastoDati *t, char *file)
{
    struct agent_voce *v;

    if (agent_n >= AGENT_CODA || !t->func[0]) return 0;
    v = &agent_coda[(agent_testa + agent_n) % AGENT_CODA];
    v->par.which = t->which;
    v->par.stack = (t->stack >= 4000) ? t->stack : 4000;
    v->par.key   = t->key;
    v->par.qual  = t->qual;
    v->par.type  = t->type;
    v->par.pri   = t->pri;
    v->par.delay = t->delay;
    /* agent_accoda() puo' solo armare il segnale: si esegue piu' tardi, dal
       ciclo principale, quindi il nome si puo' scrivere dopo */
    if (!agent_accoda(AQ_TASTO, 0, t->func, sizeof(v->testo) - 1)) return 0;
    agent_copy(v->nome, t->nome, TASTO_NOME);
    if (file) agent_copy(v->file, file, sizeof(v->file));
    return 1;
}

/* comando interno OpenFile: in coda, cosi' parte dal ciclo principale come un
   doppio clic vero e non dentro un altro comando */
void agent_accoda_apri(char *file)
{
    if (file && file[0]) agent_accoda(AQ_APRI, 0, file, 255);
}

/* esegue il primo comando in coda: chiamata dal ciclo principale quando il
   tasto rapido arrivato e' il nostro (doidcmp.c, main11.c) */
void agent_esegui(void)
{
    struct agent_voce v;

    if (agent_n <= 0) return;
    v = agent_coda[agent_testa];
    agent_testa = (agent_testa + 1) % AGENT_CODA;
    agent_n--;
    agent_occupato = 1;
    agent_seq_ora = v.seq;

    switch (v.tipo) {
        case AQ_FUNC: {
            struct dopusfuncpar par;

            par.which = FLAG_ASYNC;
            par.stack = 8000;
            par.key   = 0xFF;
            par.qual  = 0;
            par.type  = 0;
            par.pri   = 0;
            par.delay = 0;
            status_flags |= STATUS_FROMHOTKEY;
            dofunctionstring(v.testo, "agente", NULL, &par);
            status_flags &= ~STATUS_FROMHOTKEY;
            break;
        }
        case AQ_TASTO:
            /* come un clic su un pulsante di DOpus (doidcmp.c). Se intanto
               DOpus e' diventato un'icona, come un tasto rapido */
            if (status_iconified) {
                /* gli stessi flag dei tasti rapidi (main11.c): iconificare di
                   nuovo o rileggere le liste qui non si puo' */
                v.par.which &= FLAG_OUTWIND | FLAG_NOQUOTE | FLAG_SHELLUP | FLAG_DOPUSUP;
                v.par.which |= FLAG_ASYNC;
                if (v.par.which & FLAG_OUTWIND) v.par.which |= FLAG_WB2F;
                status_flags |= STATUS_FROMHOTKEY;
            }
            if (v.file[0]) {
                /* come un'icona lasciata su un pulsante (doidcmp.c) */
                strcpy(func_external_file, v.file);
                if (func_external_file[strlen(func_external_file) - 1] == ':')
                    TackOn(func_external_file, "Disk.info", 256);
                if (!CheckExist(func_external_file, NULL)) StrConcat(func_external_file, ".info", 256);
            }
            dofunctionstring(v.testo, v.nome, NULL, &v.par);
            func_external_file[0] = 0;
            status_flags &= ~STATUS_FROMHOTKEY;
            status_haveaborted = 0;
            break;
        case AQ_APRI: {
            char dir[256], nome[256];

            /* come un'icona lasciata sulla barra di stato (doidcmp.c, main11.c) */
            strcpy(dir, v.testo);
            strcpy(nome, BaseName(dir));
            if (!nome[0]) break;
            *(BaseName(dir)) = 0;
            strcpy(func_external_file, v.testo);
            ftype_doubleclick(dir, nome, 0);
            func_external_file[0] = 0;
            if (status_iconified && Window) ModifyIDCMP(Window, ICON_IDCMP);
            unbusy();
            status_haveaborted = 0;
            break;
        }
        case AQ_CD:
            /* come il trascinamento di un cassetto sulla finestra (doidcmp.c) */
            if (!status_iconified && v.win >= 0 && v.win <= 1) {
                strcpy(str_pathbuffer[v.win], v.testo);
                checkdir(str_pathbuffer[v.win], &path_strgadget[v.win]);
                startgetdir(v.win, SGDFLAGS_CANMOVEEMPTY);
            }
            break;
        case AQ_ACTIVE:
            if (!status_iconified && v.win >= 0 && v.win <= 1 && v.win != data_active_window)
                makeactive(v.win, 0);
            break;
    }

    agent_occupato = 0;
    /* se era Iconify, da icona ne sono gia' passati altri: mai indietro */
    if ((LONG)(v.seq - agent_seq_fatto) > 0) agent_seq_fatto = v.seq;
    agent_kick();                       /* il prossimo, se c'e' */
}

void agent_do_func(void *arg)
{
    struct AgentFunc *af = (struct AgentFunc *)arg;

    if (!af) return;
    af->started = 0;
    af->seq = 0;
    if (!af->func[0]) return;
    /* PORT (12/11/26): al massimo sizeof(func)-1 caratteri: prima si
       copiava fino a 127 da un campo di 96 (lettura oltre la struttura) */
    af->seq = agent_accoda(AQ_FUNC, 0, af->func, (int)sizeof(af->func) - 1);
    af->started = af->seq ? 1 : 0;
}

void agent_do_cd(void *arg)
{
    struct AgentCd *ac = (struct AgentCd *)arg;

    if (!ac) return;
    ac->seq = 0;
    if (ac->win < 0 || ac->win > 1 || !ac->path[0]) return;
    ac->seq = agent_accoda(AQ_CD, (int)ac->win, ac->path, (int)sizeof(ac->path) - 1);
}

void agent_do_active(void *arg)
{
    struct AgentActive *aa = (struct AgentActive *)arg;

    if (!aa) return;
    aa->seq = 0;
    if (aa->win < 0 || aa->win > 1) return;
    aa->seq = agent_accoda(AQ_ACTIVE, (int)aa->win, NULL, 0);
}

/* PORT (11/11/26): "chiudi i visori".
 * Ogni visore (processo figlio dell'arbiter) crea una porta `DOPUS_VIEW<n>`
 * e la tiene: `mp_SigTask` del port e' il suo task. Si manda SIGBREAKF_CTRL_C
 * e il visore esce dal suo ciclo, esattamente come col gadget di chiusura.
 * Non si tocca la memoria altrui e non serve nessun protocollo nuovo.
 */
int agent_close_viewers(void)
{
    char pname[20];
    int i, closed = 0;

    for (i = 0; i < 20; i++) {
        struct MsgPort *port;

        lsprintf(pname, "DOPUS_VIEW%ld", (long)i);
        /* PORT (12/11/26): Forbid fra FindPort e Signal, altrimenti il
           visore puo' chiudere porta e task nel mezzo (B6). */
        Forbid();
        if ((port = FindPort((CONST_STRPTR)pname)) && port->mp_SigTask) {
            Signal(port->mp_SigTask, SIGBREAKF_CTRL_C);
            ++closed;
        }
        Permit();
    }
    return closed;
}

/* PORT (11/11/26): l'interruttore "Agente: ATTIVO" del modulo scrive
 * ENV/ENVARC:DOpusAgent. Qui DOpus lo legge a ogni comando: con 0 il bus
 * risponde solo a STATUS (lettura) e rifiuta SELECT/FUNC/CHIUDIVISORI.
 * Cosi' la spunta non e' decorativa.
 */
int agent_enabled(void)
{
    char buf[8];
    LONG n;

    n = GetVar((CONST_STRPTR)"DOpusAgent", (STRPTR)buf, sizeof(buf) - 1, 0);
    if (n >= 0) { buf[n] = 0; return (buf[0] != '0'); }
    /* PORT (13/11/26): senza ENV:DOpusAgent il bus e' SPENTO (solo STATUS):
       dopo la prima installazione l'agente non deve essere attivo. Lo
       accende l'utente con la spunta del modulo AgenteIA. */
    return(0);
}
