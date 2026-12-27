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
#include "trace.h"        /* PORT: traccia unica, spenta di default */
#include "vloc.h"         /* PORT (13/11/26): testi del menu ordinamento */
#include "../port/busporta.h"
extern struct MsgPort *segnaposto_port;  /* main20.c */
extern int dopus_avviato;
struct Hook *appunti_hook_campi(void);   /* PORT 1.1: port/appunti.c */

static int resta_dietro = 0;   /* PORT (13/11/26): BEHINDWB / -B */
#include <proto/screennotify.h>
#include <proto/pm.h>
#include <proto/sysinfo.h>
#include <proto/locale.h>

#ifdef DEBUG
extern USHORT __chip uniconifydata[2][20];
extern USHORT __chip appicon_data[];
#endif

int CXBRK(void);
void chkabort(void);

int  CXBRK(void) { return(0); }  /* Disable Lattice CTRL/C handling */
void chkabort(void) { return; }

/* PORT (14/11/26): era main(). Ora main() sta in port/pila.c, che garantisce
   uno stack di 64 KB (il Detach di SAS/C non c'e' piu') e poi chiama questa. */
void dopus_main(argc,argv)
int argc;
char *argv[];
{
    int a,in,iconstart,sup,ck,nsee;
    struct WBStartup *WBmsg;
    struct WBArg *p;
//    struct DiskObject *dobj;
    char **toolarray,*s,*startdir=NULL,buf[256];   /* PORT 1.1.2: era 32, un percorso lungo si perdeva */
    static char startdir_buf[256];   /* PORT: serve un buffer che sopravviva al blocco */
//    BPTR lock;

#ifndef __SASC
    SysBase = *( (void **)4L );
#endif
    TraceInit("dopus");            /* PORT: legge ENV:DOpusTrace (default 0) */
    dtrace_reset();                /* PORT: traccia pulita a ogni avvio */
    lxtrace_reset();               /* PORT: idem (ora stesso file, vedi port/trace.c) */
    dtrace("== main\n");        /* PORT: traccia */

    /* Verify useable OS version */
    if (SysBase->LibNode.lib_Version>=40) system_version2=OSVER_40;
    else if (SysBase->LibNode.lib_Version==39) system_version2=OSVER_39;
//    else if (SysBase->LibNode.lib_Version==38) system_version2=OSVER_38;
//    else if (SysBase->LibNode.lib_Version==37) system_version2=OSVER_37;
//    else system_version2=OSVER_34;
    else
     {
      IntuitionBase=(struct IntuitionBase *) OpenLibrary("intuition.library",0);
      DisplayAlert(RECOVERY_ALERT,"\0\0\xf              You need Kickstart 3.0 or above to run Directory Opus!\0",26);
      CloseLibrary((struct Library *) IntuitionBase);

      return;
/*
#ifdef __SASC_60
        __exit(0);
#else
        _exit(0);
#endif
*/
     }

    /* Get pointer to our Process structure and set our WindowPtr for
       errors to -1 (no errors appear). */

    main_proc=(struct Process *) FindTask(NULL);

    if ( main_proc->pr_StackSize < 4096 )
     {
      IntuitionBase=(struct IntuitionBase *) OpenLibrary("intuition.library",0);
      DisplayAlert(RECOVERY_ALERT,"\0\0\xf           You need at least 16384 bytes of stack to run Directory Opus!\0",26);
      CloseLibrary((struct Library *) IntuitionBase);

      return;
/*
#ifdef __SASC_60
        __exit(0);
#else
        _exit(0);
#endif
*/
     }

    /* Attempt to open the DOPUS.LIBRARY. Look first in default search path, and
       then look for it on the distribution disk. If we can't find it display an
       appropriate alert and exit */

    if (!(DOpusBase=(struct DOpusBase *)OpenLibrary("dopus4vamp.library",DOPUSLIB_VERSION)))
      if (!(DOpusBase=(struct DOpusBase *)OpenLibrary("dopus4vamp.library",DOPUSLIB_VERSION)))
        DOpusBase=(struct DOpusBase *)OpenLibrary("PROGDIR:dopus4vamp.library",DOPUSLIB_VERSION);
    dtrace(DOpusBase ? "-- dopus4vamp.library aperta\n" : "-- dopus4vamp.library NON aperta\n");
    if (!DOpusBase || (DOpusBase->LibNode.lib_Revision < DOPUSLIB_REVISION))
     {
      char buf[80];

      IntuitionBase=(struct IntuitionBase *) OpenLibrary("intuition.library",0);

      lsprintf(buf+2,"\xf         You need dopus.library v%ld.%ld or later to use Directory Opus!",DOPUSLIB_VERSION,DOPUSLIB_REVISION);
      buf[strlen(buf+2)+3] = buf[0] = buf[1] = 0;
      DisplayAlert(RECOVERY_ALERT,buf,26);
      CloseLibrary((struct Library *) DOpusBase);
      CloseLibrary((struct Library *) IntuitionBase);

      return;
/*
#ifdef __SASC_60
        __exit(0);
#else
        _exit(0);
#endif
*/
     }

    /* status_flags contains various flags; initialise it to 0 to start with */

    status_flags=0;

    windowptr_save=main_proc->pr_WindowPtr;
    main_proc->pr_WindowPtr=(APTR)-1;

    /* Initialise and open the other libraries that we need or want */

    GfxBase=DOpusBase->GfxBase;
    IntuitionBase=DOpusBase->IntuitionBase;
    LayersBase=(struct Library *)DOpusBase->LayersBase;
#ifdef __SASC
    DOSBase = (struct DosLibrary *)OpenLibrary( "dos.library", 39 );
#endif
    DiskfontBase=OpenLibrary("diskfont.library",0);
    IconBase=OpenLibrary("icon.library",0);
    WorkbenchBase=OpenLibrary("workbench.library",37);
    CxBase=OpenLibrary("commodities.library",37);
    RexxSysBase=(struct RxsLib *)OpenLibrary("rexxsyslib.library",0);
    UtilityBase=(struct UtilityBase *)OpenLibrary("utility.library",37);
    CyberGfxBase=OpenLibrary("cybergraphics.library",40);
    PopupMenuBase=(struct PopupMenuBase *)OpenLibrary(POPUPMENU_NAME, 9);

    AccountsBase=NULL;

    Forbid();
    if (FindName(&SysBase->LibList,"services.library")) {
        if (AccountsBase=OpenLibrary("accounts.library",0)) {
            user_info=AllocUserInfo();
            group_info=AllocGroupInfo();
        }
    }
    Permit();
//    OpenXFDlib();

//    PPBase=(struct PPBase *)open_dopus_library("powerpacker.library",0);
    MUSICBase=(struct MusicBase *)open_dopus_library("inovamusic.library",0);
    ScreenNotifyBase=OpenLibrary("screennotify.library",0);
    LocaleBase = OpenLibrary("locale.library",38);

    /* Restore window pointer now that we've got our libraries */

    main_proc->pr_WindowPtr=windowptr_save;
    dtrace("-- altre librerie aperte\n");   /* PORT: traccia */

    /* Construct the version string from the #defined version numbers */

#ifdef DOPUS_SECRET_VERSION
    lsprintf(str_version_string,"%ld.%s",DOPUS_VERSION,DOPUS_SECRET_VERSION);
#else
    lsprintf(str_version_string,"%ld.%s",DOPUS_VERSION,DOPUS_REVISION);
#endif
#ifdef DOPUS_LETTERREV
    strcat(str_version_string,DOPUS_LETTERREV);
#endif
    /* PORT: titolo della finestra, per distinguerla subito dalle 4.16 "classiche" */
    strcpy(str_window_title,DOPUS_TITOLO);   /* PORT (13/11/26): era "OPUS VAMPIRE 4.16" */

    /* Initialise various data */
#ifdef DEBUG
kprintF("uniconifydata: %lx\n",uniconifydata);
kprintF("appicon_data: %lx\n",appicon_data);
kprintF("pageflip_data1: %lx\n",pageflip_data1);
kprintF("pageflip_data2: %lx\n",pageflip_data2);
kprintF("null_pointer: %lx\n",null_pointer);
kprintF("beepwave: %lx\n",beepwave);
#endif

    str_hunt_name[0]=0;
    str_search_string[0]=0;
    str_filter[0]=0;
    str_filter_parsed[0]=0;

    if (str_last_rexx_result = AllocVec(256,MEMF_ANY)) str_last_rexx_result[0] = 0;
    else quit();

    func_single_file[0]=0;
    func_external_file[0]=0;

    for (a=0;a<NUMFONTS;a++) scr_font[a]=NULL;
    for (a=0;a<3;a++) external_mod_segment[a]=0;

    for (a=0;a<2;a++) {
        dos_notify_req[a]=NULL;
        dos_notify_names[a][0]=0;
        dopus_curwin[a]=dopus_firstwin[a]=NULL;
        data_buffer_count[a]=0;
        completion[a].memory=NULL;
        completion[a].firstentry=NULL;
        completion[a].currententry=NULL;
        completion[a].path[0]=0;
    }

    for (a=0;a<16;a++) screen_pens[a].alloc=0;

    func_reselection.reselection_list=NULL;

    old_pr_cis=main_proc->pr_CIS;
    old_pr_cos=main_proc->pr_COS;
    old_pr_consoletask=main_proc->pr_ConsoleTask;

    nil_file_handle=Open("NIL:",MODE_NEWFILE);
    main_proc->pr_CIS=nil_file_handle;
    main_proc->pr_COS=nil_file_handle;
    main_proc->pr_ConsoleTask=(APTR)((struct FileHandle *)BADDR(nil_file_handle))->fh_Type;

    scrdata_is_pal=getpal();

    iconstart=in=0;
    strcpy(str_config_basename,"DirectoryOpus");
    ck=1;

    if (argc>=1) {
        /* PORT: argv di questo crt0 non e' affidabile (argc giusto ma argv[]
           spazzatura o NULL: vedi AGENTS.md). Le opzioni si leggono dalla
           riga di comando del processo con GetArgStr(), che e' quella vera. */
        char progname[256];
        char *p2;

        progname[0]=0;
        if (IconBase) {
            GetProgramName((STRPTR)progname,sizeof(progname)-1);
            if (progname[0]) user_appicon = GetDiskObject((STRPTR)progname);
        }

        if ((p2=(char *)GetArgStr())) {
            for (;;) {
                char token[256];
                int t=0;

                /* PORT 1.1.5: la riga di comando finisce con un "a capo": prima
                   restava attaccato all'ultima parola (-cT:Prova cercava
                   "T:Prova\n.CFG", e senza opzioni la cartella d'avvio era "\n") */
                while (*p2==' ' || *p2=='\t' || *p2=='\n' || *p2=='\r') ++p2;
                if (!*p2) break;
                if (*p2=='"') {
                    ++p2;
                    while (*p2 && *p2!='"' && *p2!='\n' && t<255) token[t++]=*p2++;
                    if (*p2=='"') ++p2;
                }
                else while (*p2 && *p2!=' ' && *p2!='\t' && *p2!='\n' && *p2!='\r' && t<255) {
                    /* PORT 1.1.5: -c"Work:Mia cartella/Prova" */
                    if (*p2=='"') {
                        ++p2;
                        while (*p2 && *p2!='"' && *p2!='\n' && t<255) token[t++]=*p2++;
                        if (*p2=='"') ++p2;
                    }
                    else token[t++]=*p2++;
                }
                token[t]=0;
                if (!token[0]) continue;

                if (token[0]=='-') {
                    switch (token[1]) {
                        case 'i': iconstart=1; break;
                        case 'b': iconstart=2; break;
                        case 'c': LStrnCpy(str_config_basename,&token[2],255); break;
                        case 'B': resta_dietro=1; break;   /* PORT (13/11/26, da 4.17): BEHINDWB */
                        case 'g': ck=0; break;
                        case 'q': status_flags|=STATUS_IANSCRAP; break;
                        case 'Q': status_flags|=STATUS_IANSCRAP2; break;
                        case 'x': xfdMasterBase = (struct xfdMasterBase *)OpenLibrary("xfdmaster.library",38); break;
                        case 'X': xadMasterBase = (struct xadMasterBase *)OpenLibrary("xadmaster.library",4); break;
                    }
                }
                else {
                    LStrnCpy(startdir_buf,token,255);
                    startdir=startdir_buf;
                }
            }
        }
    }
    else if (argc==0 && IconBase) {
        /* PORT: il crt0 mette il messaggio in argv[0] (vedi DOpus_Disk/diskop.c) */
        WBmsg=(struct WBStartup *)argv[0];
        p=WBmsg->sm_ArgList;
        if ((user_appicon=/*dobj=*/GetDiskObject(p->wa_Name))) {
            toolarray=(char **)user_appicon/*dobj*/->do_ToolTypes;
            if ((s=(char *)FindToolType(toolarray,"ICONSTART")))   iconstart=atoi(s);
            if ((s=(char *)FindToolType(toolarray,"BUTTONSTART"))) iconstart=atoi(s)?2:iconstart;
            if ((s=(char *)FindToolType(toolarray,"CONFIGFILE")))  LStrnCpy(str_config_basename,s,255);
            if (FindToolType((CONST_STRPTR *)toolarray,(CONST_STRPTR)"BEHINDWB")) resta_dietro=1;   /* PORT (13/11/26, da 4.17) */
            if ((s=(char *)FindToolType(toolarray,"CHECK")))       ck=atoi(s);
            if (FindToolType((STRPTR *)toolarray,"FORCEOPENXFD"))  xfdMasterBase = (struct xfdMasterBase *)OpenLibrary("xfdmaster.library",38);
            if (FindToolType((STRPTR *)toolarray,"FORCEOPENXAD"))  xadMasterBase = (struct xadMasterBase *)OpenLibrary("xadmaster.library",4);
            if (FindToolType((STRPTR *)toolarray,"USESYSINFO"))
              {
//kprintf("Opening sysinfo.library v2...");
               if (SysInfoBase = OpenLibrary(SYSINFONAME,2L))
                {
//kprintf("success\n");
                 /* PORT (12/11/26): UNA sola chiusura. Prima la libreria si
                    chiudeva due volte se mancava CPU_USAGEF_LASTSEC, e una volta
                    anche quando InitSysInfo riusciva (chiusa mentre era in uso);
                    main20.c la richiudeva ancora all'uscita. Ora: se sysinfo e'
                    valido la libreria resta aperta e la chiude main20.c, se no
                    si chiude qui e si azzera la base. */
                 if (sysinfo = InitSysInfo())
                  {
//kprintf("InitSysInfo() successful\n");
                   if (!(sysinfo->cpu_usage_implemented & CPU_USAGEF_LASTSEC_IMPLEMENTED))
                    {
//kprintf("CPU_USAGEF_LASTSEC not implemented! Falling back to standard CPU meter\n");
                     FreeSysInfo(sysinfo);
                     sysinfo = NULL;
                    }
                  }
                 if (!sysinfo)
                  {
                   CloseLibrary(SysInfoBase);
                   SysInfoBase = NULL;
                  }
                }
//else kprintf("FAILED!\n");
              }
//            FreeDiskObject(dobj);
        }
        if (WBmsg->sm_NumArgs > 1) for (a = 1; a < WBmsg->sm_NumArgs; a++)
         {
          p = &(WBmsg->sm_ArgList[a]);
          if (NameFromLock(p->wa_Lock,buf,256) && buf[0]) startdir = buf;
         }
    }
    if (user_appicon)
     {
      user_appicon->do_CurrentX = NO_ICON_POSITION;
      user_appicon->do_CurrentY = NO_ICON_POSITION;
     }

    if ((s=strstri(BaseName(str_config_basename),".CFG"))) *s=0;

    allocstrings();

    nullpalette=(UWORD *)astring(sizeof(UWORD)*256);

    scrdata_norm_width=GfxBase->NormalDisplayColumns;
    scrdata_norm_height=GfxBase->NormalDisplayRows;

//  main_proc->pr_WindowPtr = (APTR)-1; //HUX done at top already

    FindSystemFile("DOpusRT",str_dopusrt_path,256,SYSFILE_COMMAND);

    config=(struct Config *)astring(sizeof(struct Config));
    filetype_key=NULL;
    dopus_firsttype=NULL;
    dopus_firstgadbank=NULL;
    dopus_curgadbank=NULL;
    dopus_firsthotkey=NULL;

    dtrace("== leggo la config\n");        /* PORT: traccia */
    read_configuration(0);
    dtrace("== config letta\n");           /* PORT: traccia */
    /* PORT: diagnostica colonne — se displaypos/displaylength non hanno senso,
       il file di configurazione viene da un layout diverso dal nostro. */
    dtracehex("cfg.version", (ULONG)config->version);
    dtracehex("  pos[0][0]", (ULONG)config->displaypos[0][0]);
    dtracehex("  pos[0][1]", (ULONG)config->displaypos[0][1]);
    dtracehex("  pos[0][2]", (ULONG)config->displaypos[0][2]);
    dtracehex("  len[0][0]", (ULONG)config->displaylength[0][0]);
    dtracehex("  len[0][1]", (ULONG)config->displaylength[0][1]);
    dtracehex("  len[0][2]", (ULONG)config->displaylength[0][2]);
    if (startdir) LStrnCpy(config->autodirs[0],startdir,69);

    if ( PopupMenuBase )
    {
        sortmenu = PMMenu(globstring[STR_SORT_BY]),
            PMCheckItem(globstring[STR_FILE_NAME],1), PM_Exclude, PM_ExLst(2,3,4,5,6,7,8,9,0), End,
            PMCheckItem(globstring[STR_FILE_SIZE],2), PM_Exclude, PM_ExLst(1,3,4,5,6,7,8,9,0), End,
            PMCheckItem(globstring[STR_PROTECTION_BITS],3), PM_Exclude, PM_ExLst(1,2,4,5,6,7,8,9,0), End,
            PMCheckItem(globstring[STR_CREATION_DATE],4), PM_Exclude, PM_ExLst(1,2,3,5,6,7,8,9,0), End,
            PMCheckItem(globstring[STR_FILE_COMMENT],5), PM_Exclude, PM_ExLst(1,2,3,4,6,7,8,9,0), End,
            PMCheckItem(globstring[STR_FILE_TYPE],6), PM_Exclude, PM_ExLst(1,2,3,4,5,7,8,9,0), End,
            PMCheckItem(globstring[STR_OWNER],7), PM_Exclude, PM_ExLst(1,2,3,4,5,6,8,9,0), PM_Hidden, ! AccountsBase, End,
            PMCheckItem(globstring[STR_GROUP],8), PM_Exclude, PM_ExLst(1,2,3,4,5,6,7,9,0), PM_Hidden, ! AccountsBase, End,
            PMCheckItem(globstring[STR_NET_PROTECTION_BITS],9), PM_Exclude, PM_ExLst(1,2,3,4,5,6,7,8,0), PM_Hidden, ! AccountsBase, End,
            PMBar, End,
            PMCheckItem(globstring[STR_REVERSE_ORDER],0x40000000), End,
            PMBar, End,
            /* PORT (13/11/26, idea da 4.17): modo di confronto dei nomi */
            PMCheckItem((STRPTR)S(VS_SORT_CLASSIC),200), PM_Exclude, PM_ExLst(201,202,203,0), End,
            PMCheckItem((STRPTR)S(VS_SORT_NATURAL),201), PM_Exclude, PM_ExLst(200,202,203,0), End,
            PMCheckItem((STRPTR)S(VS_SORT_HEX),202),     PM_Exclude, PM_ExLst(200,201,203,0), End,
            PMCheckItem((STRPTR)S(VS_SORT_ALPHA),203),   PM_Exclude, PM_ExLst(200,201,202,0), End,
            PMBar, End,
            PMCheckItem(globstring[STR_SIZE_AS_KMG],100), End,
            End;
    }

//    if (!(lock=Lock("ENV:",ACCESS_READ))) Assign("ENV:","RAM:");
//    else UnLock(lock);

    if (!(arexx_port=CreateUniquePort("DOPUS",str_arexx_portname,&system_dopus_runcount)))
        quit();

    rexx_signalbit=1<<arexx_port->mp_SigBit;

    /* PORT 1.1.2: porta segnaposto, vedi port/busporta.h (DOpus 5 aperto) */
    if ((segnaposto_port=CreateMsgPort())) {
        segnaposto_port->mp_Node.ln_Name=DOPUS4_SEGNAPOSTO;
        AddPort(segnaposto_port);
    }

    if (!(snm_port = LCreatePort(NULL,0)))
        quit();

    if (ScreenNotifyBase) snm_handle = AddWorkbenchClient(snm_port,0);

    if (!(install_arbiter()) ||
        !(count_port=LCreatePort(NULL,0)) ||
        !(general_port=LCreatePort(0,0))) quit();

//    if (system_version2) {
        if (WorkbenchBase) {
            if (!(appmsg_port=LCreatePort(0,0))) quit();
        }
        for (a=0;a<2;a++) {
            if (dos_notify_req[a]=LAllocRemember(&general_key,
                sizeof(struct NotifyRequest),
                MEMF_CLEAR))
                dos_notify_req[a]->nr_Name=dos_notify_names[a];
        }
//    }

    if (!(keyboard_req=(struct IOStdReq *)
        LCreateExtIO(general_port,sizeof(struct IOStdReq)))) quit();
    if ((OpenDevice("keyboard.device",0,(struct IORequest *)keyboard_req,0))!=0) {
        LDeleteExtIO((struct IORequest *)keyboard_req); keyboard_req=NULL;
        quit();
    }
    if (!(input_req=(struct IOStdReq *)
        LCreateExtIO(general_port,sizeof(struct IOStdReq)))) quit();
    if ((OpenDevice("input.device",0,(struct IORequest *)input_req,0))!=0) {
        LDeleteExtIO((struct IORequest *)input_req); input_req=NULL;
        quit();
    }

    ramdisk_lock=Lock("RAM:",ACCESS_READ);

    strcpy(str_select_pattern[0],"*");
     {
      struct DOpusDateTime dt;

      DateStamp(&dt.dat_Stamp);
      initdatetime(&dt,str_select_pattern[1],NULL,1);
     }

    init_menus();

    if (ck && (FindTask("dopus_hotkeez"))) {
        status_iconified=1;
        switch ( simplerequest( globstring[ STR_DOPUS_ALREADY_RUNNING ], globstring[ STR_RUN ], str_cancelstring, globstring[ STR_BRING_TO_FRONT ], NULL ) ) // HUX
         {
          case 2:
           {
/*            int a;
            char buf[20], comm[80];
            struct MsgPort *port, *replyport;
            struct RexxMsg *message;
*/
            if (CxBase)
             {
              struct InputEvent ie;

              ie.ie_NextEvent = NULL;
              ie.ie_Class = IECLASS_RAWKEY;
              ie.ie_Code = config->hotkeycode;
              ie.ie_Qualifier = config->hotkeyqual;
              AddIEvents(&ie);
             }
//            Signal(FindTask("dopus_hotkeez"),INPUTSIG_UNICONIFY);
/*            if (RexxSysBase) if (replyport = CreateMsgPort())
             {
              if (message = CreateRexxMsg (replyport, NULL, NULL))
               {
                message->rm_Action = RXCOMM | RXFF_STRING;
                for (a=1;a<10;a++)
                 {
                  lsprintf(buf,"DOPUS.%ld",a);
                  if (strcmp(buf,arexx_port->mp_Node.ln_Name))
                   {
                    Forbid();
                    if (port = FindPort("REXX"))
                     {
                      sprintf(comm,"ADDRESS '%s'\nUNICONIFY\nDOPUSTOFRONT",buf);
                      message->rm_Args[0] = comm;
                      if (FillRexxMsg (message, 1, 0))
                       {
  //                      kprintf("Sending msg: %s\n",message->rm_Args[0]);
                        PutMsg(port,(struct Message *)message);
                        Permit();
                        WaitPort(replyport);
                        GetMsg(replyport);
                        ClearRexxMsg (message, 1);
                       }
                      else Permit();
                      a=10;
                     }
                    else Permit();
                   }
                 }
                DeleteRexxMsg (message);
               }
              DeleteMsgPort(replyport);
             }
*/           }
          case 0:
            quit();
            break;
          default:
            status_iconified=0;
         }
    }
    hotkey_task = NULL;

    if (scrdata_is_pal) data_colorclock=3546895;
    else data_colorclock=3579545;

    dtrace("== setup_externals\n");        /* PORT: traccia */
    setup_externals();
    dtrace("== externals ok\n");           /* PORT: traccia */

    setupchangestate();
    do_remember_config(remember_data);
    dtrace("== stato ok\n");               /* PORT: traccia */

    if (!(dir_memory_pool=LibCreatePool(MEMF_ANY|MEMF_CLEAR,16384,1024)))
        quit();
    dtracehex("== pool", (ULONG)dir_memory_pool);   /* PORT */

    allocdirbuffers(config->bufcount);
    dtrace("== dirbuffers ok\n");          /* PORT: traccia */

    for (a=0;a<2;a++) horiz_propimage[a].Width=65;

    hotkey_task=(struct Task *) CreateTask("dopus_hotkeez",config->priority+1,hotkeytaskcode,16384); // JRZ: was 2048; PORT (14/11/26): era 4096
    dtracehex("== hotkey task", (ULONG)hotkey_task);   /* PORT */

    if (iconstart) SetUp(-1);

    sup=nsee=0;
    /* PORT (13/11/26): si entra anche SENZA cartelle d'avvio configurate,
       se ci sono le ultime cartelle salvate all'uscita (ENV:DOpusLastDir0/1) */
    {
        char tmp[8];
        int ultime=(GetVar((STRPTR)"DOpusLastDir0",(STRPTR)tmp,sizeof(tmp),0)>0 ||
                    GetVar((STRPTR)"DOpusLastDir1",(STRPTR)tmp,sizeof(tmp),0)>0);

    if (config->autodirs[0][0] || config->autodirs[1][0] || ultime || startdir) {
        if (!iconstart) {
            sup=1;
            SetUp(1);
            busy();
        }
        nsee=1;
        for (a=0;a<2;a++) {
            char scelta[300];
            BPTR lk = 0;

            scelta[0]=0;

            /* PORT 1.1 (25/11/26, scelta dell'utente "comanda la Config"): PRIMA
               la cartella di Config -> System -> Startup, POI l'ultima usata,
               POI pannello vuoto.
               PORT 1.1.2 (20/12/26): con ENV:DOpusAvvio = 1 (Vampire Center,
               Diagnostica) le ultime usate passano davanti alla Config. Una
               cartella data all'avvio (CLI, icona) vince sempre.
               Mai "inserire il volume": Lock() con i requester spenti. */
            {
                struct Process *me=(struct Process *)FindTask(NULL);
                APTR vecchio=me->pr_WindowPtr;
                int prova,prima_ultime;
                char modo[4];

                prima_ultime=(GetVar((STRPTR)"DOpusAvvio",(STRPTR)modo,sizeof(modo),0)>0 && modo[0]=='1');
                me->pr_WindowPtr=(APTR)-1;
                for (prova=0;prova<3 && !scelta[0];prova++) {
                    char cand[300];
                    int ultima=0;

                    cand[0]=0;
                    if (prova==0) {
                        if (a==0 && startdir) LStrnCpy(cand,startdir,255);
                    }
                    else if ((prova==1)==(prima_ultime!=0)) {
                        char nome[16];
                        lsprintf(nome,"DOpusLastDir%ld",(long)a);
                        if (GetVar((STRPTR)nome,(STRPTR)cand,256,0)<0) cand[0]=0;
                        ultima=1;
                    }
                    else LStrnCpy(cand,config->autodirs[a],sizeof(config->autodirs[a])-1);
                    if (!cand[0]) continue;
                    dtrace((ultima)?"AVVIO: ultima cartella usata: ":"AVVIO: cartella configurata: ");
                    dtrace(cand);
                    dtrace("\n");
                    /* PORT 1.1.2: se l'ultima cartella non c'e' piu' (cancellata,
                       o era dentro un archivio) si risale alla prima che c'e' */
                    while (!(lk=Lock((CONST_STRPTR)cand,ACCESS_READ)) && ultima) {
                        char *fine=(char *)PathPart((STRPTR)cand);

                        if (!*fine || fine==cand) break;
                        *fine=0;
                    }
                    if (lk) {
                        UnLock(lk);
                        strcpy(scelta,cand);
                    }
                    else dtrace("AVVIO: non raggiungibile\n");
                }
                me->pr_WindowPtr=vecchio;
            }
            if (scelta[0]) {
                strcpy(str_pathbuffer[a],scelta);
                checkdir(str_pathbuffer[a],(sup)?&path_strgadget[a]:NULL);
                strcpy(dopus_curwin[a]->directory,str_pathbuffer[a]);
                getdir(dopus_curwin[a],a,0);
            }
            else dtrace("AVVIO: pannello vuoto\n");
        }
    }
    }   /* PORT (13/11/26): fine del blocco con `ultime` */
    if (iconstart) {
        status_configuring=0;
        iconify(sup+1,iconstart-1,0);
    }
    else if (!sup) SetUp(1);
    if (nsee) {
        for (a=0;a<2;a++) {
            seename(a);
            checkdir(str_pathbuffer[a],&path_strgadget[a]);
            fixhorizprop(a);
        }
    }
    dopus_avviato=1;      /* PORT 1.1.2: da qui quit() salva le ultime cartelle */
    if (!iconstart) unbusy();
    menuvamp_offri();     /* PORT 1.1.5: menu "Vampire Mods" a chi non ce l'ha */
    tasti_avvio();        /* PORT 1.1.5: pannelli di pulsanti da aprire con DOpus */

/* Add some test big files to the tree */
/*      {
            struct DateStamp ds = { 0, 0, 0};
            addfile( dopus_curwin[0],0,"bastard",
                        294967294,
                        -1,
                        &ds,"",NULL,0,
                        TRUE,NULL,NULL,NULL,NULL);
            addfile( dopus_curwin[0],0,"bastard2",
                        294967294,
                        -1,
                        &ds,"",NULL,0,
                        TRUE,NULL,NULL,NULL,NULL);
            addfile( dopus_curwin[0],0,"bastard3",
                        294967294,
                        -1,
                        &ds,"",NULL,0,
                        TRUE,NULL,NULL,NULL,NULL);
            addfile( dopus_curwin[0],0,"bastard4",
                        294967294,
                        -1,
                        &ds,"",NULL,0,
                        TRUE,NULL,NULL,NULL,NULL);
            addfile( dopus_curwin[0],0,"bastard5",
                        294967294,
                        -1,
                        &ds,"",NULL,0,
                        TRUE,NULL,NULL,NULL,NULL);
            addfile( dopus_curwin[0],0,"bastard6",
                        294967294,
                        -1,
                        &ds,"",NULL,0,
                        TRUE,NULL,NULL,NULL,NULL);
            addfile( dopus_curwin[0],0,"bastard7",
                        294967294,
                        -1,
                        &ds,"",NULL,0,
                        TRUE,NULL,NULL,NULL,NULL);
            addfile( dopus_curwin[0],0,"bastard8",
                        294967294,
                        -1,
                        &ds,"",NULL,0,
                        TRUE,NULL,NULL,NULL,NULL);
            addfile( dopus_curwin[0],0,"bastard9",
                        294967294,
                        -1,
                        &ds,"",NULL,0,
                        TRUE,NULL,NULL,NULL,NULL);
            addfile( dopus_curwin[0],0,"bastard10",
                        294967294,
                        -1,
                        &ds,"",NULL,0,
                        TRUE,NULL,NULL,NULL,NULL);
            refreshwindow( 0, 1 );
        }*/

#ifdef DOpus_DIAG
    diagmark("avvio finito");   /* PORT (14/11/26): build diagnostica */
#endif
    doidcmp();
}

/* PORT 1.1 (25/11/26): i font dell'utente non si perdono piu'.
   Se un font non si apre (o la finestra non ci sta e SetUp riprova), il
   codice originale SCRIVEVA "topaz.font"/8 dentro config->fontbufs: la
   scelta dell'utente spariva e alla riapertura dalla barra tutto restava
   topaz 8 (traccia del blocco 22/11, OS 3.9). Ora il nome e la misura
   originali si tengono qui e si rimettono alla SetUp successiva, purche'
   in config ci sia ancora il ripiego (se l'utente ha scelto un altro font
   nel frattempo, vince la sua scelta). */
static char font_orig[NUMFONTS][40];
static int  size_orig[NUMFONTS];
static UBYTE font_degr[NUMFONTS];

/* motivo: 1 = il font manca sul sistema (non si riprova in questa sessione),
           2 = la finestra non ci stava (alla SetUp dopo si rimette l'originale) */
static void font_ripiego(int a,int motivo)
{
    if (a<0 || a>=NUMFONTS) return;
    if (font_degr[a]<motivo && font_degr[a]) font_degr[a]=motivo;
    if (!font_degr[a]) {
        strcpy(font_orig[a],config->fontbufs[a]);
        size_orig[a]=config->fontsizes[a];
        font_degr[a]=motivo;
        dtrace("FONT: ripiego su topaz per ");
        dtrace(font_orig[a]);
        dtrace("\n");
    }
}

static void font_rimetti(void)
{
    int a;

    for (a=0;a<NUMFONTS;a++) {
        if (font_degr[a]!=2) continue;     /* solo i ripieghi "non ci stava" */
        font_degr[a]=0;
        if (Stricmp(config->fontbufs[a],"topaz.font")==0 && config->fontsizes[a]==8) {
            strcpy(config->fontbufs[a],font_orig[a]);
            config->fontsizes[a]=size_orig[a];
            dtrace("FONT: rimesso ");
            dtrace(font_orig[a]);
            dtrace("\n");
        }
    }
}

WORD dopus_disegno_w=0,dopus_disegno_h=0;   /* PORT 1.1 */
int dopus_da_newsize=0;                     /* PORT 1.1: SetUp chiamato da IDCMP_NEWSIZE */

int SetUp(tit)
int tit;
{
    int y,a,b,c,count=0,lim=48,num,other_offset;
    struct Screen scrbuf,*pubscr=NULL;
    struct DimensionInfo dims;
    DisplayInfoHandle *handle;
    struct dopusgadgetbanks *bank;
    struct RastPort testrastport;

    dtrace("== SetUp in\n");        /* PORT: traccia */
    font_rimetti();                 /* PORT 1.1: font tolti perche' la finestra non ci stava */
    dtracehex("config.screenmode", (ULONG)config->screenmode);
    dtracehex("config.scrw", (ULONG)config->scrw);
    dtracehex("config.scrh", (ULONG)config->scrh);
    dtracehex("config.scrdepth", (ULONG)config->scrdepth);
    dtracehex("config.bufcount", (ULONG)config->bufcount);
    removewindowgadgets(Window);

    SetTaskPri((struct Task *)main_proc,config->priority);
    if (hotkey_task) SetTaskPri(hotkey_task,config->priority+1);
    status_configuring=-1; status_iconified=0;

    main_scr.ViewModes=HIRES;
    config->screenmode=checkscreenmode(config->screenmode);
    dtracehex("-- screenmode ok", (ULONG)config->screenmode);    /* PORT */

    /* PORT 1.1 (25/11/26): provato WFLG_NOCAREREFRESH contro i "pezzi delle
       finestre dietro" spostando DOpus: PEGGIORA (ridimensionando si aggiorna
       in due tempi) e lo spostamento resta uguale. Tolto. */
    main_win.Flags=WFLG_NW_EXTENDED|WFLG_NEWLOOKMENUS;
    mainwindow_tags[0].ti_Tag=TAG_SKIP;
    mainwindow_tags[0].ti_Data=0;
    if (status_flags&STATUS_IANSCRAP2) {
        mainwindow_tags[2].ti_Tag=TAG_SKIP;
        mainwindow_tags[2].ti_Data=0;
    }

    if (config->screenmode==MODE_PUBLICSCREEN && /*system_version2 &&*/
        (pubscr=LockPubScreen(config->pubscreen_name))) {
        CopyMem((char *)pubscr,(char *)&scrbuf,sizeof(struct Screen));
    }
    else {
        GetWBScreen(&scrbuf);
        if (config->screenmode==MODE_PUBLICSCREEN) config->screenmode=MODE_WORKBENCHUSE;
    }

    setup_draw_info();
    dtrace("-- setup_draw_info ok\n");        /* PORT: traccia */

    if (config->screenmode==MODE_WORKBENCHUSE || config->screenmode==MODE_PUBLICSCREEN)
        status_publicscreen=1;
    else {
        status_publicscreen=0;
        if (config->screenmode==MODE_WORKBENCHCLONE) {
            mainscreen_tags[SCREENTAGS_DISPLAYID].ti_Data=clone_screen(NULL,&main_scr);
        }
/*        else if (!system_version2) {
            if (config->screenflags&SCRFLAGS_DEFWIDTH)
                main_scr.Width=GfxBase->NormalDisplayColumns;
            else main_scr.Width=config->scrw;
            if (config->screenflags&SCRFLAGS_DEFHEIGHT) {
                if (config->screenmode==HIRESLACE_KEY)
                    main_scr.Height=GfxBase->NormalDisplayRows*2;
                else main_scr.Height=GfxBase->NormalDisplayRows;
            }
            else main_scr.Height=config->scrh;
            if (config->screenmode==HIRESLACE_KEY) main_scr.ViewModes|=LACE;
        } */
        else {
            if ((handle=FindDisplayInfo(config->screenmode)) &&
                (GetDisplayInfoData(handle,(UBYTE *)&dims,sizeof(struct DimensionInfo),
                DTAG_DIMS,0))) {
                mainscreen_tags[SCREENTAGS_DISPLAYID].ti_Data=(ULONG)config->screenmode;
                if (config->screenflags&SCRFLAGS_DEFWIDTH)
                    main_scr.Width=(dims.TxtOScan.MaxX-dims.TxtOScan.MinX)+1;
                else main_scr.Width=config->scrw;
                if (config->screenflags&SCRFLAGS_DEFHEIGHT)
                    main_scr.Height=(dims.TxtOScan.MaxY-dims.TxtOScan.MinY)+1;
                else main_scr.Height=config->scrh;
            }
            else {
                main_scr.Width=scrbuf.Width;
                main_scr.Height=scrbuf.Height;
                main_scr.ViewModes=scrbuf.ViewPort.Modes;
            }
        }
    }

    if (config->scrdepth<2) config->scrdepth=2;
    main_scr.Depth=config->scrdepth;
    dtracehex("-- NewScreen w", (ULONG)main_scr.Width);   /* PORT */
    dtracehex("  NewScreen h", (ULONG)main_scr.Height);
    dtracehex("  NewScreen d", (ULONG)main_scr.Depth);

    if (config->gadgetrows<0 || config->gadgetrows>6) config->gadgetrows=6;
    scr_gadget_rows=config->gadgetrows;
    if (data_gadgetrow_offset+scr_gadget_rows>6) data_gadgetrow_offset=0;

tryfonts:
    if (count==5) {
        status_iconified=1;
        simplerequest(globstring[STR_UNABLE_TO_OPEN_WINDOW],globstring[STR_CONTINUE],NULL);
        status_iconified=0;
        quit();
    }
    else if (count==4) {
        dtrace("SetUp: la finestra non ci sta neanche coi font dimezzati -> topaz 8\n");
        for (a=0;a<NUMFONTS;a++) {
            if (config->fontsizes[a]>8) {
                font_ripiego(a,2);  /* PORT 1.1 */
                strcpy(config->fontbufs[a],"topaz.font");
                config->fontsizes[a]=8; 
            }
        }
    }
    else if (count) {
        dtracehex("SetUp: la finestra non ci sta, font dimezzati, giro", (ULONG)count);
        if (Window) busy();
        for (a=0;a<NUMFONTS;a++) {
            if (config->fontsizes[a]>lim) { font_ripiego(a,2); config->fontsizes[a]/=2; }
        }
        lim/=2;
    }

    config->fontsizes[0]=8;
    dtrace("-- apro i font\n");        /* PORT: traccia */
    for (a=0;a<FONT_LAST;a++) {
        /* PORT 1.1 (25/11/26): font gia' aperto, stesso nome e misura (per
           esempio riaprendo dalla barra): si tiene, niente CloseFont/
           OpenDiskFont di nuovo. Meno lavoro per i motori dei font (TTF sul
           3.9) e riapertura piu' veloce. */
        /* PORT 1.1 (25/11/26, traccia sul 3.9): un font che MANCA sul
           sistema (gobimono, gobi, XEN non ci sono nel FONTS: del 3.9) non
           si riprova a ogni riapertura dalla barra: ogni OpenDiskFont fallito
           fa scorrere a diskfont tutta la cartella FONTS: (sul 3.9 centinaia
           di .otag TrueType) = attesa. Si tiene il topaz gia' aperto finche'
           in config c'e' ancora il ripiego. */
        if (font_degr[a]==1 && scr_font[a] &&
            Stricmp(config->fontbufs[a],"topaz.font")==0) {
            dtracehex("  font mancante gia' provato, tengo topaz a=", (ULONG)a);
            continue;
        }
        if (font_degr[a]==1) font_degr[a]=0;    /* l'utente ha scelto un altro font */
        if (scr_font[a] && scr_font[a]->tf_Message.mn_Node.ln_Name &&
            Stricmp((char *)scr_font[a]->tf_Message.mn_Node.ln_Name,config->fontbufs[a])==0 &&
            scr_font[a]->tf_YSize==config->fontsizes[a] &&
            (!(scr_font[a]->tf_Flags&FPF_PROPORTIONAL) || a>=3)) {
            dtracehex("  font gia' aperto, tenuto a=", (ULONG)a);
            continue;
        }
        freefont(a);
        b=config->fontsizes[a];
        dtracehex("  font a=", (ULONG)a);          /* PORT */
        dtracehex("   puntatore", (ULONG)(config->fontbufs[a]));
        dtrace(  "   nome: "); dtrace(config->fontbufs[a]); dtrace("\n");
        dtracehex("   size", (ULONG)b);
        scr_font[a]=getfont(config->fontbufs[a],&b,(a<3));
        dtracehex("   ottenuto", (ULONG)scr_font[a]);
        config->fontsizes[a]=b;
    }
    dtrace("-- font aperti\n");        /* PORT: traccia */
    for (a=0;a<FONT_LAST;a++) {                          /* PORT: verifica */
        dtracehex("  scr_font a=", (ULONG)a);
        dtracehex("  scr_font ->", (ULONG)scr_font[a]);
    }

    if (Window && count) unbusy();

    scrdata_font_xsize=scr_font[FONT_DIRS]->tf_XSize;
    scrdata_font_ysize=scr_font[FONT_DIRS]->tf_YSize;
    scrdata_font_baseline=scr_font[FONT_DIRS]->tf_Baseline;

    screen_attr.ta_Name=(STRPTR)config->fontbufs[FONT_GENERAL];
    menu_attr.ta_Name=(STRPTR)config->fontbufs[FONT_MENUS];
    menu_attr.ta_YSize=config->fontsizes[FONT_MENUS];
    main_screen_attr.ta_Name=(STRPTR)config->fontbufs[FONT_SCREEN];
    main_screen_attr.ta_YSize=config->fontsizes[FONT_SCREEN];

    if (tit>-1) {
        if (config->screenmode==MODE_WORKBENCHUSE) main_win.Type=WBENCHSCREEN;
        else if (pubscr) {
            main_win.Type=PUBLICSCREEN;
            mainwindow_tags[0].ti_Tag=WA_PubScreen;
            mainwindow_tags[0].ti_Data=(ULONG)pubscr;
        }
        else {
            main_win.Type=CUSTOMSCREEN;

//            if (system_version2) {
                main_scr.LeftEdge=(GfxBase->NormalDisplayColumns-main_scr.Width)/2;
                if (main_scr.LeftEdge<0) main_scr.LeftEdge=0;
/*            }
            else main_scr.LeftEdge=0;
*/
            main_scr.TopEdge=0;
            if (config->screenflags&SCRFLAGS_HALFHEIGHT) {
                if (main_scr.Height<400) config->screenflags&=~SCRFLAGS_HALFHEIGHT;
                else {
                    main_scr.Height/=2;
                    main_scr.TopEdge=main_scr.Height;
                }
            }

            if (!MainScreen) {
                /* PORT (13/11/26): BEHINDWB (tooltype o -B): al PRIMO avvio lo
                   schermo di DOpus si apre DIETRO al Workbench, pronto (da
                   WBStartup) senza venire in primo piano. La 4.17 saltava solo
                   ScreenToFront, ma uno schermo nuovo si apre comunque davanti:
                   serve SA_Behind. Dopo il primo avvio torna davanti come prima. */
                mainscreen_tags[SCREENTAGS_BEHIND].ti_Data=resta_dietro?TRUE:FALSE;
                if (!(MainScreen=(struct Screen *) OpenScreen((struct NewScreen *)&main_scr))) {
                    status_iconified=1;
                    simplerequest(globstring[STR_UNABLE_TO_OPEN_WINDOW],globstring[STR_CONTINUE],NULL);
                    status_iconified=0;
                    if (config->screenmode==HIRES_KEY && config->scrw==640 &&
                        config->scrh==200+(scrdata_is_pal*56) && config->screenflags==0 &&
                        config->scrdepth==2) quit();
                    config->screenmode=HIRES_KEY;
                    config->scrw=640;   
                    config->scrh=200+(scrdata_is_pal*56);
                    config->scrdepth=2;
                    config->screenflags=0;
                    if (pubscr) UnlockPubScreen(NULL,pubscr);
                    return(SetUp(tit));
                }
                dtrace("-- OpenScreen ok\n");    /* PORT: traccia */
                main_vp=&(MainScreen->ViewPort);
                load_palette(MainScreen,config->new_palette);

                main_win.Screen=MainScreen;
                /*if (system_version2)*/ PubScreenStatus(MainScreen,0);
                if (status_flags&STATUS_IANSCRAP2) ShowTitle(MainScreen,FALSE);
                CopyMem((char *)MainScreen,(char *)&scrbuf,sizeof(struct Screen));
            }
        }
    }

    if (config->generalscreenflags&SCR_GENERAL_WINBORDERS && MainScreen)
        status_publicscreen=1;

    /* Screen clock bar */

    scrdata_clock_height=scr_font[FONT_CLOCK]->tf_YSize+2;
    if (scrdata_clock_height<10) scrdata_clock_height=10;
    dtracehex("-- clock bar", (ULONG)scrdata_clock_height);   /* PORT */

    /* Status bar */

    if (config->generalscreenflags&SCR_GENERAL_TITLESTATUS)
        scrdata_status_height=0;
    else scrdata_status_height=scr_font[FONT_STATUS]->tf_YSize+3;

    /* Disk name bars */

    scrdata_diskname_height=scr_font[FONT_NAMES]->tf_YSize+2;

    /* String gadgets */

    scrdata_string_height=config->stringheight;
    if (scrdata_string_height<scr_font[FONT_STRING]->tf_YSize)
        scrdata_string_height=scr_font[FONT_STRING]->tf_YSize;

    /* Calculate window borders */

    if (status_publicscreen) {
        if (MainScreen) {
            scrdata_xoffset=MainScreen->WBorLeft;   
            scrdata_yoffset=MainScreen->WBorTop+scr_font[FONT_SCREEN]->tf_YSize+1;
        }
        else {
            scrdata_xoffset=scrbuf.WBorLeft;
            scrdata_yoffset=scrbuf.WBorTop+scrbuf.Font->ta_YSize+1;
        }
    }
    else {
        scrdata_xoffset=0;
        if (status_flags&STATUS_IANSCRAP2) scrdata_yoffset=0;
        else if (MainScreen) scrdata_yoffset=MainScreen->BarHeight+1;
        else scrdata_yoffset=GfxBase->DefaultFont->tf_YSize+3;
    }

    /* Calculcate minimum window width and height */

    scr_min_width=(config->sliderwidth+8)*2+(config->arrowsize[1]+config->arrowsize[2])*4;
    if (scr_gadget_rows) scr_min_width+=8*(scr_font[FONT_GADGETS]->tf_XSize*2);
    scr_min_width+=scrdata_font_xsize*8;
    dtracehex("-- min width", (ULONG)scr_min_width);        /* PORT */

    scr_min_height=
        ((status_publicscreen)?scrdata_yoffset:0)+
        scrdata_status_height+
        scrdata_diskname_height+
        (config->arrowsize[0]*3)+
        config->sliderheight+
        scrdata_string_height+
        scrdata_clock_height+
        (scr_font[FONT_GADGETS]->tf_YSize*2)+
        20;

    if (main_scr.Width<scr_min_width) main_scr.Width=scr_min_width;
    if (main_scr.Height<scr_min_height) main_scr.Height=scr_min_height;
    /* PORT: verifica di GetWBScreen: se questi sono spazzatura, scrbuf non e' stato
       riempito e tutto il calcolo che segue parte da valori assurdi. */
    dtracehex("  scrbuf.Width", (ULONG)scrbuf.Width);
    dtracehex("  scrbuf.Height", (ULONG)scrbuf.Height);
    dtracehex("  scrbuf.BorRight", (ULONG)scrbuf.WBorRight);
    dtracehex("  scrbuf.BorBottom", (ULONG)scrbuf.WBorBottom);
    dtracehex("  scrbuf.Font", (ULONG)scrbuf.Font);
    if (Window) WindowLimits(Window,scr_min_width,scr_min_height,-1,-1);
    else {
        main_win.MinWidth=scr_min_width;
        main_win.MinHeight=scr_min_height;
    }

    /* Get window size */

    if (status_publicscreen) main_win.Width=config->scr_winw;
    else main_win.Width=config->scrw;
    if (config->screenflags&SCRFLAGS_DEFWIDTH || main_win.Width<0)
        main_win.Width=scrbuf.Width;
    if (main_win.Width>scrbuf.Width) main_win.Width=scrbuf.Width;

    if (status_publicscreen) main_win.Height=config->scr_winh;
    else main_win.Height=main_scr.Height;
    if (config->screenflags&SCRFLAGS_DEFHEIGHT || main_win.Height<0) {
        main_win.Height=scrbuf.Height;
        if (status_publicscreen) {
            config->scr_winy=scrbuf.BarHeight+1;
            main_win.Height-=config->scr_winy;
        }
    }
    if (main_win.Height>scrbuf.Height) main_win.Height=scrbuf.Height;

    /* If window is already open use it's dimensions (this is a mess actually) */
    if (Window) {
        main_win.Width=Window->Width;
        main_win.Height=Window->Height;
    }

    /* Adjust for window borders */

    if (status_publicscreen) {
        scrdata_width=main_win.Width-scrdata_xoffset-scrbuf.WBorRight;
        scrdata_height=main_win.Height-scrdata_yoffset-scrbuf.WBorBottom;
    }
    else {
        scrdata_width=main_scr.Width-scrdata_xoffset;
        scrdata_height=main_scr.Height-scrdata_yoffset;
    }

    dtracehex("  scrdata_width", (ULONG)scrdata_width);       /* PORT */
    dtracehex("  scrdata_height", (ULONG)scrdata_height);

    /* Screen clock bar */

    scrdata_clock_width=scrdata_width-((config->generalscreenflags&SCR_GENERAL_TINYGADS)?115:1);
    scrdata_clock_xpos=scrdata_xoffset+2;
    scrdata_clock_ypos=(scrdata_yoffset+scrdata_height+1)-scrdata_clock_height+1;

    /* Disk name bars */

    scrdata_diskname_ypos=scrdata_status_height+1+scrdata_yoffset;

    /* Fuck knows */

    scrdata_scr_height=scrdata_height;
    scrdata_gadget_height=scr_font[FONT_GADGETS]->tf_YSize+2;

    FOREVER {
        other_offset=
            (scrdata_diskname_ypos-scrdata_yoffset)+
            scrdata_diskname_height+
            scrdata_string_height+
            config->sliderheight+
            (scr_gadget_rows*scrdata_gadget_height)+
            scrdata_clock_height+9;

        scrdata_dispwin_ypos=scrdata_diskname_ypos+scrdata_diskname_height;

        scrdata_dispwin_height=scrdata_scr_height-other_offset;/*+scrdata_yoffset;*/

        if (((config->arrowsize[0]*2)+8+scrdata_font_ysize)>scrdata_dispwin_height ||
            (other_offset>scrdata_scr_height-(config->sliderheight+32))) {

            if (scr_gadget_rows==6) scr_gadget_rows=3;
            else if (scr_gadget_rows>0) --scr_gadget_rows;
            else {
                /* PORT 1.1: perche' non ci sta (per la traccia) */
                dtracehex("SetUp: non ci sta - altezza area", (ULONG)scrdata_scr_height);
                dtracehex("   altezza fissa (barre, pulsanti)", (ULONG)other_offset);
                dtracehex("   finestra w", (ULONG)main_win.Width);
                dtracehex("   finestra h", (ULONG)main_win.Height);
                ++count;
                goto tryfonts;
            }
            continue;
        }
        else break;
    }
    dtracehex("-- dispwin_height", (ULONG)scrdata_dispwin_height);   /* PORT */
    dtracehex("   gadget_rows", (ULONG)scr_gadget_rows);

    scrdata_dispwin_lines=scrdata_dispwin_height/scrdata_font_ysize;
    scrdata_dirwin_height=scrdata_dispwin_lines*scrdata_font_ysize;
    scrdata_dirwin_bottom=
        scrdata_yoffset+
        (scrdata_scr_height-
        scrdata_string_height-
        config->sliderheight-
        (scr_gadget_rows*scrdata_gadget_height)-
        scrdata_clock_height-32);

    scrdata_gadget_ypos=scrdata_dirwin_bottom+33+scrdata_string_height+config->sliderheight;

    scrdata_prop_height=scrdata_dispwin_height-((config->arrowsize[0]+2)*2);

    scrdata_gadget_width=scrdata_width/8;
    scrdata_drive_width=0;
    InitRastPort(&testrastport);
    SetFont(&testrastport,scr_font[FONT_GADGETS]);
    for (a=0;a<USEDRIVECOUNT;a++) {
        if ((b=TextLength(&testrastport,config->drive[a].name,
            strlen(config->drive[a].name)))>scrdata_drive_width) scrdata_drive_width=b;
    }
    if (scrdata_drive_width>0) {
        scrdata_drive_width+=4;
        if (scrdata_drive_width<=scrdata_gadget_width)
            scrdata_gadget_width=((scrdata_width-scrdata_drive_width)/7);
        scrdata_drive_width=scrdata_width-(scrdata_gadget_width*7);
    }
    else {
        scrdata_drive_width=0;
        scrdata_gadget_width=scrdata_width/7;
    }

    dtracehex("-- drive_width", (ULONG)scrdata_drive_width);        /* PORT */
    dtracehex("   gadget_width", (ULONG)scrdata_gadget_width);

    string_extend.Font=scr_font[FONT_STRING];
    if (config->stringfgcol==config->stringbgcol)
        ++config->stringfgcol;
    if (config->stringselfgcol==config->stringselbgcol)
        ++config->stringselfgcol;
    kb_init();     /* PORT 1.1.1: DirectoryOpus.opts (tasti, opzioni, colori) - anche dopo ConfigOpus */
    {   /* PORT 1.1.1: Esc annulla solo nei due campi del percorso (port/appunti.c) */
        extern struct StringInfo *appunti_campi_esc[2];
        appunti_campi_esc[0]=&path_stringinfo[0];
        appunti_campi_esc[1]=&path_stringinfo[1];
    }
    string_extend.EditHook=appunti_hook_campi();    /* PORT 1.1: copia/incolla */
    path_stringinfo[0].Extension=&string_extend;
    path_stringinfo[1].Extension=&string_extend;

    dtrace("-- gadget banks\n");        /* PORT: traccia */
    if (scr_gadget_rows) {
        bank=dopus_firstgadbank;
        dtracehex("  firstgadbank", (ULONG)bank);          /* PORT */
        for (num=0;bank;num++) bank=bank->next;
        dtracehex("  bank count", (ULONG)num);             /* PORT */
        scr_gadget_bank_count=(num*6)/scr_gadget_rows;
    }
    else scr_gadget_bank_count=0;

    if (config->generalscreenflags&SCR_GENERAL_GADSLIDERS && scr_gadget_rows) {
        int slider_width=0;

        if (scrdata_drive_width) slider_width+=16;
        if (scr_gadget_bank_count>1) slider_width+=16;

        scrdata_gadget_width=((scrdata_width-slider_width-scrdata_drive_width)/7);
        a=scrdata_width-((scrdata_gadget_width*7)+scrdata_drive_width);

        if (scrdata_drive_width) {
            if (scr_gadget_bank_count>1) {
                drive_propgad.Width=gadget_propgad.Width=(a/2)-8;
                if (a%2) ++gadget_propgad.Width;
            }
            else {
                drive_propgad.Width=a-8;
                if (drive_propgad.Width>8) {
                    scrdata_drive_width+=drive_propgad.Width-8;
                    drive_propgad.Width=8;
                }
            }
        }
        else gadget_propgad.Width=a-8;
    }

    scrdata_gadget_offset=(scrdata_width-((scrdata_gadget_width*7)+scrdata_drive_width))/2;
    if (config->generalscreenflags&SCR_GENERAL_GADSLIDERS && scr_gadget_rows) {
        if (scr_gadget_bank_count>1) scrdata_gadget_offset-=gadget_propgad.Width+8;
        else if (scrdata_drive_width) scrdata_gadget_offset-=drive_propgad.Width+8;
    }
    if (scrdata_gadget_offset>scrdata_width) scrdata_gadget_offset=0;

    scrdata_gadget_offset+=scrdata_xoffset;
    scrdata_gadget_xpos=scrdata_gadget_offset+scrdata_drive_width;

    if (config->generalscreenflags&SCR_GENERAL_NEWLOOKPROP /*&& system_version2*/) {
        status_flags|=STATUS_NEWLOOK;
        for (a=0;a<2;a++) {
            vert_propinfo[a].Flags=AUTOKNOB|PROPNEWLOOK|FREEVERT|PROPBORDERLESS;
            horiz_propinfo[a].Flags=AUTOKNOB|PROPNEWLOOK|FREEHORIZ|PROPBORDERLESS;
        }
        drive_propinfo.Flags|=AUTOKNOB|PROPNEWLOOK|FREEVERT|PROPBORDERLESS;
        gadget_propinfo.Flags|=AUTOKNOB|PROPNEWLOOK|FREEVERT|PROPBORDERLESS;
    }
    else {
        status_flags&=~STATUS_NEWLOOK;
        for (a=0;a<2;a++) {
            vert_propinfo[a].Flags=FREEVERT|PROPBORDERLESS;
            horiz_propinfo[a].Flags=FREEHORIZ|PROPBORDERLESS;
        }
        drive_propinfo.Flags=FREEVERT|PROPBORDERLESS;
        gadget_propinfo.Flags=FREEVERT|PROPBORDERLESS;
    }

    dtracehex("  gadget_offset in", (ULONG)scrdata_gadget_width);   /* PORT */
    if (config->generalscreenflags&SCR_GENERAL_GADSLIDERS && scr_gadget_rows) {

        if (scrdata_drive_width>0) {
            scrdata_gadget_xpos+=drive_propgad.Width+8;

            drive_propgad.LeftEdge=scrdata_gadget_offset+scrdata_drive_width+4;
            drive_propgad.TopEdge=scrdata_gadget_ypos+1;
            drive_propgad.Height=scr_gadget_rows*scrdata_gadget_height-4;
            drive_propimage.Width=drive_propgad.Width;
            drive_propimage.Height=drive_propgad.Height;
            FixSliderBody(NULL,&drive_propgad,USEDRIVECOUNT,scr_gadget_rows,0);
        }

        if (scr_gadget_bank_count>1) {
            gadget_propgad.LeftEdge=scrdata_gadget_xpos+(scrdata_gadget_width*7)+4;
            gadget_propgad.TopEdge=scrdata_gadget_ypos+1;
            gadget_propgad.Height=scr_gadget_rows*scrdata_gadget_height-4;
            gadget_propimage.Width=gadget_propgad.Width;
            gadget_propimage.Height=gadget_propgad.Height;
            FixSliderBody(NULL,&gadget_propgad,scr_gadget_bank_count,1,0);
        }

        if (status_flags&STATUS_NEWLOOK) gadget_propimage.Height=0;
    }

    dtracehex("  tit", (ULONG)tit);                       /* PORT */
    dtracehex("  dopus_curwin[0]", (ULONG)dopus_curwin[0]);
    dtracehex("  dopus_curwin[1]", (ULONG)dopus_curwin[1]);
    if (tit>-1) {
        layoutcenter(config->windowdelta);

        if (config->generalscreenflags&SCR_GENERAL_TINYGADS) {
            for (a=0;a<6;a++) {
                screen_gadgets[SCRGAD_TINYHELP+a].LeftEdge=
                    scrdata_clock_xpos+scrdata_clock_width+(a*19)-1;
                screen_gadgets[SCRGAD_TINYHELP+a].TopEdge=
                    scrdata_clock_ypos-2;
                screen_gadgets[SCRGAD_TINYHELP+a].Height=scrdata_clock_height;
            }
            screen_gadgets[SCRGAD_TINYHELP].Flags&=~GFLG_SELECTED;
            screen_gadgets[SCRGAD_TINYAREXX].NextGadget=&screen_gadgets[SCRGAD_TINYHELP];
        }
        else screen_gadgets[SCRGAD_TINYAREXX].NextGadget=&screen_gadgets[SCRGAD_MOVELEFT1];

        for (y=0;y<2;y++) {
            dtracehex("  loop y", (ULONG)y);                 /* PORT */
            fixhlen(y);
            dtracehex("   hlen", (ULONG)dopus_curwin[y]->hlen);
            dtracehex("   nchars", (ULONG)scrdata_dispwin_nchars[y]);
            vert_propimage[y].LeftEdge=horiz_propimage[y].LeftEdge=0;
            vert_propimage[y].TopEdge=horiz_propimage[y].TopEdge=0;
            vert_propimage[y].Width=config->sliderwidth;
            vert_propimage[y].Height=0;
            horiz_propimage[y].Height=config->sliderheight;
            vert_propimage[y].ImageData=horiz_propimage[y].ImageData=NULL;
            vert_propimage[y].PlanePick=horiz_propimage[y].PlanePick=0;
            vert_propimage[y].NextImage=horiz_propimage[y].NextImage=NULL;
            FixSliderBody(NULL,&horiz_propgad[y],dopus_curwin[y]->hlen,scrdata_dispwin_nchars[y],0);
            dtrace("   slider ok\n");                        /* PORT */
        }

        if (status_publicscreen) {
            if (MainScreen) {
                main_win.LeftEdge=config->scr_winx;
                main_win.TopEdge=config->scr_winy;
            }
            else {
                main_win.LeftEdge=config->wbwinx;
                main_win.TopEdge=config->wbwiny;
            }
            dtracehex("  win left", (ULONG)main_win.LeftEdge);      /* PORT */
            dtracehex("  win top", (ULONG)main_win.TopEdge);
            if (main_win.LeftEdge+main_win.Width>scrbuf.Width)
                main_win.LeftEdge=scrbuf.Width-main_win.Width;
            if (main_win.TopEdge+main_win.Height>scrbuf.Height)
                main_win.TopEdge=scrbuf.Height-main_win.Height;
            if (main_win.LeftEdge<0) main_win.LeftEdge=0;
            if (main_win.TopEdge<0) main_win.TopEdge=0;
            main_win.Flags|=WFLG_ACTIVATE|WFLG_RMBTRAP|WFLG_DRAGBAR|WFLG_DEPTHGADGET|WFLG_CLOSEGADGET;
/* PORT: identita' visiva. La porta ARexx resta quella vera (DOPUS.1), il titolo
   dice a colpo d'occhio che questa non e' la solita 4.16. */
            main_win.Title=str_window_title;
        }
        else {
            main_win.LeftEdge=0;
            main_win.TopEdge=0;
            main_win.Flags|=WFLG_ACTIVATE|WFLG_BACKDROP|WFLG_RMBTRAP|WFLG_BORDERLESS;
            main_win.Title=NULL;
        }

//        if (config->generalscreenflags&SCR_GENERAL_NEWLOOKMENU)
//            main_win.Flags|=WFLG_NEWLOOKMENUS;

        dtracehex("-- prima di OpenWindow, w", (ULONG)main_win.Width);   /* PORT */
        dtracehex("   h", (ULONG)main_win.Height);
        dtracehex("   type", (ULONG)main_win.Type);
        if (!Window) {
            /* PORT (13/11/26): con BEHINDWB la finestra NON si attiva, altrimenti
               i tasti premuti sul Workbench finirebbero in DOpus, nascosto */
            ULONG flags_salvati=main_win.Flags;

            if (resta_dietro && MainScreen) main_win.Flags&=~WFLG_ACTIVATE;
            Window=OpenWindow((struct NewWindow *)&main_win);
            main_win.Flags=flags_salvati;
            if (!Window) {
                if (MainScreen) ScreenToFront(MainScreen);
                simplerequest(globstring[STR_UNABLE_TO_OPEN_WINDOW],globstring[STR_CONTINUE],NULL);
                if (config->screenmode==HIRES_KEY && config->scr_winw==640 &&
                    config->scr_winh==200+(scrdata_is_pal*56) && config->scrdepth==2 &&
                    config->screenflags==0) quit();
                config->screenmode=HIRES_KEY;
                config->scr_winw=640;
                config->scr_winh=200+(scrdata_is_pal*56);
                config->scrdepth=2;
                config->screenflags=0;
                if (MainScreen) CloseScreen(MainScreen);
                MainScreen=NULL;
                if (pubscr) UnlockPubScreen(NULL,pubscr);
                return(SetUp(tit));
            }
            main_win.Width=Window->Width;
            main_win.Height=Window->Height;
            if (pubscr) ScreenToFront(pubscr);
            get_colour_table();
        }
        else {
            /* PORT 1.1: dopo un ridimensionamento Intuition (e VisualPrefs,
               che disegna le cornici) ha GIA' ridisegnato la cornice: rifarla
               qui era un secondo lampeggio del bordo. */
            if (!dopus_da_newsize) RefreshWindowFrame(Window);
            dopus_da_newsize=0;
            SetAPen(main_rp,0);
            /* PORT 1.1 (25/11/26): prima si dipingeva di pen 0 TUTTA la
               finestra; subito dopo drawscreen() ridipinge le due liste col
               loro colore e poi ci scrive i file: tre passate sulla parte
               piu' grande della finestra = lampeggio a ogni ridimensionamento.
               Ora si cancella tutto TRANNE l'interno delle due liste (che
               drawscreen riempie comunque per primo). */
            {
                int X0=scrdata_xoffset,Y0=scrdata_yoffset,W=scrdata_width,H=scrdata_height;
                int ly=scrdata_dispwin_ypos,lh=scrdata_dispwin_height;
                int x0=scrdata_dispwin_xpos[0]+2,w0=scrdata_dispwin_width[0];
                int x1=scrdata_dispwin_xpos[1]+2,w1=scrdata_dispwin_width[1];

                if (lh>0 && w0>0 && w1>0 && x0>=X0 && x0+w0<=x1 && x1+w1<=X0+W &&
                    ly>=Y0 && ly+lh<=Y0+H) {
                    rectfill(main_rp,X0,Y0,W,ly-Y0);                    /* sopra   */
                    rectfill(main_rp,X0,ly+lh,W,Y0+H-(ly+lh));          /* sotto   */
                    rectfill(main_rp,X0,ly,x0-X0,lh);                   /* sinistra*/
                    rectfill(main_rp,x0+w0,ly,x1-(x0+w0),lh);           /* in mezzo*/
                    rectfill(main_rp,x1+w1,ly,X0+W-(x1+w1),lh);         /* destra  */
                }
                else rectfill(main_rp,X0,Y0,W,H);
            }
        }

        dtrace("-- finestra aperta\n");    /* PORT: traccia */
        main_rp=Window->RPort;
        main_rp->GelsInfo=&drag_gelsinfo;
        InitGels(&drag_dummy_sprite1,&drag_dummy_sprite2,&drag_gelsinfo);

        string_extend.Pens[0]=screen_pens[config->stringfgcol].pen;
        string_extend.Pens[1]=screen_pens[config->stringbgcol].pen;
        string_extend.ActivePens[0]=screen_pens[config->stringselfgcol].pen;
        string_extend.ActivePens[1]=screen_pens[config->stringselbgcol].pen;

        drive_propimage.PlaneOnOff=screen_pens[config->slidercol].pen;
        gadget_propimage.PlaneOnOff=screen_pens[config->slidercol].pen;
        drive_propgad.MutualExclude=screen_pens[config->sliderbgcol].pen;
        gadget_propgad.MutualExclude=screen_pens[config->sliderbgcol].pen;

        for (y=0;y<2;y++) {
            vert_propimage[y].PlaneOnOff=screen_pens[config->slidercol].pen;
            horiz_propimage[y].PlaneOnOff=screen_pens[config->slidercol].pen;
            vert_propimage[y].NextImage=horiz_propimage[y].NextImage=NULL;
            vert_propgad[y].MutualExclude=screen_pens[config->sliderbgcol].pen;
            horiz_propgad[y].MutualExclude=screen_pens[config->sliderbgcol].pen;
        }

        if (status_publicscreen) {
            if (WorkbenchBase && !dopus_appwindow)
                dopus_appwindow=AddAppWindowA(APPWINID,0,Window,appmsg_port,NULL);

            SetWindowTitles(Window,(char *)-1,str_arexx_portname);
            screen_gadgets[SCRGAD_LEFTPARENT].Width=Window->BorderLeft+2;
            screen_gadgets[SCRGAD_RIGHTPARENT].Width=Window->BorderRight+2;

            size_gadgets[0].LeftEdge=Window->Width-Window->BorderRight-1;
            size_gadgets[0].TopEdge=Window->Height-16;
            size_gadgets[0].Width=Window->BorderRight+1;
            size_gadgets[0].Height=17;

            size_gadgets[1].LeftEdge=Window->Width-32;
            size_gadgets[1].TopEdge=Window->Height-Window->BorderBottom-1;
            size_gadgets[1].Width=33;
            size_gadgets[1].Height=Window->BorderBottom+1;
        }
        else {
            screen_gadgets[SCRGAD_LEFTPARENT].Width=2;
            screen_gadgets[SCRGAD_RIGHTPARENT].Width=2;
        }

        if (Window->WScreen->ViewPort.Modes&LACE) status_flags|=STATUS_SQUAREPIXEL;
        else status_flags&=~STATUS_SQUAREPIXEL;

        if (config->generalflags&GENERAL_DRAG) allocdragbuffers();

        b=(scrdata_dispwin_height-scrdata_dirwin_height)/2;
        if (b<0) b=0;

        if (scrdata_dispwin_lines<5) c=scrdata_font_ysize/2;
        else if (scrdata_dispwin_lines<9) c=scrdata_font_ysize*2;
        else c=scrdata_font_ysize*3;

        for (a=0;a<2;a++) {
            scrdata_dirwin_ypos[a]=scrdata_dispwin_ypos+b;
            CopyMem((char *)main_rp,(char *)&dir_rp[a],sizeof(struct RastPort));
            SetFont(&dir_rp[a],scr_font[FONT_DIRS]);
            SetDrMd(&dir_rp[a],JAM2);

            scr_scroll_borders[a].MinX=
                scrdata_dirwin_xpos[a]+(((scrdata_dispwin_nchars[a]/2)-6)*scrdata_font_xsize);
            scr_scroll_borders[a].MaxX=
                scrdata_dirwin_xpos[a]+(((scrdata_dispwin_nchars[a]/2)+6)*scrdata_font_xsize);
            scr_scroll_borders[a].MinY=
                scrdata_dirwin_ypos[a]+(((scrdata_dispwin_lines/2)*scrdata_font_ysize)-c);
            scr_scroll_borders[a].MaxY=
                scrdata_dirwin_ypos[a]+(((scrdata_dispwin_lines/2)*scrdata_font_ysize)+c);
        }

        if (scrdata_status_height>0) scrdata_status_width=scrdata_width-4;
        else {
            struct Gadget *gad;
            int min=0,max=0;

            if (status_publicscreen) {
                gad=Window->FirstGadget;

                while (gad) {
                    if (gad->GadgetType&GTYP_SYSGADGET && gad->TopEdge==0) {
                        if (gad->LeftEdge<0) {
                            if (gad->LeftEdge<min) min=gad->LeftEdge;
                        }
                        else if (gad->LeftEdge+gad->Width>max) max=gad->LeftEdge+gad->Width;
                    }
                    gad=gad->NextGadget;
                }

                scrdata_status_width=Window->Width-max+min-8-Window->WScreen->BarHBorder;
            }
            else {
                gad=MainScreen->FirstGadget;

                while (gad) {
                    if (gad->LeftEdge<min) min=gad->LeftEdge;
                    gad=gad->NextGadget;
                }

                scrdata_status_width=MainScreen->Width+min-8-MainScreen->BarHBorder;
            }
        }

        scrdata_status_xpos=2+scrdata_xoffset;
        scrdata_status_ypos=1+scrdata_yoffset;

        if (MainScreen && !resta_dietro) ScreenToFront(MainScreen);
        resta_dietro=0;     /* PORT (13/11/26): BEHINDWB vale solo al primo avvio */
        if (config->errorflags&ERROR_ENABLE_DOS)
            main_proc->pr_WindowPtr=(APTR)Window;
        else
            main_proc->pr_WindowPtr=(APTR)-1;

        layout_menus();

        dtrace("-- prima di setupdisplay\n");    /* PORT: traccia */
        setupdisplay(1);
        dtrace("-- dopo setupdisplay\n");        /* PORT: traccia */

        initclock();
    }

    status_iconified=0;
    if (tit==1) dostatustext(globstring[STR_WELCOME_TO_DOPUS]);
    else if (tit==2) dostatustext(globstring[STR_WELCOME_BACK_TO_DOPUS]);
    if (tit>-1 && !(status_flags&STATUS_DONEREXX)) {
        status_flags|=STATUS_DONEREXX;
        rexx_command(config->startupscript,NULL);
    }
    status_configuring=0;

    if (pubscr) UnlockPubScreen(NULL,pubscr);
    /* PORT 1.1: misura con cui si e' disegnato (doidcmp.c, IDCMP_NEWSIZE) */
    if (Window) { dopus_disegno_w=Window->Width; dopus_disegno_h=Window->Height; }
    dopus_da_newsize=0;
    if (Window && dopus_avviato) tasti_mostra();   /* PORT 1.1.5: tornano i pannelli */
    dtrace("== SetUp fine\n");        /* PORT: traccia */
    return(1);
}

void setupdisplay(all)
int all;
{
    int a;

    drawscreen();
    for (a=0;a<2;a++) {
        if (config->generalscreenflags&SCR_GENERAL_NEWLOOKPROP /*&& system_version2*/)
            RefreshGList(horiz_propgad,Window,NULL,2);
        fixhorizprop(a);
        if (!all) doposhprop(a);
    }
    setupgadgets();
    drawgadgets((all)?1:-1,0);
    fix_rmb_gadgets();
    if (config->generalscreenflags&SCR_GENERAL_TINYGADS)
        dolittlegads(&screen_gadgets[SCRGAD_TINYFILTER],&globstring[STR_TINY_BUTTONS][6],1);

    if (scr_gadget_rows) {
        if (config->generalscreenflags&SCR_GENERAL_GADSLIDERS) {
            if (scrdata_drive_width) {
                FixSliderPot(NULL,&drive_propgad,data_drive_offset,
                    USEDRIVECOUNT,scr_gadget_rows,0);
                ShowSlider(Window,&drive_propgad);
            }
            if (scr_gadget_bank_count>1) {
                fixgadgetprop();
                ShowSlider(Window,&gadget_propgad);
            }
        }
        data_drive_offset-=scr_gadget_rows;
        nextdrives();
    }

    for (a=0;a<2;a++) {
        refreshwindow(a,3);
        doposprop(a);
    }
}

void drawscreen()
{
    int a;

    SetDrMd(main_rp,JAM1);

    dolittlegads(&screen_gadgets[SCRGAD_TINYBUFFERLIST],globstring[STR_TINY_BUTTONS],
        config->generalscreenflags&SCR_GENERAL_TINYGADS?10:4);

    /* Directory Windows */

    for (a=0;a<2;a++) {
        SetAPen(main_rp,screen_pens[config->filesbg].pen);
        rectfill(main_rp,
            scrdata_dispwin_xpos[a]+2,
            scrdata_dispwin_ypos,
            scrdata_dispwin_width[a],
            scrdata_dispwin_height);
        do3dbox(main_rp,
            scrdata_dispwin_xpos[a]+2,
            scrdata_dispwin_ypos,
            scrdata_dispwin_width[a],
            scrdata_dispwin_height);
        do3dbox(main_rp,
            scrdata_diskname_xpos[a]+2,
            scrdata_diskname_ypos,
            scrdata_diskname_width[a],
            scrdata_diskname_height-2);
    }

    /* Sliders/String gadgets */

    for (a=0;a<2;a++) {
        do3dbox(main_rp,
            vert_propgad[a].LeftEdge-2,
            vert_propgad[a].TopEdge-1,
            config->sliderwidth+4,
            scrdata_prop_height+2);
        do3dbox(main_rp,
            horiz_propgad[a].LeftEdge-2,
            horiz_propgad[a].TopEdge-1,
            horiz_propgad[a].Width+4,
            config->sliderheight+2);
        Do3DStringBox(main_rp,
            path_strgadget[a].LeftEdge,
            path_strgadget[a].TopEdge,
            path_strgadget[a].Width,
            scrdata_string_height,
            screen_pens[config->gadgettopcol].pen,
            screen_pens[config->gadgetbotcol].pen);
    }

    /* Arrows */

    doarrowgadgets(&screen_gadgets[SCRGAD_MOVEUP1],0);
    doarrowgadgets(&screen_gadgets[SCRGAD_MOVEDOWN1],1);
    doarrowgadgets(&screen_gadgets[SCRGAD_MOVELEFT1],3);
    doarrowgadgets(&screen_gadgets[SCRGAD_MOVERIGHT1],2);
    doarrowgadgets(&screen_gadgets[SCRGAD_BUFFERLEFT1],3);
    doarrowgadgets(&screen_gadgets[SCRGAD_BUFFERRIGHT1],2);

    /* Status bar */

    if (scrdata_status_height>0) {
        do3dbox(main_rp,
            scrdata_status_xpos,
            scrdata_status_ypos,
            scrdata_status_width,
            scrdata_status_height-2);
        SetAPen(main_rp,screen_pens[config->statusbg].pen);
        rectfill(main_rp,
            scrdata_status_xpos,
            scrdata_status_ypos,
            scrdata_status_width,
            scrdata_status_height-2);
    }

    /* Clock bar */

    if (!clock_task) {
        SetAPen(main_rp,screen_pens[config->clockbg].pen);
        rectfill(main_rp,
            scrdata_clock_xpos,
            scrdata_clock_ypos,
            scrdata_clock_width-3,
            scrdata_clock_height-2);
        do3dbox(main_rp,
            scrdata_clock_xpos,
            scrdata_clock_ypos-1,
            scrdata_clock_width-3,
            scrdata_clock_height-2);
    }

    doactive(0,0);

    SetAPen(main_rp,screen_pens[1].pen);
}

struct TextFont *getfont(font,size,noprop)
char *font;
int *size,noprop;
{
    BPTR lock;
    struct TextFont *tf;
    static struct TextAttr sfont={NULL,0,0,0};

    int idx=-1;

    /* PORT 1.1: quale font di config e' (per ricordare l'originale) */
    for (idx=0;idx<NUMFONTS && font!=config->fontbufs[idx];idx++) ;
    if (idx>=NUMFONTS) idx=-1;
    sfont.ta_Name=(STRPTR)font; sfont.ta_YSize=*size;
    if ((tf=OpenFont(&sfont)) && tf->tf_YSize==sfont.ta_YSize &&
        (!(tf->tf_Flags&FPF_PROPORTIONAL) || !noprop)) return(tf);
    if (tf) CloseFont(tf);
    main_proc->pr_WindowPtr=(APTR)-1;
    if (!(lock=Lock("FONTS:",ACCESS_READ))) {
        if (config->errorflags&ERROR_ENABLE_DOS) main_proc->pr_WindowPtr=(APTR)Window;
        if (idx>=0) font_ripiego(idx,1);    /* PORT 1.1: font mancante */
        strcpy(font,"topaz.font");
        *size=8;
        sfont.ta_YSize=8;
        tf=OpenFont(&sfont);
    }
    else {
        UnLock(lock);
        if (!DiskfontBase || !(tf=OpenDiskFont(&sfont))) {
            if ((tf=OpenFont(&sfont))) *size=tf->tf_YSize;
        }
        if (!tf || (tf->tf_Flags&FPF_PROPORTIONAL && noprop)) {
            if (tf) CloseFont(tf);
            if (idx>=0) font_ripiego(idx,1);  /* PORT 1.1: font mancante */
            strcpy(font,"topaz.font");
            *size=8;
            sfont.ta_YSize=8;
            tf=OpenFont(&sfont);
        }
    }
    if (config->errorflags&ERROR_ENABLE_DOS) main_proc->pr_WindowPtr=(APTR)Window;
    return(tf);
}

void allocstrings()
{
    int a;

    for (a=0;a<16;a++) rexx_args[a]=astring(256);
    str_arexx_command=astring(256);
    for (a=0;a<3;a++) str_select_pattern[a]=astring(80);
    for (a=0;a<2;a++) {
        rexx_pathbuffer[a]=astring(256);
        dopus_specialwin[a]=(struct DirectoryWindow *)astring(sizeof(struct DirectoryWindow));
    }
    menu_menuitem=(struct MenuItem *)astring(MENUCOUNT*sizeof(struct MenuItem));
    menu_itemnames=astring(MENUCOUNT*MAXMENULENGTH);
    menu_intuitext=(struct IntuiText *)astring(MENUCOUNT*2*sizeof(struct IntuiText));
    main_gadgets=(struct Gadget *)astring((GADCOUNT/2)*sizeof(struct Gadget));
    drive_gadgets=(struct Gadget *)astring(6*sizeof(struct Gadget));
    str_space_string=astring(MAXDISPLAYLENGTH);
    for (a=0;a<MAXDISPLAYLENGTH-1;a++) str_space_string[a]=' ';
    str_last_statustext=astring(512);
    remember_data=(struct RememberData *)astring(sizeof(struct RememberData));
}

char *astring(len)
int len;
{
    char *foo;

    if (!(foo=LAllocRemember(&general_key,len,MEMF_CLEAR))) quit();
    return(foo);
}

void allocdragbuffers()
{
    int a,w;

    freedragbuffers();
    drag_sprite.Depth=Window->WScreen->RastPort.BitMap->Depth;

    a=35;
    w=(gettextlength(scr_font[FONT_DIRS],str_space_string,&a,0)+15);
    a=(scrdata_dispwin_width[0]>scrdata_dispwin_width[1])?scrdata_dispwin_width[0]:scrdata_dispwin_width[1];
    if (w>a) w=a;
    drag_sprite.Width=w/16;
    drag_sprite.Height=scr_font[FONT_DIRS]->tf_YSize;

    if (!(drag_bob_buffer=AllocRaster(drag_sprite.Width*16,drag_sprite.Height*drag_sprite.Depth)))
        return;
    if (!(drag_bob_savebuffer=AllocRaster(drag_sprite.Width*16,drag_sprite.Height*drag_sprite.Depth))) {
        freedragbuffers();
        return;
    }

    InitBitMap(&drag_bob_bitmap,drag_sprite.Depth,drag_sprite.Width*16,drag_sprite.Height);
    for (a=0;a<drag_sprite.Depth && a<8;a++) {      /* PORT 1.1.5: a 16 bit usciva da Planes[8] */
        drag_bob_bitmap.Planes[a]=
            drag_bob_buffer+(RASSIZE(drag_sprite.Width*16,drag_sprite.Height)*a);
    }
    for (;a<8;a++) drag_bob_bitmap.Planes[a]=NULL;

    InitRastPort(&drag_bob_rastport);
    drag_bob_rastport.BitMap=&drag_bob_bitmap;
    SetFont(&drag_bob_rastport,scr_font[FONT_DIRS]);
    SetDrMd(&drag_bob_rastport,JAM1);
    drag_sprite.ImageData=(WORD *)drag_bob_buffer;
    drag_sprite.PlanePick=(1<<drag_sprite.Depth)-1;
    drag_bob.SaveBuffer=(WORD *)drag_bob_savebuffer;
}

void freedragbuffers()
{
    if (drag_bob_buffer)
        FreeRaster(drag_bob_buffer,drag_sprite.Width*16,drag_sprite.Height*drag_sprite.Depth);
    if (drag_bob_savebuffer)
        FreeRaster(drag_bob_savebuffer,drag_sprite.Width*16,drag_sprite.Height*drag_sprite.Depth);
    drag_bob_buffer=drag_bob_savebuffer=NULL;
}

void load_palette(screen,palette)
struct Screen *screen;
ULONG *palette;
{
    ULONG backup_palette[98];
    int numcols;

    numcols=1<<((screen->RastPort.BitMap->Depth > 4) ? 4 : screen->RastPort.BitMap->Depth);
    if (numcols>32) numcols=32;

    CopyMem((char *)palette,(char *)&backup_palette[1],numcols*3*sizeof(ULONG));
    backup_palette[0]=numcols<<16;
    backup_palette[(numcols*3)+1]=0;

    LoadRGB32(&screen->ViewPort,backup_palette);
}

void get_palette(screen,palette)
struct Screen *screen;
ULONG *palette;
{
    int numcols;

    numcols=1<<((screen->RastPort.BitMap->Depth > 4) ? 4 : screen->RastPort.BitMap->Depth);

    GetRGB32(screen->ViewPort.ColorMap,0,numcols,palette);
}

struct Library *open_dopus_library(name,ver)
char *name;
int ver;
{
    char buf[80];
    struct Library *lib;

    if (lib=OpenLibrary(name,ver)) return(lib);
    FindSystemFile(name,buf,80,SYSFILE_LIBRARY);
    return(OpenLibrary(buf,ver));
}

void read_configuration(def)
int def;
{
    char buf[256];

    freedynamiccfg();
    get_config_file(buf,".CFG");
    /* PORT: un .CFG scritto da una versione piu' recente (es. 4.17, version 10022)
       usa un altro formato: dalla lib 22.19 le larghezze delle colonne sono in
       PIXEL (WORD) e non in caratteri. Leggerlo con la nostra struct dava
       displaylength=0, cioe' la colonna dei nomi vuota. In quel caso meglio i
       valori di default che una configurazione letta a caso. */
    if (def || !(readsetup(buf)))
     {
      getdefaultconfig();
     }
    else if (config->version > CONFIG_VERSION)
     {
      /* PORT: configurazione scritta da una versione piu' recente (4.17 / lib 22.22).
         Il resto dei campi e' compatibile (colori, font, bancate, hotkey si leggono
         giusti); quello che cambia dalla lib 22.19 sono le LARGHEZZE delle colonne,
         memorizzate in pixel. Qui le riportiamo in caratteri con valori sensati,
         invece di buttare via tutto e partire dai default. */
      int hh,ii;
      for (hh=0;hh<2;hh++) {
          for (ii=0;ii<5;ii++) config->displaypos[hh][ii]=ii;
          for (ii=5;ii<16;ii++) config->displaypos[hh][ii]=-1;
          config->displaylength[hh][0]=28;
          config->displaylength[hh][1]=80;
          config->displaylength[hh][2]=40;
          config->displaylength[hh][3]=32;
          config->displaylength[hh][4]=32;
      }
      dtrace("-- config piu' recente: larghezze colonne ricondotte in caratteri\n");
     }
    if (LocaleBase)
     {
      struct Locale *loc = OpenLocale(NULL);
      int i;

      if (loc)
       {
        for (i = 0; loc->loc_LanguageName && (loc->loc_LanguageName[i] != '.'); i++)
          config->language[i] = loc->loc_LanguageName[i];
        config->language[i] = 0;
        CloseLocale(loc);
       }
     }
    read_data_files(1);
}

void read_data_files(fb)
int fb;
{
    char buf[256];

    buf[0]=0;
    if (get_data_file(buf,"HLP",fb)) {
        dtrace("HLP percorso: ");      /* PORT: traccia */
        dtrace(buf);
        dtrace("\n");
        readhelp(buf);
    }
    else dtrace("HLP: nessun file trovato\n");

//    get_data_file(buf,"STR",fb);
//    readstrings(buf);
    readstrings("dopus4.catalog");
}

int get_data_file(buf,suff,fb)
char *buf,*suff;
int fb;
{
    char temp[40];

    lsprintf(temp,"DO_%s.%s",config->language,suff);
    if (!config->language[0] || !(FindSystemFile(temp,buf,256,SYSFILE_DATA))) {
        if (!fb) {
            buf[0]=0;
            return(0);
        }
        lsprintf(temp,"DirectoryOpus.%s",suff);
        FindSystemFile(temp,buf,256,SYSFILE_DATA);
    }
    return(1);
}

void get_config_file(buf,suff)
char *buf,*suff;
{
    char temp[256];

    StrCombine(temp,str_config_basename,suff,256);
    if (CheckExist(temp,NULL)<0) {
        strcpy(buf,temp);
        return;
    }
    if (BaseName(str_config_basename))
        StrCombine(temp,BaseName(str_config_basename),suff,256);
    if (!(FindSystemFile(temp,buf,256,SYSFILE_DATA))) {
        StrCombine(temp,"DirectoryOpus",suff,256);
        if (!(FindSystemFile(temp,buf,256,SYSFILE_DATA))) {
            if (CheckExist("PROGDIR:S",NULL)) StrCombine(buf,"PROGDIR:S/DirectoryOpus",suff,256);
            else StrCombine(buf,"S:DirectoryOpus",suff,256);
        }
    }
}

void setup_draw_info()
{
    int a,b;
    struct DrawInfo *drinfo;
    struct Screen *wbscreen;

//    if (system_version2) {
        mainscreen_tags[SCREENTAGS_DISPLAYID].ti_Data=0;
        if (wbscreen=LockPubScreen("Workbench")) {
            drinfo=GetScreenDrawInfo(wbscreen);
            b=drinfo->dri_NumPens;
            if (b>NUMDRIPENS) b=NUMDRIPENS;
            for (a=0;a<b;a++) scr_drawinfo[a]=drinfo->dri_Pens[a];
            FreeScreenDrawInfo(wbscreen,drinfo);
            UnlockPubScreen(NULL,wbscreen);
        }
/*    }
    else for (a=0;a<NUMDRIPENS;a++) scr_drawinfo[a]=(USHORT)~0;
*/
    scr_drawinfo[SHINEPEN]=config->gadgettopcol;
    scr_drawinfo[SHADOWPEN]=config->gadgetbotcol;
    scr_drawinfo[NUMDRIPENS]=(USHORT)~0;
}

struct Library *OpenXFDlib(void)
{
 if (xfdMasterBase == NULL)
  {
   Forbid();
   if (FindName(&SysBase->LibList,"xfdmaster.library"))
    {
     xfdMasterBase = (struct xfdMasterBase *)OpenLibrary("xfdmaster.library",38);
     if (((struct Library *)xfdMasterBase)->lib_Version < 38)
      {
       CloseLibrary((struct Library *)xfdMasterBase);
       xfdMasterBase = NULL;
      }
    }
   Permit();
  }
 return (struct Library *)xfdMasterBase;
}

/* PORT (13/11/26): la libreria si apriva SOLO se era gia' in memoria (cercata
   con FindName sotto Forbid): senza un altro programma che l'avesse caricata,
   o il tooltype FORCEOPENXAD, gli archivi non si aprivano mai. Ora si apre da
   LIBS: alla prima necessita' (OpenLibrary chiede gia' la versione 4: il
   controllo successivo era superfluo), e mai sotto Forbid. */
struct Library *OpenXADlib(void)
 {
  if (xadMasterBase == NULL)
    xadMasterBase = (struct xadMasterBase *)OpenLibrary("xadmaster.library",4);
  return (struct Library *)xadMasterBase;
 }
int atoi(const char *str)
{
  int ret;

  StrToLong(str,&ret);

  return ret;
}
