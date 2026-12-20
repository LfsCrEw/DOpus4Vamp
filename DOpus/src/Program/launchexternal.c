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
#include "view.h"
#include <dos/dostags.h>
#include "trace.h"        /* PORT: traccia unica, spenta di default */

/* PORT 1.1.2 (20/12/26): mentre un modulo e' aperto DOpus aspetta che si
   chiuda. Se un clic su DOpus ne portava la finestra davanti (ClickToFront),
   quella del modulo restava coperta e DOpus sembrava morto: "le .info non si
   aprono". Ora, se l'utente attiva DOpus, la finestra del modulo torna davanti. */
ULONG bit_finestra(void)
{
    return((Window && Window->UserPort)?1L<<Window->UserPort->mp_SigBit:0);
}

/* PROC = sm_Process del modulo. Si confronta soltanto, non si legge. Da
   chiamare solo dal processo principale: la finestra e il segnale sono suoi. */
void modulo_davanti(struct MsgPort *proc)
{
    struct Window *w;
    struct Task *task;
    ULONG chiave;

    if (!proc || !Window || !(Window->Flags&WFLG_WINDOWACTIVE)) return;
    task=(struct Task *)((char *)proc-sizeof(struct Task));
    Forbid();      /* il modulo non puo' chiudere la finestra qui in mezzo */
    chiave=LockIBase(0);
    for (w=Window->WScreen->FirstWindow;w;w=w->NextWindow)
        if (w!=Window && w->UserPort && w->UserPort->mp_SigTask==(void *)task) break;
    UnlockIBase(chiave);
    if (w) {
        WindowToFront(w);
        ActivateWindow(w);
    }
    Permit();
}

/* Wait() su BITS e sulla finestra di DOpus. I messaggi restano in coda. */
static ULONG aspetta_modulo(struct dopus_func_start *func,ULONG bits)
{
    ULONG fin=bit_finestra(),segn;

    segn=Wait(bits|fin);
    if (segn&fin) modulo_davanti(func->startup.wbstartup.sm_Process);
    return(segn);
}

/* a modulo chiuso: il segnale consumato sopra si rialza, i messaggi
   arrivati nel frattempo li legge il ciclo principale */
void fine_modulo(void)
{
    ULONG fin=bit_finestra();

    if (fin) SetSignal(fin,fin);
}

/* Il modulo Disk lo lancia un processo a parte (launch_diskop) e DOpus lo
   aspetta in arbiter_command(): qui chi e', mentre e' aperto. */
struct MsgPort *volatile modulo_disco=NULL;

start_external(func)
struct dopus_func_start *func;
{
    int arg;
    char path[256],*ptr;

    func->key=NULL;
    func->status=0;
    func->resseg=NULL;

    if (!(func->replyport=LCreatePort(NULL,0))) return(0);
    if (!(func->startup.wbstartup.sm_ArgList=LAllocRemember(&func->key,
        sizeof(struct WBArg)*(func->argcount+1),MEMF_CLEAR|MEMF_PUBLIC)))
        return(0);

    func->startup.wbstartup.sm_Message.mn_Node.ln_Type=NT_MESSAGE;
    func->startup.wbstartup.sm_Message.mn_ReplyPort=func->replyport;
    func->startup.wbstartup.sm_Message.mn_Length=(UWORD)sizeof(struct DOpusStartup);

    func->startup.wbstartup.sm_NumArgs=func->argcount;
    for (arg=0;arg<func->argcount;arg++)
        func->startup.wbstartup.sm_ArgList[arg].wa_Name=func->args[arg];

    strcpy(path,func->segname);
    if (ptr=BaseName(path)) *ptr=0;
D(bug("start_external: Lock(%s)\n",path));
    if (!(func->startup.wbstartup.sm_ArgList[0].wa_Lock=Lock(path,ACCESS_READ)))
        return(0);

    func->startup.retcode=0;

    func->status=FS_CURDIR;
    func->olddir=CurrentDir(func->startup.wbstartup.sm_ArgList[0].wa_Lock);

    if (!func->segment) {
        if (func->flags&FF_EXECFREESEG) {
            /* nessuna ricerca fra i segmenti gia' in memoria: serve un
               segmento NUOVO (e sara' exec a liberarlo) */
            if (!(func->segment=(BPTR)LoadSeg(func->segname))) return(0);
        }
        else {
//        if (system_version2) {
            Forbid();
            if (func->resseg=FindSegment(func->segname,NULL,0)) {
                func->resseg->seg_UC++;
                func->segment=func->resseg->seg_Seg;
            }
            Permit();
//        }
            if (!func->segment &&
                !(func->segment=(BPTR)LoadSeg(func->segname)))
                return(0);
        }
    }

    func->status=FS_SEGMENT;

    func->startup.wbstartup.sm_Segment=func->segment;
D(bug("start_external: CreateProc(%s from %lx)\n",func->procname,func->startup.wbstartup.sm_Segment%));
//    if (!(func->startup.wbstartup.sm_Process=CreateProc(func->procname,
//        main_proc->pr_Task.tc_Node.ln_Pri,func->startup.wbstartup.sm_Segment,func->stack)))
// JRZ: begin
    /* PORT 1.1.1 (30/11/26): era "&CreateNewProcTags(...)->pr_MsgPort": se
       CreateNewProc falliva (NULL) il risultato valeva $5C, mai zero, e il
       messaggio di avvio partiva verso un indirizzo a caso */
    {
    struct Process *lx_proc;
    if (!(lx_proc=CreateNewProcTags(NP_Name,        (Tag)func->procname,
                                                                NP_Priority,    main_proc->pr_Task.tc_Node.ln_Pri,
                                                                NP_Seglist,     func->startup.wbstartup.sm_Segment,
                                                                NP_StackSize,   func->stack,
                                                                NP_FreeSeglist,
                                                                    (func->flags&FF_EXECFREESEG)?TRUE:FALSE,
                                                                NP_CloseInput,  FALSE,
                                                                NP_CloseOutput, FALSE,
                                                                TAG_END)))
// JRZ: end
     return(0);
    func->startup.wbstartup.sm_Process=&lx_proc->pr_MsgPort;
    }

    func->startup.wbstartup.sm_ToolWindow=NULL;
    PutMsg(func->startup.wbstartup.sm_Process,(struct Message *)&func->startup);

    /* il segmento ora e' di exec: non va scaricato (e non va riusato) */
    if (func->flags&FF_EXECFREESEG) func->segment=0;

    func->status=FS_LAUNCHED;
    return(1);
}

close_external(func,wait)
struct dopus_func_start *func;
int wait;
{
    if (func->status>=FS_LAUNCHED && wait) {
        WaitPort(func->replyport);
        GetMsg(func->replyport);
    }
    if (func->status>=FS_SEGMENT) {
        Forbid();
        if (func->resseg) {
            func->resseg->seg_UC--;
            func->segment=0;
        }
        /* PORT: era `!func->flags&FF_SAVESEG`, che per precedenza degli
           operatori vale sempre 0: questo ramo non e' mai stato eseguito e
           i segmenti dei moduli restavano in memoria per sempre. */
        else if (!(func->flags&FF_SAVESEG) && func->segment) {
            UnLoadSeg(func->segment);
            func->segment=0;
        }
        Permit();
    }
    if (func->status>=FS_CURDIR) {
        CurrentDir(func->olddir);
        UnLock(func->startup.wbstartup.sm_ArgList[0].wa_Lock);
    }
    if (func->replyport) LDeletePort(func->replyport);
    LFreeRemember(&func->key);
    return(func->startup.retcode);
}

void doconfig()
{
    char buf[100],buf1[20],replyname[50],portname[50],funcpath[80];
    int old_bufcount,a;
    struct MsgPort *conport,*cmdport;
    struct dopusconfigmsg *repmsg;
    struct configconfig cfg,*rcfg;
    struct ConfigStuff cstuff;
    struct dopus_func_start config_func;
    char *func_args[2];
    char *old_name;
    char old_language[30];

    if (!(checkwindowquit())) return;

    lsprintf(replyname,"dopus4_config_reply%ld",system_dopus_runcount);
    if (!(conport=LCreatePort(replyname,20))) return;

    lsprintf(buf,"%ld",system_dopus_runcount);
    lsprintf(buf1,"dopus4_config%ld",system_dopus_runcount);

    strcpy(funcpath,"ConfigOpus");

    if (!configopus_segment) {
        dostatustext(globstring[STR_LOADING_CONFIG]);
        FindSystemFile("ConfigOpus",funcpath,80,SYSFILE_MODULE);
    }

    func_args[0]=funcpath;
    func_args[1]=buf;

    config_func.segment=configopus_segment;
    config_func.procname="ConfigOpus";

    config_func.segname=funcpath;
    config_func.argcount=2;
    config_func.args=func_args;
    /* PORT: 8000 era il valore del 1992 per il crt0 SAS/C. Il crt0 newlib
       di questo port consuma piu' stack per frame, e ConfigOpus ha catene
       profonde (disegno pagina, makeundo, liste): con 8000 lo stack finiva
       e il ritorno di una funzione trovava il frame corrotto (guru
       8000 0006 / blocco subito dopo il disegno della pagina). */
    config_func.stack=48000;
    /* PORT (12/11/26): caricamento FRESCO a ogni avvio (exec libera il
       segmento a fine processo). Riusare il segmento di un'esecuzione
       precedente (FF_SAVESEG / FindSegment) con il crt0 di questo port porta
       dentro dati e BSS sporchi (per esempio basi di librerie gia' chiuse):
       e' il difetto visto dal vivo con il Vampire Center il 9/11. Il bit
       LOAD_* di ConfigOpus non ha piu' effetto. */
    config_func.segment=0;
    config_func.flags=FF_EXECFREESEG;

    if (!(start_external(&config_func))) {
        close_external(&config_func,0);
        dostatustext(globstring[STR_CONFIG_NOT_FOUND]);
        LDeletePort(conport);
        return;
    }

    dostatustext(globstring[STR_WAITING_FOR_PORT]);
    lsprintf(portname,"dopus4_config_port%ld",system_dopus_runcount);
//    cmdport=NULL;

    for (a=0;a<100;a++) {
        Forbid();
        cmdport=FindPort(portname);
        Permit();
        if (cmdport) break;
        Delay(5);
    }

    if (!cmdport) {
        close_external(&config_func,0);
        dostatustext(globstring[STR_CONFIG_NOT_FOUND]);
        LDeletePort(conport);
        return;
    }

    status_configuring=-1;
    shutthingsdown(10);
    old_bufcount=config->bufcount;
    strcpy(old_language,config->language);
    dotaskmsg(hotkeymsg_port,HOTKEY_KILLHOTKEYS,0,0,NULL,0);

    endnotifies();

    Forbid();
    old_name=arexx_port->mp_Node.ln_Name;
    arexx_port->mp_Node.ln_Name="foo";
    Permit();

    FOREVER {
        while (repmsg=(struct dopusconfigmsg *)GetMsg(conport)) {
            switch (repmsg->command) {
                case CONFIG_ALL_DONE:
                    ReplyMsg((struct Message *)repmsg);
                    goto configdone;
                case CONFIG_GET_CONFIG:
                    cfg.config=config;
                    cfg.firsttype=dopus_firsttype;
                    cfg.typekey=filetype_key;
                    cfg.firstbank=dopus_firstgadbank;
                    cfg.changed=config_changed;
                    cfg.firsthotkey=dopus_firsthotkey;
                    strcpy(cfg.configname,str_config_basename);
                    repmsg->buffer=(char *)&cfg;
                    break;
                case CONFIG_HERES_CONFIG:
                    rcfg=(struct configconfig *)repmsg->buffer;
                    dopus_firsttype=rcfg->firsttype;
                    dopus_firstgadbank=rcfg->firstbank;
                    dopus_firsthotkey=rcfg->firsthotkey;
                    filetype_key=rcfg->typekey;
                    config_changed=rcfg->changed;
                    StrCombine(str_config_file,rcfg->configname,".CFG",256);
                    strcpy(str_config_basename,rcfg->configname);
                    Window=rcfg->Window; MainScreen=rcfg->Screen;
                    status_configuring=1;
                    break;
                case CONFIG_NEW_HOTKEY:
                    dotaskmsg(hotkeymsg_port,HOTKEY_HOTKEYCHANGE,0,0,NULL,0);
                    break;
            }
            ReplyMsg((struct Message *)repmsg);
        }

        Wait(1<<conport->mp_SigBit);
    }

configdone:
    /* PORT (12/11/26): segmento gia' di exec (FF_EXECFREESEG), vedi sopra */
    close_external(&config_func,1);
    configopus_segment=config_func.segment;

    status_configuring=-1;
    Window=NULL; MainScreen=NULL;
    dopus_curgadbank=dopus_firstgadbank;
    data_gadgetrow_offset=data_drive_offset=0;
    dotaskmsg(hotkeymsg_port,HOTKEY_HOTKEYCHANGE,0,0,NULL,0);
    dotaskmsg(hotkeymsg_port,HOTKEY_NEWHOTKEYS,0,0,NULL,0);
    if (config->bufcount!=old_bufcount) {
        allocdirbuffers(config->bufcount);
        for (a=0;a<2;a++) strcpy(str_pathbuffer[a],dopus_curwin[a]->directory);
    }
    if (strcmp(old_language,config->language)) read_data_files(0);

    for (a=0;a<3;a++) {
        if (!(config->loadexternal&(1<<a)) && external_mod_segment[a]) {
            UnLoadSeg(external_mod_segment[a]);
            external_mod_segment[a]=0;
        }
    }

    fixcstuff(&cstuff);
    CheckConfig(&cstuff);
    SetUp(2);

    LDeletePort(conport);

    Forbid();
    arexx_port->mp_Node.ln_Name=old_name;
    Permit();

    rexx_command(config->configreturnscript,NULL);

    startnotifies();
    status_configuring=0;
}

static char *external_modules[5]={
    "DOpus_Disk",
    "DOpus_Print",
    "DOpus_Icon",
    "DOpus_Vamp",      /* PORT: Vampire Center */
    "DOpus_AgenteIA"}; /* PORT: modulo AgenteIA */

struct DiskData {
    int function;
    char funcpath[80];
    char *args[16];
    int argcount;
    int background;
};

/* Traccia su DISCO del percorso di lancio dei moduli esterni.
   Si blocca prima che il figlio scriva la sua, quindi serve qui, nel padre.
   Scrittura con Open/Write/Close: gia' scaricata a ogni riga. */
void lxtrace(char *msg)
{
    TraceLine(msg);
}

/* il file e' unico (T:dopus.trace): l'azzeramento lo fa TraceInit */
void lxtrace_reset(void)
{
}

/* variante con valore esadecimale: per sapere *quale* puntatore e' in gioco */
void lxtracehex(char *label, ULONG v)
{
    TraceHex(label, (unsigned long)v);
}

/* da main15.c: segna che il comando e' stato smistato dal menu */
void dopus_trace_func(int function)
{
    char tb[60];

    sprintf(tb, "menu: diskop function %ld", (long)function);
    lxtrace(tb);
}

void dopus_diskop(function,rexx,bg)
int function,rexx,bg;
{
    struct ArbiterLaunch launch;
    struct DiskData *disk_data;
    struct DOpusRemember *memkey=NULL;
    int a,fail=1;

    diagmark("6 OP ENTRATO");                 /* PORT: traccia */
    lxtrace("op: entrato in dopus_diskop");
    lxtracehex("op: function", (ULONG)function);
    lxtracehex("op: rexx", (ULONG)rexx);
    lxtracehex("op: bg", (ULONG)bg);

    if ((disk_data=LAllocRemember(&memkey,sizeof(struct DiskData),MEMF_CLEAR))) {
        lxtrace("op: memoria ok");
        diagmark("7 OP ALLOC");                 /* PORT: traccia */
        dostatustext(globstring[STR_STARTING_DISK_MODULE]);
        lxtrace("op: status test scritto");

        disk_data->function=function;
        disk_data->background=bg;

        strcpy(disk_data->funcpath,external_modules[SEG_DISK]);
        if (external_mod_segment[SEG_DISK] ||
           (FindSystemFile(external_modules[SEG_DISK],disk_data->funcpath,80,SYSFILE_MODULE)))
        {
D(bug("dopus_diskop: funcpath = %s\n",disk_data->funcpath));
            disk_data->args[0]=disk_data->funcpath;
            diagmark("8 OP PATH");             /* PORT: traccia */
            lxtracehex("op: modseg", (ULONG)external_mod_segment[SEG_DISK]);
            lxtracehex("op: funcpath", (ULONG)disk_data->funcpath);
            lxtrace(disk_data->funcpath);

            switch (function) {
                case FUNC_FORMAT:
                case FUNC_BGFORMAT:
                    disk_data->args[1]="f";
                    break;
                case FUNC_DISKCOPY:
                case FUNC_BGDISKCOPY:
                    disk_data->args[1]="d";
                    break;
                case FUNC_INSTALL:
                case FUNC_BGINSTALL:
                    disk_data->args[1]="i";
                    break;
                default:
                    return;
            }

            disk_data->argcount=3;

            if (rexx) {
                if ((disk_data->argcount+=rexx_argcount)>16) disk_data->argcount=16;
                for (a=3;a<disk_data->argcount;a++) {
                    if (disk_data->args[a]=LAllocRemember(&memkey,strlen(rexx_args[a-3])+1,0))
                        strcpy(disk_data->args[a],rexx_args[a-3]);
                }
            }

            for (a=disk_data->argcount;a<16;a++) disk_data->args[a]="";

            launch.launch_code=(void *)launch_diskop;
            launch.launch_name="dopus_disk_launch";
            launch.launch_memory=memkey;
            launch.data=(APTR)disk_data;

            if (!bg) data_window_refresh=0;

            diagmark("9 OP ARBITER");          /* PORT: traccia */
            lxtrace("op: prima di arbiter_command");
            arbiter_command(ARBITER_LAUNCH,(APTR)&launch,(bg)?0:ARB_WAIT);
            lxtrace("op: dopo arbiter_command");
            diagmark("A OP ARB FINE");          /* PORT: traccia */

            if (!bg) {
                for (a=0;a<2;a++) {
                    if (data_window_refresh&(1<<a)) {
                        strcpy(str_pathbuffer[a],dopus_curwin[a]->realdevice);
                        startgetdir(a,1);
                    }
                }
            }

            okay();
            fail=0;
        }
    }
    if (fail) dostatustext(globstring[STR_UNABLE_TO_LOAD_MODULE]);
}

void __saveds launch_diskop()
{
    struct Process *my_process;
    struct ArbiterMessage *my_startup_message;
    struct DiskData *disk_data;
    struct MsgPort *control_port;
    struct dopus_func_start disk_func;
    struct DOpusMessage *dopusmsg;
    struct Screen *screen;
    char portname[22],portbuf[22];
    int retcode=-1;

    /* NIENTE I/O su disco in questo processo: l'arbiter scrive lo stesso
       file nello stesso istante, e due task che aprono/scrivono lo stesso
       file insieme sono un sospetto forte. Qui solo marcatori nel titolo. */
    diagvis("B CHILD ENTRATO");               /* PORT: traccia (solo titolo) */

    my_process=(struct Process *)FindTask(NULL);
    diagvis("B1 FIND TASK");
    my_process->pr_WindowPtr=(APTR)-1;
    WaitPort(&my_process->pr_MsgPort);
    diagvis("B2 MSG ARRIVATO");
    my_startup_message=(struct ArbiterMessage *)GetMsg(&my_process->pr_MsgPort);
    if (!my_startup_message) diagvis("B3 NULL MSG");
    diagvis("B3 GETMSG");

    disk_data=(struct DiskData *)(my_startup_message->data);
    diagvis("B4 DISKDATA");

    if (control_port=CreateUniquePort("DOPUS_DISK",portbuf,NULL)) {
        diagvis("C CHILD PORTA");
        disk_func.segment=external_mod_segment[SEG_DISK];
        disk_func.procname=external_modules[SEG_DISK];
        disk_func.segname=disk_data->funcpath;

        StrCombine(portname,"&",portbuf,20);
        disk_data->args[2]=portname;

        disk_func.argcount=disk_data->argcount;
        disk_func.args=disk_data->args;
        /* PORT (12/11/26): era 5000 (valore SAS/C). Il crt0 newlib/libnix di
           questo port usa molto piu' stack (vedi ConfigOpus, portato a 48000) e
           i moduli non dichiarano __stack: 32000 come margine sicuro. */
        disk_func.stack=32000;
        /* PORT (12/11/26): caricamento FRESCO a ogni avvio (exec libera il
           segmento a fine processo). Riusare il segmento di un'esecuzione
           precedente (FF_SAVESEG / FindSegment) con il crt0 di questo port porta
           dentro dati e BSS sporchi (per esempio basi di librerie gia' chiuse):
           e' il difetto visto dal vivo con il Vampire Center il 9/11. Il bit
           LOAD_* di ConfigOpus non ha piu' effetto. */
        disk_func.segment=0;
        disk_func.flags=FF_EXECFREESEG;

        if (start_external(&disk_func)) {
            struct DOpusRemember *memory=NULL;
//            int newscreen=0;

            if (!disk_data->background) modulo_disco=disk_func.startup.wbstartup.sm_Process;
            screen=NULL;
/*
            if (disk_data->background && MainScreen &&
                (screen=open_subprocess_screen(globstring[STR_DISK_OP_TITLE],
                    scr_font[FONT_REQUEST],&memory,NULL))) newscreen=1;
*/
            FOREVER {
                if (GetMsg(disk_func.replyport)) break;
                while (dopusmsg=(struct DOpusMessage *)GetMsg(control_port)) {
                    switch (dopusmsg->command) {
                        case DOPUSMSG_GETVIS:
                            fill_out_visinfo((struct VisInfo *)dopusmsg->data,screen);
                            break;
                        case DOPUSMSG_UPDATEDRIVE:
                            if (!disk_data->background) {
                                BPTR lock,testlock;
                                int win,ret;
                                char *drive;

                                drive=(char *)dopusmsg->data;
                                if (drive && drive[0]) {
                                    if (lock=Lock(drive,ACCESS_READ)) {
                                        for (win=0;win<2;win++) {
                                            if (dopus_curwin[win]->realdevice[0] &&
                                                (testlock=Lock(dopus_curwin[win]->realdevice,ACCESS_READ))) {
                                                ret=CompareLock(lock,testlock);
                                                if (ret!=LOCK_DIFFERENT) data_window_refresh|=1<<win;
                                                UnLock(testlock);
                                            }
                                        }
                                        UnLock(lock);
                                    }
                                }
                            }
                            break;
                    }
                    ReplyMsg((struct Message *)dopusmsg);
                }
                Wait(1<<disk_func.replyport->mp_SigBit|1<<control_port->mp_SigBit);
            }
            if (!disk_data->background) modulo_disco=NULL;
//            if (newscreen) CloseScreen(screen);
            LFreeRemember(&memory);
        }

        close_external(&disk_func,0);
        external_mod_segment[SEG_DISK]=disk_func.segment;
        LDeletePort(control_port);
        retcode=0;
    }

    my_startup_message->command=retcode;
    Forbid();
    ReplyMsg((struct Message *)my_startup_message);
    return;
}

void dopus_print(rexx,arglist,printdir,port,vdata)
int rexx;
struct DOpusArgsList *arglist;
int printdir;
char *port;
struct ViewData *vdata;
{
    char *args[16],portname[21],arglistbuf[20],funcpath[80];
    struct dopus_func_start print_func;
    int a,argcount,waitbits,abase=3;

    if (!vdata) dostatustext(globstring[STR_STARTING_PRINT_MODULE]);

    print_func.segment=external_mod_segment[SEG_PRINT];
    print_func.procname=external_modules[SEG_PRINT];

    strcpy(funcpath,external_modules[SEG_PRINT]);

    if (!print_func.segment)
      FindSystemFile(external_modules[SEG_PRINT],funcpath,80,SYSFILE_MODULE);

    print_func.segname=funcpath;

    args[0]=print_func.segname;

    StrCombine(portname,"&",port,20);
    args[1]=portname;

    if (printdir) {
        int win;

        if (!rexx || rexx_argcount<1 ||
            (win=atoi(rexx_args[0]))<0 || win>1) win=data_active_window;
        lsprintf(arglistbuf,"@%ld",win);
        abase=2;
        --rexx_argcount;
    }
    else lsprintf(arglistbuf,"!%ld",arglist);

    args[2]=arglistbuf;
    argcount=3;

    if (rexx && rexx_argcount>0) {
        if ((argcount+=rexx_argcount)>16) argcount=16;
        for (a=3;a<argcount;a++) args[a]=rexx_args[a-abase];
    }

    for (a=argcount;a<16;a++) args[a]="";

    print_func.argcount=argcount;
    print_func.args=args;
    /* PORT (12/11/26): era 5000 (valore SAS/C). Il crt0 newlib/libnix di
       questo port usa molto piu' stack (vedi ConfigOpus, portato a 48000) e
       i moduli non dichiarano __stack: 32000 come margine sicuro. */
    print_func.stack=32000;
    /* PORT (12/11/26): caricamento FRESCO a ogni avvio (exec libera il
       segmento a fine processo). Riusare il segmento di un'esecuzione
       precedente (FF_SAVESEG / FindSegment) con il crt0 di questo port porta
       dentro dati e BSS sporchi (per esempio basi di librerie gia' chiuse):
       e' il difetto visto dal vivo con il Vampire Center il 9/11. Il bit
       LOAD_* di ConfigOpus non ha piu' effetto. */
    print_func.segment=0;
    print_func.flags=FF_EXECFREESEG;

    if (!(start_external(&print_func))) {
        close_external(&print_func,0);
        if (!vdata) dostatustext(globstring[STR_UNABLE_TO_LOAD_MODULE]);
        return;
    }

    waitbits=1<<print_func.replyport->mp_SigBit;
    if (vdata) waitbits|=1<<vdata->view_port->mp_SigBit;
    else waitbits|=rexx_signalbit;

    /* PORT (11/11/26): tracce per il difetto "dopo la stampa il dialogo resta
       bloccato". Il modulo chiede a DOpus i file da stampare uno alla volta
       (dopus_message -> PutMsg sul port + WAIT della risposta): qui si vede se
       la richiesta arriva e se qualcuno la serve. */
    dtrace("print: modulo avviato, attendo\n");

    FOREVER {
        ULONG sigws;

        /* dal visore (vdata) questo e' un altro processo: Wait normale */
        sigws=(vdata)?Wait(waitbits):aspetta_modulo(&print_func,waitbits);
        if (!vdata && (sigws&rexx_signalbit))
            dtrace("print: richiesta dal modulo sulla porta\n");
        /* PORT (12/11/26): niente "continue" dopo rexx_dispatch. Se il segnale
           ARexx e quello della porta di risposta arrivavano nello stesso Wait
           (il modulo manda l'ultimo messaggio ed esce), il continue saltava
           GetMsg(replyport): il segnale era gia' consumato e il Wait dopo
           restava fermo per sempre. Ora si cade sempre nel controllo qui sotto. */
        if ((sigws&rexx_signalbit) && !vdata) {
            rexx_dispatch(0);
        }
        if (vdata) {
            struct DOpusMessage *dmsg;
            struct DOpusArgsList *arg;

            while (dmsg=(struct DOpusMessage *)GetMsg(vdata->view_port)) {
                switch (dmsg->command) {
                    case DOPUSMSG_GETVIS:
                        CopyMem((char *)&vdata->view_vis_info,(char *)dmsg->data,
                            sizeof(struct VisInfo));
                        break;
                    case DOPUSMSG_GETNEXTFILE:
                        arg=(struct DOpusArgsList *)dmsg->data;
                        if (arg->single_file) {
                            strcpy(arg->file_data,arg->single_file);
                            arg->single_file=NULL;
                        }
                        else arg->file_data[0]=0;
                        break;
                }
                ReplyMsg((struct Message *)dmsg);
            }
        }
        if (GetMsg(print_func.replyport)) break;
    }

    if (!vdata) fine_modulo();
    dtrace("print: modulo uscito\n");
    close_external(&print_func,0);
    external_mod_segment[SEG_PRINT]=print_func.segment;

    if (!vdata) okay();
}

dopus_iconinfo(filename)
char *filename;
{
    char *args[3],portname[14],funcpath[80];
    struct dopus_func_start icon_func;
    int a;

    icon_func.segment=external_mod_segment[SEG_ICON];
    icon_func.procname=external_modules[SEG_ICON];

    strcpy(funcpath,external_modules[SEG_ICON]);

    if (!icon_func.segment)
        FindSystemFile(external_modules[SEG_ICON],funcpath,80,SYSFILE_MODULE);

    icon_func.segname=funcpath;

    StrCombine(portname,"&",str_arexx_portname,13);

    args[0]=icon_func.segname;
    args[1]=portname;
    args[2]=filename;

    icon_func.argcount=3;
    icon_func.args=args;
    /* PORT (12/11/26): era 5000 (valore SAS/C). Il crt0 newlib/libnix di
       questo port usa molto piu' stack (vedi ConfigOpus, portato a 48000) e
       i moduli non dichiarano __stack: 32000 come margine sicuro. */
    icon_func.stack=32000;
    /* PORT (12/11/26): caricamento FRESCO a ogni avvio (exec libera il
       segmento a fine processo). Riusare il segmento di un'esecuzione
       precedente (FF_SAVESEG / FindSegment) con il crt0 di questo port porta
       dentro dati e BSS sporchi (per esempio basi di librerie gia' chiuse):
       e' il difetto visto dal vivo con il Vampire Center il 9/11. Il bit
       LOAD_* di ConfigOpus non ha piu' effetto. */
    icon_func.segment=0;
    icon_func.flags=FF_EXECFREESEG;

    if (!(start_external(&icon_func))) {
        close_external(&icon_func,0);
        dostatustext(globstring[STR_UNABLE_TO_LOAD_MODULE]);
        return(-4);
    }

    /* PORT (12/11/26): prima GetMsg, poi Wait (lo schema di diskop). Con il
       vecchio "Wait -> rexx -> continue" un segnale della porta di risposta
       arrivato insieme a quello ARexx andava perso e DOpus restava bloccato. */
    FOREVER {
        if (GetMsg(icon_func.replyport)) break;
        if (aspetta_modulo(&icon_func,1<<icon_func.replyport->mp_SigBit|rexx_signalbit)&rexx_signalbit)
            rexx_dispatch(0);
    }

    fine_modulo();
    a=close_external(&icon_func,0);
    external_mod_segment[SEG_ICON]=icon_func.segment;
    return(a);
}

/* PORT: apre il Vampire Center (DOpus_Vamp).

   E' un programma MUI completo, non un requester dentro DOpus: si lancia
   ASINCRONO con SystemTags e si torna subito, altrimenti DOpus resterebbe
   fermo finche' la finestra del centro e' aperta (come succede per i moduli
   Disk/Print/Icon, che pero' sono finestre brevi).
   Nessun argomento: il centro si apre sul suo schermo e legge tutto da se'.

   Il percorso si cerca SEMPRE (anche quando il segmento e' gia' in memoria per
   il precaricamento): start_external usa il nome per il Lock della directory
   corrente del figlio, e con un nome nudo resterebbe la directory di lancio.
   Il segmento precaricato si usa lo stesso: FindSystemFile non carica nulla. */
void dopus_vampire(void)
{
    struct dopus_func_start vamp_func;
    char *args[2],funcpath[256];

    dtrace("VAMP: entro\n");

    /* NIENTE SEGMENTO CONDIVISO fra due aperture.
       Un ESEGUIBILE non si puo' rilanciare dallo stesso seglist: la BSS e'
       una sola, e la seconda esecuzione trova variabili, buffer e strutture
       della prima (visto dal vivo il 9/11: la seconda apertura si piantava
       prima di main(), senza nemmeno una riga di traccia).
       Riferimento: DOpus 5 carica un programma a ogni lancio e non tiene mai
       vivo il segmento (Library/launcher.c). Qui il segmento lo carica e lo
       libera EXEC (FF_EXECFREESEG -> NP_FreeSeglist): nessun UnLoadSeg fatto
       a mano, quindi nessuna corsa con il figlio che sta ancora uscendo.
       La cache dei segmenti dell'originale del 1992 era sicura con il crt0
       SAS/C; con il crt0 newlib di questo port non lo e'. */
    vamp_func.segment=0;
    vamp_func.procname=external_modules[SEG_VAMP];

    if (!FindSystemFile(external_modules[SEG_VAMP],funcpath,256,SYSFILE_MODULE)) {
        dtrace("VAMP: modulo NON trovato\n");
        dostatustext(globstring[STR_UNABLE_TO_LOAD_MODULE]);
        return;
    }
    dtrace("VAMP: percorso ");
    dtrace(funcpath);
    dtrace("\n");
    dtracehex("VAMP: segmento",(ULONG)vamp_func.segment);
    dtracehex("VAMP: loadexternal",(ULONG)config->loadexternal);

    vamp_func.segname=funcpath;

    args[0]=funcpath;
    args[1]=NULL;

    vamp_func.argcount=1;
    vamp_func.args=args;
    vamp_func.stack=24000;
    vamp_func.flags=FF_EXECFREESEG;     /* LoadSeg nuovo, libera exec */

    if (!(start_external(&vamp_func))) {
        dtracehex("VAMP: start_external FALLITO, IoErr",(ULONG)IoErr());
        close_external(&vamp_func,0);
        dostatustext(globstring[STR_UNABLE_TO_LOAD_MODULE]);
        return;
    }
    dtrace("VAMP: avviato, attendo la fine\n");

    /* PORT (12/11/26): prima GetMsg, poi Wait (lo schema di diskop). Con il
       vecchio "Wait -> rexx -> continue" un segnale della porta di risposta
       arrivato insieme a quello ARexx andava perso e DOpus restava bloccato. */
    FOREVER {
        if (GetMsg(vamp_func.replyport)) break;
        if (aspetta_modulo(&vamp_func,1<<vamp_func.replyport->mp_SigBit|rexx_signalbit)&rexx_signalbit)
            rexx_dispatch(0);
    }

    fine_modulo();
    close_external(&vamp_func,0);   /* il segmento e' gia' di exec */
    dtrace("VAMP: chiuso\n");
}

void dopus_agent(void)
{
    struct dopus_func_start agent_func;
    char *args[2],funcpath[256];

    dtrace("AGENT: entro\n");

    /* NIENTE SEGMENTO CONDIVISO fra due aperture.
       Un ESEGUIBILE non si puo' rilanciare dallo stesso seglist: la BSS e'
       una sola, e la seconda esecuzione trova variabili, buffer e strutture
       della prima (visto dal vivo il 9/11: la seconda apertura si piantava
       prima di main(), senza nemmeno una riga di traccia).
       Riferimento: DOpus 5 carica un programma a ogni lancio e non tiene mai
       vivo il segmento (Library/launcher.c). Qui il segmento lo carica e lo
       libera EXEC (FF_EXECFREESEG -> NP_FreeSeglist): nessun UnLoadSeg fatto
       a mano, quindi nessuna corsa con il figlio che sta ancora uscendo.
       La cache dei segmenti dell'originale del 1992 era sicura con il crt0
       SAS/C; con il crt0 newlib di questo port non lo e'. */
    agent_func.segment=0;
    agent_func.procname=external_modules[SEG_AGENT];

    if (!FindSystemFile(external_modules[SEG_AGENT],funcpath,256,SYSFILE_MODULE)) {
        dtrace("AGENT: modulo NON trovato\n");
        dostatustext(globstring[STR_UNABLE_TO_LOAD_MODULE]);
        return;
    }
    dtrace("AGENT: percorso ");
    dtrace(funcpath);
    dtrace("\n");
    dtracehex("AGENT: segmento",(ULONG)agent_func.segment);
    dtracehex("AGENT: loadexternal",(ULONG)config->loadexternal);

    agent_func.segname=funcpath;

    args[0]=funcpath;
    args[1]=NULL;

    agent_func.argcount=1;
    agent_func.args=args;
    agent_func.stack=24000;
    agent_func.flags=FF_EXECFREESEG;     /* LoadSeg nuovo, libera exec */

    if (!(start_external(&agent_func))) {
        dtracehex("AGENT: start_external FALLITO, IoErr",(ULONG)IoErr());
        close_external(&agent_func,0);
        dostatustext(globstring[STR_UNABLE_TO_LOAD_MODULE]);
        return;
    }
    dtrace("AGENT: avviato, attendo la fine\n");

    /* PORT (12/11/26): prima GetMsg, poi Wait (lo schema di diskop). Con il
       vecchio "Wait -> rexx -> continue" un segnale della porta di risposta
       arrivato insieme a quello ARexx andava perso e DOpus restava bloccato. */
    FOREVER {
        if (GetMsg(agent_func.replyport)) break;
        if (aspetta_modulo(&agent_func,1<<agent_func.replyport->mp_SigBit|rexx_signalbit)&rexx_signalbit)
            rexx_dispatch(0);
    }

    fine_modulo();
    close_external(&agent_func,0);   /* il segmento e' gia' di exec */
    dtrace("AGENT: chiuso\n");
}

void setup_externals()
{
    int a;
    char funcbuf[256];
    APTR wsave;

    wsave=main_proc->pr_WindowPtr;
    main_proc->pr_WindowPtr=(APTR)-1;

    /* PORT (12/11/26): NIENTE precaricamento per nessun modulo: ogni
       avvio carica un segmento nuovo (FF_EXECFREESEG), perche' riusare un
       segmento gia' eseguito con il crt0 di questo port porta dentro dati e
       BSS sporchi. I bit LOAD_CONFIG/LOAD_DISK/LOAD_PRINT/LOAD_ICON restano
       nella configurazione ma non hanno effetto. */
    (void)funcbuf;
    configopus_segment=NULL;
    for (a=0;a<3;a++) external_mod_segment[a]=NULL;

    /* PORT: Vampire Center: NIENTE precaricamento.
       Un segmento tenuto da parte e poi riusato per una seconda esecuzione
       e' proprio quello che non si puo' fare con i programmi compilati qui
       (BSS unica, vedi dopus_vampire()). Si carica al momento, e lo libera
       exec alla fine del processo. LOAD_VAMP resta il bit "modulo
       abilitato" della pagina Moduli: decide se la voce compare nel menu. */
    external_mod_segment[SEG_VAMP]=NULL;

    main_proc->pr_WindowPtr=wsave;
}

void fill_out_visinfo(vis,scr)
struct VisInfo *vis;
struct Screen *scr;
{
    if (scr && (!Window || Window->WScreen!=scr)) {
        vis->vi_flags&=~VISF_WINDOW;
        vis->vi_screen=scr;

        vis->vi_fg=config->requestfg;
        vis->vi_bg=config->requestbg;
        vis->vi_shine=config->gadgettopcol;
        vis->vi_shadow=config->gadgetbotcol;
        vis->vi_stringcol[0]=config->stringfgcol;
        vis->vi_stringcol[1]=config->stringbgcol;
        vis->vi_activestringcol[0]=config->stringselfgcol;
        vis->vi_activestringcol[1]=config->stringselbgcol;
    }
    else {
        if (vis->vi_flags&VISF_WINDOW) vis->vi_screen=(struct Screen *)Window;
        else if (Window) vis->vi_screen=Window->WScreen;
        else vis->vi_screen=NULL;

        vis->vi_fg=screen_pens[config->requestfg].pen;
        vis->vi_bg=screen_pens[config->requestbg].pen;
        vis->vi_shine=screen_pens[config->gadgettopcol].pen;
        vis->vi_shadow=screen_pens[config->gadgetbotcol].pen;
        vis->vi_stringcol[0]=screen_pens[config->stringfgcol].pen;
        vis->vi_stringcol[1]=screen_pens[config->stringbgcol].pen;
        vis->vi_activestringcol[0]=screen_pens[config->stringselfgcol].pen;
        vis->vi_activestringcol[1]=screen_pens[config->stringselbgcol].pen;
    }

    if (vis->vi_flags&VISF_8POINTFONT) vis->vi_font=scr_font[FONT_GENERAL];
    else vis->vi_font=scr_font[FONT_REQUEST];

    if (config->generalscreenflags&SCR_GENERAL_REQDRAG)
        vis->vi_flags|=VISF_BORDERS;
    else vis->vi_flags&=~VISF_BORDERS;

    vis->vi_language=config->language;
}
