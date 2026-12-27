/*

Directory Opus 4
Original GPL release version 4.12
Copyright 1993-2000 Jonathan Potter

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

All users of Directory Opus 4 (including versions distributed
under the GPL) are entitled to upgrade to the latest version of
Directory Opus version 5 at a reduced price. Please see
http://www.gpsoft.com.au for more information.

The release of Directory Opus 4 under the GPL in NO WAY affects
the existing commercial status of Directory Opus 5.

*/

#include "dopus.h"
#include "trace.h"
#include <proto/inovamusic.h>
#include <proto/screennotify.h>
#include <clib/pm_protos.h>
#include <proto/sysinfo.h>
#include <proto/locale.h>

struct MsgPort *segnaposto_port=NULL;   /* PORT 1.1.2: vedi port/busporta.h */
int dopus_avviato=0;                    /* PORT 1.1.2: 1 = avvio finito (main.c) */

/* PORT: ricorda le ultime cartelle usate (ENV + ENVARC), cosi' all'avvio
   successivo si riparte da li' SE esistono ancora. Non si tocca il .CFG:
   la configurazione dell'utente resta com'e'. */
static char cartella_scritta[2][256];   /* l'ultimo valore messo su disco */

static char *cartella_di(int a)
{
    /* la cartella vera del pannello; il campo percorso come riserva. Vuota
       (lista dei buffer o dei dischi): resta valida quella di prima. */
    return (dopus_curwin[a] && dopus_curwin[a]->directory[0])?
        dopus_curwin[a]->directory:str_pathbuffer[a];
}

static void salva_ultime_cartelle(void)
{
    int a;

    for (a=0;a<2;a++) {
        char nome[16], percorso[40], *dir=cartella_di(a);
        BPTR f;

        if (!dir[0] || !strcmp(dir,cartella_scritta[a])) continue;
        LStrnCpy(cartella_scritta[a],dir,255);

        /* GVF_GLOBAL_ONLY: con 0 SetVar crea una variabile LOCALE del processo */
        lsprintf(nome,"DOpusLastDir%ld",(long)a);
        SetVar((STRPTR)nome,(STRPTR)dir,-1,GVF_GLOBAL_ONLY);       /* ENV:   */
        lsprintf(percorso,"ENVARC:%s",nome);                       /* ENVARC: */
        if ((f=Open((CONST_STRPTR)percorso,MODE_NEWFILE))) {
            Write(f,(APTR)dir,strlen(dir));
            Close(f);
        }
    }
}

/* PORT 1.1.2 (20/12/26): prima si salvava solo uscendo da DOpus: spegnendo o
   riavviando con DOpus aperto le ultime cartelle andavano perse. Il ciclo
   principale passa di qui ogni volta che DOpus e' fermo: 3 secondi dopo
   l'ultimo cambio, o appena si passa a un altro programma, si salvano. */
void cartelle_ricorda(void)
{
    static char vista[2][256];
    static ULONG da=0;
    struct DateStamp ds;
    ULONG ora;
    int a,diverse=0;

    if (!dopus_avviato || status_iconified || !Window) return;
    for (a=0;a<2;a++) {
        char *dir=cartella_di(a);

        if (!dir[0] || !strcmp(dir,cartella_scritta[a])) continue;
        diverse=1;
        if (strcmp(dir,vista[a])) { LStrnCpy(vista[a],dir,255); da=0; }
    }
    if (!diverse) return;
    DateStamp(&ds);
    ora=(ULONG)ds.ds_Minute*60+ds.ds_Tick/TICKS_PER_SECOND+1;   /* mai 0 */
    if (!da) da=ora;
    if (ora-da>=3 || !(Window->Flags&WFLG_WINDOWACTIVE)) {
        salva_ultime_cartelle();
        da=0;
    }
}

void quit()
{
    int a;

    dtrace("QUIT: inizio\n");   /* PORT 1.1: dove si ferma l'uscita */
    /* PORT 1.1.2: uscendo durante l'avvio ("gia' in memoria" -> Annulla) i
       pannelli non hanno ancora una cartella: non toccare quelle salvate */
    if (dopus_avviato) salva_ultime_cartelle();
    if (segnaposto_port) {
        RemPort(segnaposto_port);
        DeleteMsgPort(segnaposto_port);
        segnaposto_port=NULL;
    }

    { extern void appunti_ferma(void); appunti_ferma(); }   /* PORT 1.1: processo DOpus_appunti */
    dtrace("QUIT: orologio\n");   /* PORT 1.1: dove si ferma l'uscita */
    remclock();
    dtrace("QUIT: hotkey\n");   /* PORT 1.1: dove si ferma l'uscita */
    removehotkeys();
    dtrace("QUIT: notifiche\n");   /* PORT 1.1: dove si ferma l'uscita */
    endnotifies();

    if (keyboard_req) {
        CloseDevice((struct IORequest *)keyboard_req);
        LDeleteExtIO((struct IORequest *)keyboard_req);
    }
    if (input_req) {
        CloseDevice((struct IORequest *)input_req);
        LDeleteExtIO((struct IORequest *)input_req);
    }

    if (ScreenNotifyBase && snm_port) while (! RemWorkbenchClient(snm_handle)) Delay(10);
    if (snm_port) LDeletePort(snm_port);
    CloseLibrary(ScreenNotifyBase);

    dtrace("QUIT: porta rexx\n");   /* PORT 1.1: dove si ferma l'uscita */
    close_rexx_port();

    main_proc->pr_WindowPtr=windowptr_save;
    dtrace("QUIT: chiudo finestra\n");   /* PORT 1.1: dove si ferma l'uscita */
    closedisplay();

    tasti_esci();       /* PORT 1.1.5 */

    dtrace("QUIT: arbiter\n");   /* PORT 1.1: dove si ferma l'uscita */
    remove_arbiter();

    dtrace("QUIT: buffer cartelle\n");   /* PORT 1.1: dove si ferma l'uscita */
    allocdirbuffers(0);
D(bug("Freeing special dirs\n"));
    for (a=0;a<2;a++) {
        freedir(dopus_specialwin[a],-1);
        if ( completion[a].memory ) LFreeRemember(&completion[a].memory); // HUX
    }
    if (dir_memory_pool) LibDeletePool(dir_memory_pool);
    for (a=0;a<NUMFONTS;a++) freefont(a);
    freedynamiccfg();
    freehelp();
    LFreeRemember(&general_key);
    LFreeRemember(&border_key);
    LFreeRemember(&menu_key);
    FreeStringFile(&stringdata);

    dtrace("QUIT: moduli\n");   /* PORT 1.1: dove si ferma l'uscita */
    if (configopus_segment) UnLoadSeg(configopus_segment);
    /* PORT (12/11/26): tutta la tabella, non solo 0..2 */
    for (a=0;a<NUM_MOD_SEG;a++) {
        if (external_mod_segment[a]) UnLoadSeg(external_mod_segment[a]);
    }

        if ( user_appicon ) FreeDiskObject ( user_appicon ); // HUX

    if (nil_file_handle) Close(nil_file_handle);
    if (ramdisk_lock) UnLock(ramdisk_lock);
    if (func_reselection.reselection_list)
        FreeMem(func_reselection.reselection_list,func_reselection.reselection_size);
    if (count_port) LDeletePort(count_port);
    if (arexx_port) {
        /* PORT 1.1.5: chi ha appena scritto (DOpusCmd, DOpus_Tasti) aspetta una
           risposta: prima la porta spariva coi messaggi dentro */
        struct Message *m;

        Forbid();
        while ((m=GetMsg(arexx_port))) {
            if (m->mn_Node.ln_Type==NT_REPLYMSG) continue;
            if (RexxSysBase && IsRexxMsg((struct RexxMsg *)m))
                ((struct RexxMsg *)m)->rm_Result1=20;
            ReplyMsg(m);
        }
        LDeletePort(arexx_port);
        Permit();
    }
    if (general_port) LDeletePort(general_port);
    if (appmsg_port) LDeletePort(appmsg_port);

    dtrace("QUIT: librerie\n");   /* PORT 1.1: dove si ferma l'uscita */
    if (sortmenu) PM_FreePopupMenu(sortmenu);
    /*if (IconBase)*/ CloseLibrary(IconBase);
    /*if (DiskfontBase)*/ CloseLibrary(DiskfontBase);
//    /*if (PPBase)*/ CloseLibrary((struct Library *)PPBase);
    /*if (WorkbenchBase)*/ CloseLibrary(WorkbenchBase);
    /*if (CxBase)*/ CloseLibrary(CxBase);
    /*if (RexxSysBase)*/ CloseLibrary((struct Library *)RexxSysBase);
    /*if (UtilityBase)*/ CloseLibrary((struct Library *)UtilityBase);
    CloseLibrary(CyberGfxBase);
    CLOSE_PM_LIB;
    CloseLibrary((struct Library *)xfdMasterBase);
    CloseLibrary((struct Library *)xadMasterBase);
    if (sysinfo)
     {
      FreeSysInfo(sysinfo);
      sysinfo = NULL;
     }
    /* PORT (12/11/26): unica chiusura (vedi main.c), poi la base si azzera */
    if (SysInfoBase) { CloseLibrary(SysInfoBase); SysInfoBase = NULL; }
    if (AccountsBase) {
        if (user_info) FreeUserInfo(user_info);
        if (group_info) FreeGroupInfo(group_info);
        CloseLibrary(AccountsBase);
    }
    if (MUSICBase) {
        FlushModule();
        CloseLibrary(MUSICBase);
    }
    dtrace("QUIT: catalogo e locale\n");   /* PORT 1.1: dove si ferma l'uscita */
    { extern void vloc_chiudi(void); vloc_chiudi(); }  /* PORT: catalogo dopus4_vamp */
    CloseLibrary(LocaleBase);

    dtrace("QUIT: dopus4vamp.library\n");   /* PORT 1.1: dove si ferma l'uscita */
    /*if (DOpusBase)*/ CloseLibrary((struct Library *) DOpusBase);

    main_proc->pr_CIS=old_pr_cis;
    main_proc->pr_COS=old_pr_cos;
    main_proc->pr_ConsoleTask=old_pr_consoletask;

#ifdef __SASC_60
        __exit(0);
#else
        /* PORT (14/11/26): torna in port/pila.c, che rimette lo stack di
           partenza prima di uscire */
        { extern void dopus_esci(int); dopus_esci(0); }
#endif
}

void remclock()
{
    if (clockmsg_port) {
        dotaskmsg(clockmsg_port,TASK_QUIT,0,0,NULL,0);
        DeleteTask(clock_task); clock_task=NULL;
    }
}

void removehotkeys()
{
    if (hotkeymsg_port) {
        dotaskmsg(hotkeymsg_port,TASK_QUIT,0,0,NULL,0);
        DeleteTask(hotkey_task); hotkey_task=NULL;
    }
}

void freefont(num)
int num;
{
    if (scr_font[num]) CloseFont(scr_font[num]);
    scr_font[num]=NULL;
}

void freehelp()
{
    LFreeRemember(&help_key);
    dopus_firsthelp=NULL;
}

void freedynamiccfg()
{
    struct ConfigStuff cstuff;

    fixcstuff(&cstuff);
    FreeConfig(&cstuff);
    cstufffix(&cstuff);
}

checkwindowquit()
{
    struct Window *wind,*temp;
    int a;

    a=1;
    if (!MainScreen) return(1);
    wind=MainScreen->FirstWindow;
    while (wind) {
        if (wind!=Window) {
            a=0;
            break;
        }
        wind=wind->NextWindow;
    }
    if (a) return(1);
    busy();
    if (!(simplerequest(globstring[STR_ALIEN_WINDOWS],globstring[STR_CLOSE],
        str_cancelstring,NULL))) {
        unbusy();
        return(0);
    }
    wind=MainScreen->FirstWindow;
    while (wind) {
        temp=wind->NextWindow;
        if (wind!=Window) CloseWindow(wind);
        wind=temp;
    }
    unbusy();
    return(1);
}

void dotaskmsg(port,command,value,total,data,flag)
struct MsgPort *port;
int command,value,total;
char *data;
int flag;
{
    if (port) {
        struct dopustaskmsg taskmsg;

        taskmsg.msg.mn_Node.ln_Type=NT_MESSAGE;
        taskmsg.msg.mn_ReplyPort=general_port;
        taskmsg.msg.mn_Length=(UWORD)sizeof(struct dopustaskmsg);
        taskmsg.command=command;
        taskmsg.value=value;
        taskmsg.total=total;
        taskmsg.data=data;
        taskmsg.flag=flag;
        PutMsg(port,(struct Message *)&taskmsg);
        WaitPort(general_port);
/* cut by Jacek Rzeuski (31.03.2000) to avoid on-copy-exit crashes
        GetMsg(general_port);
*/
/* inserted by Jacek Rzeuski (31.03.2000) to avoid on-copy-exit crashes */
        while(GetMsg(general_port) != (struct Message *)&taskmsg);
/* end of */
    }
}

void closedisplay()
{
    struct Screen *sch;
    int a;

    if (status_iconified) cleanupiconify();
    else {
        if (MainScreen) ScreenToBack(MainScreen);
        freedragbuffers();
        Forbid();
        if (Window) {
            if (Window->MenuStrip) ClearMenuStrip(Window);
            if (WorkbenchBase && dopus_appwindow) {
                RemoveAppWindow(dopus_appwindow);
                dopus_appwindow=NULL;
            }
            free_colour_table();
            CloseWindow(Window);
            Window=NULL;
        }
        sch=MainScreen;
        MainScreen=NULL;
        Permit();
        /* PORT 1.1.2: la finestrella del player va sul Workbench */
        a=play_lascia(sch);
        if (tasti_nascondi()) a=1;      /* PORT 1.1.5: i pannelli si nascondono */
        if (a)
            for (a=0;a<25 && sch;a++) {
                if (CloseScreen(sch)) sch=NULL;
                else Delay(2);
            }
        /* PORT 1.1.2: CloseScreen() rifiuta se un altro programma ha ancora una
           finestra qui, e lo schermo restava orfano. Lo si mostra, cosi'
           l'utente la chiude, e si riprova per 30 secondi. */
        if (sch && !CloseScreen(sch)) {
            ScreenToFront(sch);
            DisplayBeep(sch);
            for (a=0;a<60;a++) {
                Delay(25);
                if (CloseScreen(sch)) break;
            }
        }
    }
}
