/* playfuori.c - PORT 1.1.2 (20/12/26): Play in sottofondo.
 *
 * Play, LoopPlay e doppio clic passano il file al modulo DOpus_Play e tornano
 * subito: la musica va avanti e DOpus resta libero. Se il modulo non c'e', il
 * file non e' un suono dello streaming, o ENV:DOpusPlayer vale 0, si torna 0 e
 * si suona come prima (dentro DOpus, ESC o clic per fermare). */
#include "dopus.h"
#include "trace.h"
#include "playporta.h"
#include <dos/dostags.h>

int ahi_e_suono(const char *path);

static int var_zero(char *nome)
{
    char b[4];
    LONG n=GetVar((CONST_STRPTR)nome,(STRPTR)b,sizeof(b)-1,0);

    return(n>0 && b[0]=='0');
}

/* nome pubblico dello schermo dove sta DOpus */
static void nome_schermo(struct Screen *scr,char *out,int max)
{
    struct List *l;
    struct Node *n;

    out[0]=0;
    if (!scr) return;
    l=LockPubScreenList();
    for (n=l->lh_Head;n->ln_Succ;n=n->ln_Succ)
        if (((struct PubScreenNode *)n)->psn_Screen==scr && n->ln_Name) {
            strncpy(out,n->ln_Name,max-1);
            out[max-1]=0;
            break;
        }
    UnlockPubScreenList();
}

/* 1 = consegnato. Se il player non c'e' il messaggio si libera qui. */
static int consegna(struct PlayMsg *pm)
{
    struct MsgPort *p;

    Forbid();
    if ((p=FindPort((CONST_STRPTR)PLAY_PORTA))) PutMsg(p,(struct Message *)pm);
    Permit();
    return(p!=NULL);
}

static struct PlayMsg *nuovo_msg(int cmd)
{
    struct PlayMsg *pm;

    if (!(pm=AllocVec(sizeof(struct PlayMsg),MEMF_PUBLIC|MEMF_CLEAR))) return(NULL);
    pm->m.mn_Length=sizeof(struct PlayMsg);
    pm->magia=PLAY_MAGIA;
    pm->cmd=cmd;
    return(pm);
}

static int avvia_player(void)
{
    char funcpath[256];
    BPTR seg,in,out;
    int a;

    if (!FindSystemFile("DOpus_Play",funcpath,256,SYSFILE_MODULE)) {
        dtrace("PLAY: modulo DOpus_Play non trovato\n");
        return(0);
    }
    if (!(seg=LoadSeg((CONST_STRPTR)funcpath))) return(0);
    in=Open((CONST_STRPTR)"NIL:",MODE_OLDFILE);
    out=Open((CONST_STRPTR)"NIL:",MODE_NEWFILE);
    /* NP_Cli: senza CLI l'avvio del C aspetterebbe il messaggio del Workbench */
    if (!in || !out || !CreateNewProcTags(NP_Seglist,(Tag)seg,
                          NP_FreeSeglist,TRUE,
                          NP_Name,       (Tag)PLAY_PORTA,
                          NP_StackSize,  16384,
                          NP_Priority,   1,
                          NP_Cli,        TRUE,
                          NP_Arguments,  (Tag)"\n",
                          NP_CommandName,(Tag)PLAY_PORTA,
                          NP_Input,      (Tag)in,
                          NP_Output,     (Tag)out,
                          NP_WindowPtr,  -1,
                          TAG_END)) {
        if (in) Close(in);
        if (out) Close(out);
        UnLoadSeg(seg);
        dtrace("PLAY: CreateNewProc fallita\n");
        return(0);
    }
    for (a=0;a<200;a++) {                       /* 4 secondi al massimo */
        struct MsgPort *p;

        Forbid(); p=FindPort((CONST_STRPTR)PLAY_PORTA); Permit();
        if (p) return(1);
        Delay(1);
    }
    dtrace("PLAY: il player non risponde\n");
    return(0);
}

/* PRIMO: 1 = comincia una lista, 0 = si aggiunge. 1 = ci pensa il player. */
int play_fuori(char *path,int loop,int primo)
{
    struct PlayMsg *pm;

    if (strlen(path)>=sizeof(pm->path) || var_zero("DOpusPlayer") ||
        var_zero("DOpusAudio") || !ahi_e_suono(path)) return(0);
    if (!(pm=nuovo_msg(primo?PLAY_SUONA:PLAY_AGGIUNGI))) return(0);
    strcpy(pm->path,path);
    pm->loop=loop;
    if (Window) {
        struct VisInfo vis;

        memset((char *)&vis,0,sizeof(vis));
        nome_schermo(Window->WScreen,pm->schermo,sizeof(pm->schermo));
        fill_out_visinfo(&vis,MainScreen);
        pm->fg=vis.vi_fg; pm->bg=vis.vi_bg;
        pm->shine=vis.vi_shine; pm->shadow=vis.vi_shadow;
        pm->penne=1;
    }
    if (consegna(pm) || (avvia_player() && consegna(pm))) return(1);
    FreeVec(pm);
    return(0);
}

/* DOpus sta per chiudere il suo schermo: il player porta via la finestra.
   1 = il player c'e' (dargli un attimo prima di CloseScreen). */
int play_lascia(struct Screen *scr)
{
    struct PlayMsg *pm;

    if (!scr || !(pm=nuovo_msg(PLAY_LASCIA))) return(0);
    nome_schermo(scr,pm->schermo,sizeof(pm->schermo));
    if (pm->schermo[0] && consegna(pm)) return(1);
    FreeVec(pm);
    return(0);
}
