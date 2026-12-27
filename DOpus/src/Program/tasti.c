/* tasti.c - PORT 1.1.5 (26/12/26): il lato DOpus dei pannelli di pulsanti
 * esterni (modulo DOpus_Tasti, idea dell'utente). Vedi port/tastiporta.h.
 *
 * Il modulo e' un programma a parte: DOpus lo avvia, gli dice schermo e
 * colori, e quando chiude la finestra (icona, Config, uscita) lo avvisa. I
 * clic arrivano come messaggi e si eseguono dal ciclo principale, nella
 * stessa coda del bus (agent.c): esattamente come un pulsante di DOpus. */
#include "dopus.h"
#include "trace.h"
#include "tastiporta.h"

static int avvio_fatto,va_a_icona;

static struct TastiMsg *nuovo_msg(int cmd)
{
    struct TastiMsg *tm;
    struct VisInfo vis;
    int a;

    if (!(tm=AllocVec(sizeof(struct TastiMsg),MEMF_PUBLIC|MEMF_CLEAR))) return(NULL);
    tm->m.mn_Length=sizeof(struct TastiMsg);
    tm->magia=TASTI_MAGIA;
    tm->cmd=cmd;
    LStrnCpy(tm->porta,str_arexx_portname,sizeof(tm->porta)-1);
    if (Window) {
        nome_schermo(Window->WScreen,tm->schermo,sizeof(tm->schermo));
        memset((char *)&vis,0,sizeof(vis));
        fill_out_visinfo(&vis,MainScreen);
        tm->fg=vis.vi_fg; tm->bg=vis.vi_bg;
        tm->shine=vis.vi_shine; tm->shadow=vis.vi_shadow;
        for (a=0;a<16;a++) tm->penne[a]=screen_pens[a].pen;
    }
    return(tm);
}

static void nome_porta(char *buf)
{
    lsprintf(buf,"%s%ld",TASTI_PORTA,(long)system_dopus_runcount);
}

/* 1 = consegnato (il messaggio e' del modulo); 0 = il modulo non c'e' */
static int consegna(struct TastiMsg *tm)
{
    struct MsgPort *p;
    char porta[32];

    nome_porta(porta);
    Forbid();
    if ((p=FindPort((CONST_STRPTR)porta))) PutMsg(p,(struct Message *)tm);
    Permit();
    return(p!=NULL);
}

/* avvisa il modulo solo se c'e' gia' */
static int avvisa(int cmd)
{
    struct TastiMsg *tm;

    if (!(tm=nuovo_msg(cmd))) return(0);
    if (consegna(tm)) return(1);
    FreeVec(tm);
    return(0);
}

static int manda_avviando(struct TastiMsg *tm)
{
    char porta[32],arg[16];

    if (!tm) return(0);
    if (consegna(tm)) return(1);
    nome_porta(porta);
    lsprintf(arg,"%ld\n",(long)system_dopus_runcount);
    if (avvia_modulo_fuori("DOpus_Tasti",porta,arg) && consegna(tm)) return(1);
    FreeVec(tm);
    return(0);
}

/* comando interno ButtonPanel [nome] */
void tasti_apri(char *nome)
{
    struct TastiMsg *tm;

    if (nome) while (*nome==' ') ++nome;
    /* "ButtonPanel *": da DOpusCmd, il modulo serve in ascolto e basta */
    if (nome && nome[0]=='*' && !nome[1]) {
        manda_avviando(nuovo_msg(TASTI_RESTA));
        return;
    }
    if (!Window || status_iconified || !(tm=nuovo_msg(TASTI_APRI))) return;
    if (nome) {
        LStrnCpy(tm->nome,nome,sizeof(tm->nome)-1);
    }
    if (!manda_avviando(tm)) dostatustext(globstring[STR_UNABLE_TO_LOAD_MODULE]);
}

/* pannelli "apri con DOpus": il modulo scrive ENV:DOpusTasti = 1 se ce n'e' */
void tasti_avvio(void)
{
    char b[4];
    LONG n;

    if (avvio_fatto || !Window || status_iconified) return;
    avvio_fatto=1;
    n=GetVar((CONST_STRPTR)"DOpusTasti",(STRPTR)b,sizeof(b)-1,0);
    if (n>0 && b[0]=='1') manda_avviando(nuovo_msg(TASTI_AVVIO));
}

/* da SetUp(): la finestra c'e' (o e' cambiata) */
void tasti_mostra(void)
{
    if (!Window || status_iconified) return;
    if (!avvio_fatto) tasti_avvio();        /* DOpus era partito come icona */
    else avvisa(TASTI_MOSTRA);
}

/* da closedisplay(). 1 = il modulo c'e': dargli il tempo di chiudere */
int tasti_nascondi(void) { return(avvisa(va_a_icona?TASTI_ICONA:TASTI_NASCONDI)); }

/* da iconify(): closedisplay() e' la stessa per icona, Config e uscita */
void tasti_a_icona(int si) { va_a_icona=si; }

/* il pannello che sta sotto il punto x,y della finestra di DOpus, o NULL */
struct Window *tasti_sotto(int x,int y)
{
    struct Screen *s=Window->WScreen;
    struct Window *w=NULL;
    struct Layer *l;
    struct MsgPort *p;
    char porta[32];

    nome_porta(porta);
    LockLayerInfo(&s->LayerInfo);
    if ((l=WhichLayer(&s->LayerInfo,x+Window->LeftEdge,y+Window->TopEdge))) w=(struct Window *)l->Window;
    Forbid();
    if (!w || w==Window || !(p=FindPort((CONST_STRPTR)porta)) || !w->UserPort ||
        w->UserPort->mp_SigTask!=p->mp_SigTask) w=NULL;
    Permit();
    UnlockLayerInfo(&s->LayerInfo);
    return(w);
}

static int manda_voce(struct Window *w,int x,int y,int win,struct Directory *e,int molti)
{
    struct TastiMsg *tm;

    if (!e || !e->name || e->type==ENTRY_CUSTOM || !(tm=nuovo_msg(TASTI_LASCIA))) return(0);
    tm->win=w; tm->molti=molti;
    tm->x=x+Window->LeftEdge; tm->y=y+Window->TopEdge;
    if (e->type!=ENTRY_DEVICE) strcpy(tm->file,str_pathbuffer[win]);
    if (strlen(tm->file)+strlen(e->name)+2>sizeof(tm->file)) { FreeVec(tm); return(0); }
    if (e->type==ENTRY_DEVICE) strcpy(tm->file,e->name);
    else TackOn(tm->file,e->name,sizeof(tm->file));
    if (consegna(tm)) return(1);
    FreeVec(tm);
    return(0);
}

/* da doselection(): voce trascinata da una lista su un pannello. E NULL =
   tutte le selezionate */
void tasti_lascia(struct Window *w,int x,int y,int win,struct Directory *e)
{
    int n=0;

    /* dentro un archivio i file non hanno un percorso vero */
    if (!(dopus_curwin[win]->flags&DWF_ARCHIVE)) {
        if (e) n=manda_voce(w,x,y,win,e,0);
        else for (e=dopus_curwin[win]->firstentry;e && n<TASTI_BANCO;e=e->next)
            if (e->selected) n+=manda_voce(w,x,y,win,e,1);
    }
    if (!n) DisplayBeep(Window->WScreen);
}

/* da quit() */
void tasti_esci(void) { avvisa(TASTI_ESCI); }

/* ------------------------------------------------ messaggi dal modulo */

static void copia_dati(struct TastoDati *t,struct newdopusfunction *f)
{
    memset((char *)t,0,sizeof(*t));
    if (f->name) LStrnCpy(t->nome,f->name,TASTO_NOME-1);
    if (f->function) LStrnCpy(t->func,f->function,TASTO_FUNC-1);
    t->which=f->which; t->stack=f->stack;
    t->key=f->key; t->qual=f->qual;
    t->type=f->type; t->pri=f->pri; t->delay=f->delay;
    t->fpen=f->fpen; t->bpen=f->bpen;
}

static int nuova_bancata(struct TastoDati *tab)
{
    struct ConfigStuff cstuff;
    struct dopusgadgetbanks *bank;
    int a,n=0,prima;

    for (bank=dopus_firstgadbank;bank;bank=bank->next) ++n;
    prima=n;
    fixcstuff(&cstuff);
    for (a=0;a<GADCOUNT;a++) {
        tab[a].nome[TASTO_NOME-1]=0; tab[a].func[TASTO_FUNC-1]=0;
        AssignGadget(&cstuff,prima,a,tab[a].nome,tab[a].func);
    }
    cstufffix(&cstuff);
    for (bank=dopus_firstgadbank;bank && n;bank=bank->next) --n;
    if (!bank) return(0);
    for (a=0;a<GADCOUNT;a++) {
        struct newdopusfunction *f=&bank->gadgets[a];

        f->which=tab[a].which; f->stack=(tab[a].stack>=4000)?tab[a].stack:4000;
        f->key=tab[a].key; f->qual=tab[a].qual;
        f->type=tab[a].type; f->pri=tab[a].pri; f->delay=tab[a].delay;
        f->fpen=tab[a].fpen&15; f->bpen=tab[a].bpen&15;
    }
    config_changed=1;               /* all'uscita DOpus chiede se salvare */
    dopus_curgadbank=bank;
    data_gadgetrow_offset=0;
    SetUp(0);
    return(1);
}

static void elenco_comandi(struct TastiBus *tb)
{
    ULONG n=0,l;
    int a;

    if (!tb->buf || tb->buflen<2) return;
    for (a=0;commandlist[a].name;a++) {
        if (commandlist[a].flags&(RCL_NOBUTTON|RCL_SYNONYM)) continue;
        l=strlen(commandlist[a].name);
        if (n+l+2>tb->buflen) break;
        strcpy(tb->buf+n,commandlist[a].name);
        n+=l;
        tb->buf[n++]='\n';
    }
    tb->buf[n]=0;
}

/* chiamata da rexx_dispatch(): risponde subito, non esegue niente qui */
void tasti_bus(void *arg)
{
    struct TastiBus *tb=(struct TastiBus *)arg;
    struct DateStamp ds;
    int a;

    if (!tb || tb->magia!=TASTI_MAGIA) return;
    tb->esito=TB_NO;
    /* DOpus sta lavorando (un modulo aperto, una copia...): i suoi pulsanti
       ora non rispondono, e nemmeno questi */
    /* da icona i pannelli rimasti fuori funzionano, come i tasti rapidi: li'
       STATUS_BUSY puo' essere rimasto dal comando Iconify, non conta. Solo la
       bancata nuova no, vuole la finestra */
    if (status_configuring || (status_iconified?
        (status_iconified<0 || tb->op==TB_ESPORTA):(status_flags&STATUS_BUSY || !Window))) {
        tb->esito=TB_OCCUPATO;
        return;
    }
    switch (tb->op) {
        case TB_ESEGUI:
            /* un clic rimasto in attesa per piu' di 2 secondi non vale piu':
               un Delete non deve partire quando l'utente non se l'aspetta */
            DateStamp(&ds);
            a=(ds.ds_Days-tb->ora.ds_Days)*1440+ds.ds_Minute-tb->ora.ds_Minute;
            if (a>1 || a<0 || a*TICKS_PER_SECOND*60+ds.ds_Tick-tb->ora.ds_Tick>2*TICKS_PER_SECOND) {
                tb->esito=TB_OCCUPATO;
                break;
            }
            tb->uno.nome[TASTO_NOME-1]=0; tb->uno.func[TASTO_FUNC-1]=0;
            tb->file[sizeof(tb->file)-1]=0;
            if (agent_accoda_tasto(&tb->uno,tb->file)) tb->esito=TB_FATTO;
            break;
        case TB_BANCO:
            if (!dopus_curgadbank || !tb->tab) break;
            for (a=0;a<GADCOUNT;a++) copia_dati(&tb->tab[a],&dopus_curgadbank->gadgets[a]);
            tb->esito=TB_FATTO;
            break;
        case TB_ESPORTA:
            if (tb->tab && nuova_bancata(tb->tab)) tb->esito=TB_FATTO;
            break;
        case TB_COMANDI:
            elenco_comandi(tb);
            tb->esito=TB_FATTO;
            break;
    }
}
