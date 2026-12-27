/* menuvamp.c - PORT 1.1.5 (26/12/26): chi ha gia' una sua configurazione non
 * vede mai il menu "Vampire Mods" (l'Installer, giustamente, non la tocca) e
 * non trova Vampire Center, AgenteIA, Undo... (segnalazione di Realstar).
 *
 * All'avvio DOpus guarda la configurazione: se le voci mancano e c'e' posto,
 * chiede UNA volta se aggiungerle. Si: le mette nella configurazione in
 * memoria (all'uscita DOpus chiede se salvarla, come per ogni modifica).
 * No: ENV:DOpusMenuVamp ricorda la risposta. */
#include "dopus.h"
#include "vloc.h"
#include <ctype.h>

#define MENU_COL      20            /* voci per menu */
#define MENU_VERS     "115"         /* con voci nuove si potra' richiedere */

static const char *nomi[]={"Vampire","AgenteIA","Undo","Enter archive","Button panel"},
    *funz[]={"*Vampire","*AgenteIA","*Undo","*EnterArchive","*ButtonPanel"};
#define QUANTE  5
#define PANNELLO 4                  /* indice di ButtonPanel */

static int ha(char *f,const char *cmd)
{
    char *p;

    return(f && (p=strstri(f,(char *)cmd))!=NULL && !isalnum((unsigned char)p[strlen(cmd)]));
}

/* CMD e' gia' in un menu o in un pulsante? *DOVE = colonna del menu o -1 */
static int cerca(const char *cmd,int *dove)
{
    struct dopusgadgetbanks *bank;
    int a;

    *dove=-1;
    for (a=0;a<MENUCOUNT;a++)
        if (ha(config->menu[a].function,cmd)) { *dove=a/MENU_COL; return(1); }
    for (bank=dopus_firstgadbank;bank;bank=bank->next)
        for (a=0;a<GADCOUNT;a++) if (ha(bank->gadgets[a].function,cmd)) return(1);
    return(0);
}

static int voce_vuota(int n)
{
    return((!config->menu[n].name || !config->menu[n].name[0]) &&
           (!config->menu[n].function || !config->menu[n].function[0]));
}

/* ultima voce occupata + 1 */
static int prima_libera(int col)
{
    int a;

    for (a=MENU_COL;a>0;a--) if (!voce_vuota(col*MENU_COL+a-1)) break;
    return(a);
}

void menuvamp_offri(void)
{
    struct ConfigStuff cstuff;
    char b[8];
    LONG n;
    int col,a,da,dal,pos,tutto,r;

    if (!Window || status_iconified || status_flags&(STATUS_IANSCRAP|STATUS_IANSCRAP2)) return;
    n=GetVar((CONST_STRPTR)"DOpusMenuVamp",(STRPTR)b,sizeof(b)-1,0);
    if (n>0) { b[n]=0; if (!strncmp(b,MENU_VERS,3)) return; }

    tutto=!cerca(funz[0],&col);
    if (!tutto && cerca(funz[PANNELLO],&a)) return;         /* c'e' tutto */
    dal=tutto?0:PANNELLO;
    if (tutto) {
        for (col=0;col<5;col++) if (!config->menutit[col][0] && !prima_libera(col)) break;
        if (col==5) return;                                  /* nessun menu libero */
        da=0;
    }
    else {
        if (col<0) return;                                   /* *Vampire e' un pulsante */
        da=prima_libera(col);
        if (da+QUANTE-dal>MENU_COL) return;
    }

    r=simplerequest((char *)S(tutto?VS_MV_TUTTO:VS_MV_PANNELLO),
        (char *)S(VS_MV_SI),(char *)S(VS_MV_NO),NULL);
    if (!r) {
        static const char *dove[2]={"ENV:DOpusMenuVamp","ENVARC:DOpusMenuVamp"};
        BPTR f;

        for (a=0;a<2;a++)
            if ((f=Open((CONST_STRPTR)dove[a],MODE_NEWFILE))) {
                Write(f,MENU_VERS,3);
                Close(f);
            }
        return;
    }
    fixcstuff(&cstuff);
    if (tutto) strcpy(config->menutit[col],"Vampire Mods");
    for (a=dal,pos=col*MENU_COL+da;a<QUANTE;a++) {
        int x;

        if (tutto && a && cerca(funz[a],&x)) continue;       /* gia' altrove */
        AssignMenu(&cstuff,pos,(char *)nomi[a],(char *)funz[a]);
        config->menu[pos].which=0; config->menu[pos].type=0;
        config->menu[pos].stack=4000;
        config->menu[pos].pri=config->menu[pos].delay=0;
        config->menu[pos].key=0xff; config->menu[pos].qual=0;
        config->menu[pos].fpen=1; config->menu[pos].bpen=2;
        for (x=0;x<MENUCOUNT;x++)                            /* stessi colori degli altri */
            if (x!=pos && !voce_vuota(x)) {
                config->menu[pos].fpen=config->menu[x].fpen;
                config->menu[pos].bpen=config->menu[x].bpen;
                break;
            }
        ++pos;
    }
    cstufffix(&cstuff);
    config_changed=1;
    layout_menus();
}
