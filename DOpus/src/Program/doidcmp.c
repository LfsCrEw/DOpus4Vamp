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
#include <newmouse.h>
#include "trace.h"   /* PORT 1.1 */
//#define NO_INLINE_STDARG
#include <clib/pm_protos.h>
#include <libraries/screennotify.h>

extern struct IntuiMessage *getintuimsg();

enum SortBy {
        sbName=DISPLAY_NAME+1, sbSize, sbProt, sbDate, sbComment, sbType,

        sbReverse=0x40000000    // So we can put in the same LONG, as a flag...
};

#define PM_CHECKED 0x80000000 // HUX

/* based on code by Henrik Isaksson */

__saveds ULONG MenuHandlerFunc(register struct Hook *hook __asm("a0"),
                               register struct PopupMenu *pm __asm("a2"),
                               register APTR msg __asm("a1"))
{
 if(pm->ID == sbReverse)
  {
   if(pm->Flags&PM_CHECKED)
    {
     *((ULONG *)hook->h_Data) |= sbReverse;    // Set flag
    }
   else
    {
     *((ULONG *)hook->h_Data) &= ~sbReverse;   // Clear flag
    }
  }
 else if(pm->ID>=sbName && pm->ID<=sbType)
  {
   if(pm->Flags & PM_CHECKED)
    {
     *((ULONG *)hook->h_Data) &= 0xFFFF0000;   // We don't need all bits so we
     *((ULONG *)hook->h_Data) |= pm->ID;       // preserve the high ones for flags.
    }
  }
 /* PORT (13/11/26): modo dei nomi (voci 200..203) nei bit 24-27 */
 else if(pm->ID>=200 && pm->ID<=203)
  {
   if(pm->Flags & PM_CHECKED)
    {
     *((ULONG *)hook->h_Data) &= 0xF0FFFFFF;
     *((ULONG *)hook->h_Data) |= (ULONG)(pm->ID-200+1)<<24;
    }
  }
 return 0;
}

/* end of code */

void doidcmp()
{
    int x,y,a,function,wmes,stringgd=0,waitbits,b,x1,y1,c,win,dir,num;
    ULONG class;
    USHORT code,gadgetid,menunum,itemnum,qual;
    UBYTE old_change_state;
    char buf[80],buf2[30],ch;
    struct dopusgadgetbanks *bank,*bank1;
    struct AppMessage *apmsg;
    struct dopushotkey *hotkey;
    struct dopusfuncpar par;
    struct Gadget *gad;
    struct MenuItem *item;

foreverloop:
    FOREVER {
        { extern void cartelle_ricorda(void); cartelle_ricorda(); }   /* PORT 1.1.2 */
        kb_report();     /* PORT 1.1.1: primo problema di DirectoryOpus.opts, una volta */
        waitbits=1<<Window->UserPort->mp_SigBit|1<<count_port->mp_SigBit|rexx_signalbit|INPUTSIG_HOTKEY|1<<snm_port->mp_SigBit;
        if (/*system_version2 &&*/ WorkbenchBase && dopus_appwindow)
            waitbits|=1<<appmsg_port->mp_SigBit;
        /* PORT (13/11/26): fumetto con il nome completo (fumetto.c). I
           battiti di Intuition si accendono SOLO qui, a DOpus libero, e si
           spengono appena arriva altro: nessun ciclo interno li vede. */
#ifdef DOpus_DIAG
        diagvis("idcmp+battiti");
#endif
        if (Window && !(Window->IDCMPFlags&IDCMP_INTUITICKS))
            ModifyIDCMP(Window,Window->IDCMPFlags|IDCMP_INTUITICKS);
#ifdef DOPUS_AMINET
        /* PORT (13/11/26): Aminet Edition. Qui DOpus e' fermo (nessuna
           operazione in corso); solo a finestra attiva, cosi' il requester
           non salta fuori mentre si lavora in un altro programma. I battiti
           di Intuition ci fanno passare di qui ~10 volte al secondo. */
        if (Window && (Window->Flags&WFLG_WINDOWACTIVE) && !Window->FirstRequest)
            aminet_controlla();
#endif
#ifdef DOpus_DIAG
        diagvis("attendo");
#endif
        wmes=Wait(waitbits);
#ifdef DOpus_DIAG
        /* PORT (14/11/26): build diagnostica. I risvegli della sola finestra
           (battiti ~10/s) vanno solo nel titolo; gli altri anche su disco. */
        if (wmes&~(1<<Window->UserPort->mp_SigBit)) {
            char db[40];
            lsprintf(db,"segnali %08lx",wmes);
            diagmark(db);
        }
        else diagvis("sveglio");
#endif
        if (wmes&~(1<<Window->UserPort->mp_SigBit)) fumetto_ferma(0);
        if (wmes&INPUTSIG_HOTKEY) {
            if (dopus_globalhotkey==(struct dopushotkey *)-1) {
                function=FUNC_QUIT; dopus_globalhotkey=NULL;
                goto foobarbaz;
            }
            else if (dopus_globalhotkey==(struct dopushotkey *)-2) {
                function=FUNC_ICONIFY; dopus_globalhotkey=NULL;
                goto foobarbaz;
            }
            else if (!dopus_globalhotkey) continue;
            hotkey=dopus_globalhotkey; dopus_globalhotkey=NULL;
            /* PORT (12/11/26): comando del bus dell'agente: esegue il primo
               della coda (che riarma il segnale per il successivo) */
            if (agent_e_suo(hotkey)) {
                agent_esegui();
                continue;
            }
            CopyMem((char *)&hotkey->func.which,(char *)&par,sizeof(struct dopusfuncpar));
            par.which&=FLAG_OUTWIND|FLAG_NOQUOTE|FLAG_SHELLUP|FLAG_DOPUSUP;
            par.which|=FLAG_ASYNC;
            if (par.which&FLAG_OUTWIND) par.which|=FLAG_WB2F;
            status_flags|=STATUS_FROMHOTKEY;
            dofunctionstring(hotkey->func.function,hotkey->name,NULL,&par);
            status_flags&=~STATUS_FROMHOTKEY;
            agent_kick();       /* PORT (12/11/26): se il bus aveva comandi in attesa */
            continue;
        }
        if (wmes&rexx_signalbit) {
            rexx_dispatch(1);
            if (func_global_function)
                internal_function(func_global_function,rexx_global_flag,NULL,NULL);
            status_haveaborted=0;
            continue;
        }
        if (WorkbenchBase && dopus_appwindow &&
            (wmes&(1<<appmsg_port->mp_SigBit))) {
            ActivateWindow(Window);
            while ((apmsg=(struct AppMessage *)GetMsg(appmsg_port))) {
                {   /* PORT 1.1 (25/11/26): traccia di ogni icona lasciata, per
                       capire il "bip" sulle barre dei percorsi (segnalazione
                       utente 21/11) */
                    char tb[120];
                    lsprintf(tb,"APPMSG: tipo %ld id %ld x %ld y %ld icone %ld",
                        (long)apmsg->am_Type,(long)apmsg->am_ID,(long)apmsg->am_MouseX,
                        (long)apmsg->am_MouseY,(long)apmsg->am_NumArgs);
                    TraceLine(tb);
                }
                if (apmsg->am_Type==AMTYPE_APPWINDOW && apmsg->am_ID==APPWINID) {
                    for (a=0;a<apmsg->am_NumArgs;a++) {
                        if (apmsg->am_ArgList[a].wa_Lock) {
                            /* PORT 1.1: icona lasciata sulla BARRA DEL PERCORSO di un
                               pannello: quel pannello apre il disco/cassetto (un
                               file: la sua cartella). Prima non succedeva niente. */
                            if ((b=ispathbar(apmsg->am_MouseX,apmsg->am_MouseY))!=-1) {
                                char nuovo[256];
                                BPTR lk;

                                PathName(apmsg->am_ArgList[a].wa_Lock,nuovo,256);
                                if (apmsg->am_ArgList[a].wa_Name[0]) {
                                    char prova[256];
                                    strcpy(prova,nuovo);
                                    TackOn(prova,apmsg->am_ArgList[a].wa_Name,256);
                                    if ((lk=Lock((CONST_STRPTR)prova,ACCESS_READ))) {
                                        struct FileInfoBlock __aligned fib;
                                        if (Examine(lk,&fib) && fib.fib_DirEntryType>0)
                                            strcpy(nuovo,prova);      /* cassetto */
                                        UnLock(lk);
                                    }
                                }
                                TraceLine("APPMSG: sulla barra del percorso");
                                TraceLine(nuovo);
                                if (nuovo[0]) {
                                    makeactive(b,0);
                                    strcpy(str_pathbuffer[b],nuovo);
                                    checkdir(str_pathbuffer[b],&path_strgadget[b]);
                                    startgetdir(b,SGDFLAGS_CANMOVEEMPTY);
                                }
                                break;
                            }
                            else if ((b=isinwindow(apmsg->am_MouseX,apmsg->am_MouseY))!=-1) {
                                if (!(*apmsg->am_ArgList[a].wa_Name)) {
                                    PathName(apmsg->am_ArgList[a].wa_Lock,str_pathbuffer[b],256);
                                    checkdir(str_pathbuffer[b],&path_strgadget[b]);
                                    startgetdir(b,SGDFLAGS_CANMOVEEMPTY);
                                    break;
                                }
                                else {
                                    c=data_active_window;
                                    makeactive(b,0);
                                    PathName(apmsg->am_ArgList[a].wa_Lock,func_external_file,256);
                                    TackOn(func_external_file,apmsg->am_ArgList[a].wa_Name,256);
                                    dofunctionstring("*copy",NULL,NULL,NULL);
                                    makeactive(c,0);
                                }
                            }
                            else if (dopus_curgadbank &&
                                (b=gadgetfrompos(apmsg->am_MouseX,apmsg->am_MouseY))!=-1) {
                                b+=(data_gadgetrow_offset*7);
                                if (isvalidgad(&dopus_curgadbank->gadgets[b])) {
                                    PathName(apmsg->am_ArgList[a].wa_Lock,func_external_file,256);
                                    if (func_external_file[0] &&
                                        func_external_file[(strlen(func_external_file)-1)]==':' &&
                                        !apmsg->am_ArgList[a].wa_Name[0])
                                        TackOn(func_external_file,"Disk.info",256);
                                    else TackOn(func_external_file,apmsg->am_ArgList[a].wa_Name,256);
                                    if (!(CheckExist(func_external_file,NULL)))
                                        StrConcat(func_external_file,".info",256);
                                    dofunctionstring(dopus_curgadbank->gadgets[b].function,
                                        dopus_curgadbank->gadgets[b].name,
                                        NULL,(struct dopusfuncpar *)&dopus_curgadbank->gadgets[b].which);
                                }
                            }
                            else if (apmsg->am_MouseY<scrdata_yoffset+scrdata_status_height) {
                                if (apmsg->am_ArgList[a].wa_Name[0]) {
                                    char pathbuf[256];

                                    PathName(apmsg->am_ArgList[a].wa_Lock,pathbuf,256);
                                    strcpy(func_external_file,pathbuf);
                                    TackOn(func_external_file,apmsg->am_ArgList[a].wa_Name,256);
                                    ftype_doubleclick(pathbuf,apmsg->am_ArgList[a].wa_Name,0);
                                    unbusy();
                                }
                            }
                        }
                    }
                    func_external_file[0]=0;
                }
                ReplyMsg((struct Message *)apmsg);
            }
        }
        if (wmes&(1<<count_port->mp_SigBit)) {
            struct NotifyMessage *note;
            int got=0;

            while ((note=(struct NotifyMessage *)GetMsg(count_port))) {
                if (/*system_version2 &&*/ config->dynamicflags&UPDATE_NOTIFY) {
                    a=note->nm_NReq->nr_UserData;
                    ReplyMsg((struct Message *)note);
                    if (!(got&(1<<a))) {
                        got|=1<<a;

                        if (a==0 || a==1) {
                            if (!(config->dirflags&DIRFLAGS_REREADOLD) ||
                                IntuitionBase->ActiveWindow==Window) {
                                struct DirWindowPars notifypars;

                                notifypars.reselection_list=NULL;
                                makereselect(&notifypars,a);
                                startgetdir(a,SGDFLAGS_CANMOVEEMPTY);
                                doreselect(&notifypars,0);
                                makereselect(&notifypars,-1);
                            }
                        }
                    }
                }
                else ReplyMsg((struct Message *)note);
            }
        }
        if (wmes & (1 << snm_port->mp_SigBit))
         {
          BOOL do_iconify;

          while (snm = (struct ScreenNotifyMessage *) GetMsg(snm_port))
           {
            do_iconify = FALSE;
            if (snm->snm_Type == SCREENNOTIFY_TYPE_WORKBENCH)
             {
              if (snm->snm_Value == FALSE) /* Workbench close notification */
               {
                if (! status_iconified) if (config->screenmode == MODE_WORKBENCHUSE) do_iconify = TRUE;
               }
             }
            if (do_iconify) internal_function(FUNC_SCREENNOTIFY,0,NULL,NULL);
            else ReplyMsg((struct Message *) snm);
           }
         }
        while (getintuimsg()) {
            x=IMsg->MouseX;
            y=IMsg->MouseY;
            time_current_sec=IMsg->Seconds;
            time_current_micro=IMsg->Micros;
            class=IMsg->Class;
            code=IMsg->Code;
            qual=IMsg->Qualifier;
            if (class==IDCMP_GADGETUP || class==IDCMP_GADGETDOWN) {
                gad=(struct Gadget *) IMsg->IAddress;
                gadgetid=gad->GadgetID;
            }
            ReplyMsg((struct Message *) IMsg);
            /* PORT (13/11/26): battito -> fumetto; ogni altro messaggio lo
               chiude e spegne i battiti prima di eseguire qualsiasi cosa */
            if (class==IDCMP_INTUITICKS) {
#ifdef DOpus_DIAG
                {
                    static ULONG battiti=0;
                    char db[40];
                    if (!(++battiti%50)) {        /* ~5 s: segno di vita su disco */
                        lsprintf(db,"battito %ld",battiti);
                        diagmark(db);
                    }
                    else diagvis("fumetto_tick");
                }
#endif
                if (!Window->FirstRequest) fumetto_tick();
                continue;
            }
#ifdef DOpus_DIAG
            {
                char db[40];
                lsprintf(db,"msg %08lx %04lx",(ULONG)class,(ULONG)code);
                diagmark(db);
            }
#endif
            fumetto_ferma(1);
            if (Window->FirstRequest) continue;

            function=status_haveaborted=0;
            switch (class) {
                case IDCMP_ACTIVEWINDOW:
                    for (a=0;a<2;a++) check_old_buffer(a);
                    break;

                case IDCMP_NEWSIZE:
                    /* PORT 1.1 (25/11/26): ogni NEWSIZE rifaceva TUTTO (SetUp:
                       cancella e ridisegna la finestra). Sul 3.9 arriva anche
                       quando la finestra si SPOSTA soltanto, e durante un
                       ridimensionamento ne arrivano a raffica: si vedeva la GUI
                       lampeggiare piu' volte (segnalazione utente). Ora:
                       - stessa misura di prima = solo spostata: niente SetUp;
                       - misura che cambia: si aspetta che smetta di cambiare,
                         si buttano i NEWSIZE in coda e si ridisegna UNA volta. */
                    {
                        extern WORD dopus_disegno_w,dopus_disegno_h;
                        WORD w=Window->Width,h=Window->Height;
                        int fermo=0,giri=0;

                        if (w==dopus_disegno_w && h==dopus_disegno_h) {
                            dtrace("NEWSIZE: stessa misura, solo spostata\n");
                            break;
                        }
                        /* PORT 1.1: qui si aspettava che la misura smettesse di
                           cambiare (Delay(2) a giri): con il trascinamento a
                           contorno arriva UN solo NEWSIZE al rilascio, quindi
                           l'attesa era solo ritardo ("ridisegno piu' lento",
                           utente 25/11). Tolta; restano i NEWSIZE in coda buttati. */
                        (void)fermo; (void)giri; (void)w; (void)h;
                        {
                            struct Node *n,*nn;
                            Forbid();
                            for (n=Window->UserPort->mp_MsgList.lh_Head;(nn=n->ln_Succ);n=nn) {
                                if (((struct IntuiMessage *)n)->Class==IDCMP_NEWSIZE) {
                                    Remove(n);
                                    ReplyMsg((struct Message *)n);
                                }
                            }
                            Permit();
                        }
                        dtracehex("NEWSIZE: ridisegno una volta, w",(ULONG)Window->Width);
                    }
                    config->scr_winw=Window->Width;
                    config->scr_winh=Window->Height;
                    if (!MainScreen) {
                        config->scrw=config->scr_winw;
                        config->scrh=config->scr_winh;
                    }
                    config->screenflags&=~(SCRFLAGS_DEFWIDTH|SCRFLAGS_DEFHEIGHT);
                    remclock();
                    { extern int dopus_da_newsize; dopus_da_newsize=1; }
                    SetUp(0);
                    dostatustext(str_last_statustext);
                    break;

                case IDCMP_CLOSEWINDOW:
                    busy();
                    /* PORT (13/11/26, da 4.17): opzione "non chiedere prima di uscire" */
                    if (config->generalflags&GENERAL_FORCEQUIT) a=1;
                    else a=simplerequest(globstring[STR_REALLY_QUIT],
                        globstring[STR_QUIT],str_cancelstring,globstring[STR_ICONIFY],NULL);
                    if (a) {
                        if (a==2) function=FUNC_ICONIFY;
                        else {
                            function=FUNC_QUIT;
                            rexx_argcount=1;
                            strcpy(rexx_args[0],"force");
                        }
                    }
                    unbusy();
                    break;

                case IDCMP_DISKREMOVED:
                    setupchangestate();
                    break;

                case IDCMP_DISKINSERTED:
                    old_change_state=disk_change_state;
                    setupchangestate();
                    if (config->dirflags&DIRFLAGS_AUTODISKC) {
                        if (IntuitionBase->ActiveWindow==Window || !(status_flags&STATUS_IANSCRAP)) {
                            c=0;
                            for (a=0;a<4;a++) {
                                if ((old_change_state&(1<<a))!=(disk_change_state&(1<<a))) {
                                    lsprintf(buf,"DF%ld:",a);
                                    lsprintf(buf2,"PC%ld:",a);
                                    for (b=0;b<2;b++) {
                                        if ((Stricmp(dopus_curwin[b]->realdevice,buf)==0) ||
                                            (Stricmp(dopus_curwin[b]->realdevice,buf2)==0)) {
                                            identify_and_load(b,a);
                                            c=1;
                                        }
                                    }
                                }
                                if (c) break;
                            }
                            if (c) break;
                        }
                    }
                    if (IntuitionBase->ActiveWindow==Window) {
                        if (config->dirflags&DIRFLAGS_AUTODISKL) {
                            for (a=0;a<4;a++) {
                                if ((old_change_state&(1<<a))!=(disk_change_state&(1<<a)) &&
                                    identify_and_load(-1,a)) {
                                    lsprintf(buf,globstring[STR_NEW_DISK_INSERTED],a);
                                    if ((b=simplerequest(buf,globstring[STR_LEFT_WINDOW],
                                        str_cancelstring,globstring[STR_RIGHT_WINDOW],NULL))) {
                                        identify_and_load(b-1,a);
                                    }
                                }
                            }
                        }
                    }
                    break;

                case IDCMP_RAWKEY:
                    code&=0x7f;
                    /* PORT (13/11/26): gli scatti della rotellina (NewMouse
                       0x7A..0x7D) sono tasti virtuali: nella mappa della
                       tastiera non risultano mai premuti e il controllo qui
                       sotto li scartava SEMPRE (per questo la rotellina sui
                       drive non faceva nulla). Si gestiscono subito: sopra
                       drive e pulsanti li usa DOpus; sulle liste no, perche'
                       il driver della rotellina del sistema muove gia' la
                       barra di scorrimento sotto il puntatore (scorrerebbero
                       il doppio). */
                    if (code==NM_WHEEL_UP || code==NM_WHEEL_DOWN) {
                        int dir=(code==NM_WHEEL_UP)?-1:1;

                        if (scr_gadget_rows && y>=scrdata_gadget_ypos &&
                            y<scrdata_gadget_ypos+(scr_gadget_rows*scrdata_gadget_height)) {
                            if (x>=scrdata_gadget_offset && x<scrdata_gadget_xpos) ruota_drive(dir);
                            else ruota_bancate(dir);
                        }
                        break;
                    }
                    if (code==NM_WHEEL_LEFT || code==NM_WHEEL_RIGHT) break;
                    readkeys(var_key_matrix);
                    a=code/8; b=code-(a*8);
                    if (!(var_key_matrix[a]&(1<<b))) {
                        flushidcmp();
                        break;
                    }
                    qual&=VALID_QUALIFIERS;
                    bank=dopus_firstgadbank;
                    while (bank) {
                        for (a=0;a<GADCOUNT;a++) {
                            if (check_key_press((struct dopusfunction *)&bank->gadgets[a],code,qual)) {
                                dofunctionstring(bank->gadgets[a].function,bank->gadgets[a].name,
                                    NULL,(struct dopusfuncpar *)&bank->gadgets[a].which);
                                goto foobarbaz;
                            }
                        }
                        bank=bank->next;
                    }
                    for (a=0;a<MENUCOUNT;a++) {
                        if (check_key_press((struct dopusfunction *)&config->menu[a],code,qual)) {
                            dofunctionstring(config->menu[a].function,config->menu[a].name,
                                NULL,(struct dopusfuncpar *)&config->menu[a].which);
                            goto foobarbaz;
                        }
                    }
                    for (a=0;a<USEDRIVECOUNT;a++) {
                        if (check_key_press(&config->drive[a],code,qual)) {
                            strcpy(str_pathbuffer[data_active_window],config->drive[a].function);
                            startgetdir(data_active_window,SGDFLAGS_CANMOVEEMPTY);
                            goto foobarbaz;
                        }
                    }
                    if (qual&(IEQUALIFIER_RCOMMAND|IEQUALIFIER_LCOMMAND)) {
                        switch (code) {
                            case 0x13: function=FUNC_RESELECT; break;
                            case 0x20: function=FUNC_AREXX; break;
                            case 0x21: function=FUNC_SELECT; break;
                            case 0x35: function=FUNC_BUFFERLIST; break;
                            case 0x40:
                                if (qual&IEQUALIFIER_LCOMMAND) findfirstsel(data_active_window,ENTRY_FILE);
                                else findfirstsel(data_active_window,ENTRY_DIRECTORY);
                                break;
                        }
                    }
                    /* PORT 1.1.1 (idea 4.20): tasti del cursore e DirectoryOpus.opts.
                       Vengono DOPO i tasti dell'utente; i tasti non legati
                       (sinistra/destra, Help, lettere...) fanno come prima. */
                    else if (kb_tasto(code,qual,&function)) ;
                    else {
                        switch (code) {
                            case CURSOR_UP:
                            case NM_WHEEL_UP:
                                if (dopus_curwin[data_active_window]->total<scrdata_dispwin_lines) break;
                                if (qual&(IEQUALIFIER_CONTROL|IEQUALIFIER_ANYSHIFT)) {
                                    if (qual&IEQUALIFIER_CONTROL) dopus_curwin[data_active_window]->offset=0;
                                    else {
                                        dopus_curwin[data_active_window]->offset-=scrdata_dispwin_lines;
                                        if (dopus_curwin[data_active_window]->offset<0)
                                            dopus_curwin[data_active_window]->offset=0;
                                    }
                                    fixvertprop(data_active_window);
                                    displaydir(data_active_window);
                                    break;
                                }
                                verticalscroll(data_active_window,-1);
                                break;
                            case CURSOR_DOWN:
                            case NM_WHEEL_DOWN:
                                if (dopus_curwin[data_active_window]->total<scrdata_dispwin_lines) break;
                                if (qual&(IEQUALIFIER_CONTROL|IEQUALIFIER_ANYSHIFT)) {
                                    if (qual&IEQUALIFIER_CONTROL)
                                        dopus_curwin[data_active_window]->offset=dopus_curwin[data_active_window]->total-scrdata_dispwin_lines;
                                    else {
                                        dopus_curwin[data_active_window]->offset+=scrdata_dispwin_lines;
                                        if (dopus_curwin[data_active_window]->offset>dopus_curwin[data_active_window]->total-scrdata_dispwin_lines)
                                            dopus_curwin[data_active_window]->offset=dopus_curwin[data_active_window]->total-scrdata_dispwin_lines;
                                    }
                                    fixvertprop(data_active_window);
                                    displaydir(data_active_window);
                                    break;
                                }
                                verticalscroll(data_active_window,1);
                                break;
                            case CURSOR_LEFT:
                            case NM_WHEEL_LEFT:
                                if (qual&(IEQUALIFIER_LALT|IEQUALIFIER_RALT)) {
                                    incrementbuf(data_active_window,-1,1);
                                    break;
                                }
                                if (dopus_curwin[data_active_window]->total==0) break;
                                if (qual&(IEQUALIFIER_CONTROL|IEQUALIFIER_ANYSHIFT)) {
                                    if (qual&IEQUALIFIER_CONTROL) dopus_curwin[data_active_window]->hoffset=0;
                                    else {
                                        dopus_curwin[data_active_window]->hoffset-=scrdata_dispwin_nchars[data_active_window];
                                        if (dopus_curwin[data_active_window]->hoffset<0) dopus_curwin[data_active_window]->hoffset=0;
                                    }
                                    refreshwindow(data_active_window,1);
                                    break;
                                }
                                horizontalscroll(data_active_window,-1);
                                break;
                            case CURSOR_RIGHT:
                            case NM_WHEEL_RIGHT:
                                if (qual&(IEQUALIFIER_LALT|IEQUALIFIER_RALT)) {
                                    incrementbuf(data_active_window,1,1);
                                    break;
                                }
                                if (dopus_curwin[data_active_window]->total==0) break;
                                if (qual&(IEQUALIFIER_CONTROL|IEQUALIFIER_ANYSHIFT)) {
                                    if (qual&IEQUALIFIER_CONTROL) {
                                        dopus_curwin[data_active_window]->hoffset=dopus_curwin[data_active_window]->hlen-scrdata_dispwin_nchars[data_active_window];
                                        if (dopus_curwin[data_active_window]->hoffset<0) dopus_curwin[data_active_window]->hoffset=0;
                                    }
                                    else {
                                        dopus_curwin[data_active_window]->hoffset+=scrdata_dispwin_nchars[data_active_window];
                                        if (dopus_curwin[data_active_window]->hoffset>=(dopus_curwin[data_active_window]->hlen-scrdata_dispwin_nchars[data_active_window]))
                                            dopus_curwin[data_active_window]->hoffset=dopus_curwin[data_active_window]->hlen-scrdata_dispwin_nchars[data_active_window];
                                    }
                                    refreshwindow(data_active_window,1);
                                    break;
                                }
                                horizontalscroll(data_active_window,1);
                                break;
                        }
                        switch (code) {
                            case 0x5f:
                                function=FUNC_HELP;
                                break;
                            case 0x40:
                            case 0x42:
                                makeactive(1-data_active_window,1);
                                break;
                            case 0x44:
                                if (qual&IEQUALIFIER_ANYSHIFT) function=FUNC_BUFFERLIST;
                                else if (qual&(IEQUALIFIER_LALT|IEQUALIFIER_RALT)) function=FUNC_DEVICELIST;
                                else ActivateStrGad(&path_strgadget[data_active_window],Window);
                                break;
                            case 0x0b:
                                dosizedirwindows(-60000);
                                break;
                            case 0x0c:
                                dosizedirwindows(0);
                                break;
                            case 0x0d:
                                dosizedirwindows(60000);
                                break;
                            case 0x1a:
                                goto prevgadgetbank;
                                break;
                            case 0x1b:
                                goto nextgadgetbank;
                                break;
                            default:
                                if (code<0x40 && !(qual&IEQUALIFIER_CONTROL)) {
                                    RawkeyToStr(code,qual,NULL,buf,0);
                                    ch=buf[0];
                                    if (isprint(ch)) findfirstchar(data_active_window,ch);
                                }
                            break;
                      }
                    }
                    unbusy();
foobarbaz:
                    break;

                case IDCMP_MENUPICK:
                    diagmark("1 MENUPICK");                     /* PORT: traccia */
                    dtracehex("MENU: code", (ULONG)code);
                    Window->Flags|=RMBTRAP;
                    if (!Window->MenuStrip) break;
                    if (stringgd) {
                        checkstringgads(stringgd);
                        stringgd=0;
                    }
                    if (code==MENUNULL) break;
                    menunum=menu_real_number[MENUNUM(code)];
                    num=ITEMNUM(code);
                    dtracehex("MENU: menunum", (ULONG)menunum);  /* PORT: traccia */
                    dtracehex("MENU: num", (ULONG)num);
                    item=menu_menus[menunum].FirstItem;
                    for (a=0,itemnum=0;a<num && item;a++) {
                        if (item->Flags&ITEMTEXT) ++itemnum;
                        item=item->NextItem;
                    }
                    if (item) {
                        a=(menunum*20)+itemnum;
                        dtracehex("MENU: idx", (ULONG)a);            /* PORT: traccia */
                        dtracehex("MENU: funcptr", (ULONG)config->menu[a].function);
                        if (!isvalidgad(&config->menu[a])) {
                            dtrace("MENU: gadget non valido\n");
                            break;
                        }
                        diagmark("2 DOFUNC");                      /* PORT: traccia */
                        dtrace("MENU: chiamo dofunctionstring\n");
                        dofunctionstring(config->menu[a].function,config->menu[a].name,
                            NULL,(struct dopusfuncpar *)&config->menu[a].which);
                        dtrace("MENU: tornato da dofunctionstring\n");
                        diagmark("3 MENU FINE");                    /* PORT: traccia */
                    }
                    break;
                case IDCMP_GADGETDOWN:
                    if (stringgd) {
                        checkstringgads(stringgd);
                        stringgd=0;
                    }
                    switch (gadgetid) {
                        case SCRGAD_MOVEUP1:
                        case SCRGAD_MOVEDOWN1:
                        case SCRGAD_MOVEUP2:
                        case SCRGAD_MOVEDOWN2:
                            if (gadgetid==SCRGAD_MOVEUP1 || gadgetid==SCRGAD_MOVEUP2) dir=-1;
                            else dir=1;
                            if (gadgetid==SCRGAD_MOVEUP1 || gadgetid==SCRGAD_MOVEDOWN1) win=0;
                            else win=1;
                            if (config->generalflags&GENERAL_ACTIVATE) makeactive(win,0);
                            verticalscroll(win,dir);
                            Delay(5);
                            while (!getintuimsg())
                                if (gad->Flags&SELECTED) verticalscroll(win,dir);
                            ReplyMsg((struct Message *) IMsg);
                            break;

                        case SCRGAD_MOVELEFT1:
                        case SCRGAD_MOVERIGHT1:
                        case SCRGAD_MOVELEFT2:
                        case SCRGAD_MOVERIGHT2:
                            if (gadgetid==SCRGAD_MOVELEFT1 || gadgetid==SCRGAD_MOVELEFT2) dir=-1;
                            else dir=1;
                            if (gadgetid==SCRGAD_MOVELEFT1 || gadgetid==SCRGAD_MOVERIGHT1) win=0;
                            else win=1;
                            if (config->generalflags&GENERAL_ACTIVATE) makeactive(win,0);
                            horizontalscroll(win,dir);
                            Delay(5);
                            while (!getintuimsg())
                                if (gad->Flags&SELECTED) horizontalscroll(win,dir);
                            ReplyMsg((struct Message *) IMsg);
                            break;

                        case SCRGAD_LEFTPROP:
                        case SCRGAD_RIGHTPROP:
                            if (gadgetid==SCRGAD_LEFTPROP) a=0;
                            else a=1;
                            if (config->generalflags&GENERAL_ACTIVATE) makeactive(a,0);
                            doposprop(a);
                            FOREVER {
                                Wait(1<<Window->UserPort->mp_SigBit);
                                class=0;
                                while (getintuimsg()) {
                                    class=IMsg->Class;
                                    ReplyMsg((struct Message *) IMsg);
                                    if (class==IDCMP_MOUSEMOVE) doposprop(a);
                                    else if (class==IDCMP_GADGETUP) break;
                                }
                                if (class==IDCMP_GADGETUP) break;
                            }
                            dopus_curwin[a]->offset=-1;
                            doposprop(a);
                            break;

                        case SCRGAD_LEFTHPROP:
                        case SCRGAD_RIGHTHPROP:
                            if (gadgetid==SCRGAD_LEFTHPROP) a=0;
                            else a=1;
                            if (config->generalflags&GENERAL_ACTIVATE) makeactive(a,0);
                            doposhprop(a);
                            FOREVER {
                                Wait(1<<Window->UserPort->mp_SigBit);
                                class=0;
                                while (getintuimsg()) {
                                    class=IMsg->Class;
                                    ReplyMsg((struct Message *) IMsg);
                                    if (class==IDCMP_MOUSEMOVE) doposhprop(a);
                                    else if (class==IDCMP_GADGETUP) break;
                                }
                                if (class==IDCMP_GADGETUP) break;
                            }
                            dopus_curwin[a]->hoffset=-1;
                            doposhprop(a);
                            break;

                        case SCRGAD_DRIVEPROP:
                            if (config->generalscreenflags&SCR_GENERAL_GADSLIDERS) {
                                doposdriveprop();
                                FOREVER {
                                    Wait(1<<Window->UserPort->mp_SigBit);
                                    class=0;
                                    while (getintuimsg()) {
                                        class=IMsg->Class;
                                        ReplyMsg((struct Message *) IMsg);
                                        if (class==IDCMP_MOUSEMOVE) doposdriveprop();
                                        else if (class==IDCMP_GADGETUP) break;
                                    }
                                    if (class==IDCMP_GADGETUP) break;
                                }
                                doposdriveprop();
                            }
                            break;

                        case SCRGAD_GADGETPROP:
                            if (config->generalscreenflags&SCR_GENERAL_GADSLIDERS) {
                                FOREVER {
                                    doposgadgetprop(0);
                                    if (getintuimsg()) {
                                        class=IMsg->Class;
                                        ReplyMsg((struct Message *) IMsg);
                                        if (class==IDCMP_MOUSEMOVE) continue;
                                        else if (class==IDCMP_GADGETUP) break;
                                    }
                                    Wait(1<<Window->UserPort->mp_SigBit);
                                }
                                doposgadgetprop(1);
                            }
                            break;

                        case SCRGAD_LEFTSTRING:
                        case SCRGAD_RIGHTSTRING:
                            stringgd=gadgetid+1;
                            break;
                    }
                    break;

                case IDCMP_GADGETUP:
                    if (stringgd) {
                        if (gadgetid!=SCRGAD_LEFTSTRING && gadgetid!=SCRGAD_RIGHTSTRING)
                            checkstringgads(stringgd);
                        stringgd=0;
                    }
                    if (gadgetid>=MAIN_GAD_BASE && gadgetid<MAIN_GAD_BASE+GADCOUNT) {
                        a=(gadgetid-MAIN_GAD_BASE)+(data_gadgetrow_offset*7);
                        if (!dopus_curgadbank || !(isvalidgad(&dopus_curgadbank->gadgets[a]))) break;
                        dofunctionstring(dopus_curgadbank->gadgets[a].function,
                            dopus_curgadbank->gadgets[a].name,
                            NULL,(struct dopusfuncpar *)&dopus_curgadbank->gadgets[a].which);
                        break;
                    }
                    switch (gadgetid) {
                        case SCRGAD_LEFTSTRING:
                        case SCRGAD_RIGHTSTRING:
                            if (code==0x5f) do_path_completion(gadgetid,qual);
                            else if (code==0x45) cursore_path_esc(gadgetid);   /* PORT 1.1.1: Esc */
                            else if (code!=0x9) {
                                makeactive(gadgetid,0);
                                startgetdir(gadgetid,SGDFLAGS_CANMOVEEMPTY);
                            }
                            break;

                        case SCRGAD_BUFFERLEFT1:
                            incrementbuf(0,-1,1);
                            break;

                        case SCRGAD_BUFFERRIGHT1:
                            incrementbuf(0,1,1);
                            break;

                        case SCRGAD_BUFFERLEFT2:
                            incrementbuf(1,-1,1);
                            break;

                        case SCRGAD_BUFFERRIGHT2:
                            incrementbuf(1,1,1);
                            break;

                        case FUNC_PARENT1:
                            makeactive(0,0);
                            function=FUNC_PARENT;
                            break;

                        case FUNC_PARENT2:
                            makeactive(1,0);
                            function=FUNC_PARENT;
                            break;

                        case SCRGAD_TINYFILTER:
                            if (status_flags&STATUS_HELP) {
                                dohelp(NULL,"*Filter",0,0,NULL);
                                screen_gadgets[SCRGAD_TINYFILTER].Flags^=GFLG_SELECTED;
                                dolittlegads(&screen_gadgets[SCRGAD_TINYFILTER],&globstring[STR_TINY_BUTTONS][6],1);
                            }
                            else if (screen_gadgets[SCRGAD_TINYFILTER].Flags&GFLG_SELECTED) {
                                busy();
                                if (!(whatsit(globstring[STR_ENTER_FILTER],40,str_filter,NULL)) ||
                                    !str_filter[0]) {
                                    screen_gadgets[SCRGAD_TINYFILTER].Flags&=~GFLG_SELECTED;
                                    dolittlegads(&screen_gadgets[SCRGAD_TINYFILTER],&globstring[STR_TINY_BUTTONS][6],1);
                                    str_filter_parsed[0]=0;
                                }
                                else LParsePatternI(str_filter,str_filter_parsed);
                                unbusy();
                            }
                            else str_filter_parsed[0]=0;
                            break;

                        default:
                            function=gadgetid;
                            if (function==FUNC_QUIT && status_flags&STATUS_IANSCRAP) {
                                rexx_argcount=1;
                                strcpy(rexx_args[0],"force");
                            }
                            break;
                    }
                    break;

                case IDCMP_MOUSEBUTTONS:
                    if (stringgd) {
                        checkstringgads(stringgd);
                        stringgd=0;
                    }
                    /* PORT (13/11/26, da 4.17): opzione "clic centrale sceglie la
                       lista": il tasto centrale su una lista la rende sorgente */
                    if (code==MIDDLEDOWN && (config->generalflags&GENERAL_MMBSELECTS)) {
                        if ((a=isinwindow(x,y))>-1 && a!=data_active_window) makeactive(a,0);
                        break;
                    }
                    if (code==SELECTDOWN) {
                        if (y>=scrdata_diskname_ypos && y<scrdata_diskname_ypos+scrdata_diskname_height) {
                            a=(x<scrdata_dispwin_center)?0:1;
                            if (data_active_window==1-a) {
                                if (DoubleClick(time_previous_sec,time_previous_micro,
                                    time_current_sec,time_current_micro)) {
                                    copydirwin(dopus_curwin[1-a],dopus_curwin[a],a);
                                }
                                makeactive(a,1);
                            }
                            else {
                                if (DoubleClick(time_previous_sec,time_previous_micro,
                                    time_current_sec,time_current_micro)) {
                                    busy();
                                    if (str_pathbuffer[data_active_window][0] &&
                                        do_parent_multi(str_pathbuffer[data_active_window]))
                                        startgetdir(data_active_window,SGDFLAGS_CANMOVEEMPTY|SGDFLAGS_CANCHECKBUFS);
                                    unbusy();
                                }
                                time_previous_sec=time_current_sec;
                                time_previous_micro=time_current_micro;
                            }
                            checksize(a);
                            break;
                        }
                        else if (x>scrdata_dispwin_center-3 && x<scrdata_dispwin_center+2 &&
                            y>=scrdata_dispwin_ypos && y<scrdata_dispwin_height+scrdata_dispwin_ypos) {
                            dosizedirwindows(65536);
                        }
                        else if ((a=isinwindow(x,y))!=-1 && (qual&IEQUALIFIER_CONTROL) &&
                                 colonne_trascina(a,x)) {
                            /* PORT 1.1 (25/11/26): Ctrl+trascina = larghezza colonna */
                        }
                        else if ((a=isinwindow(x,y))!=-1) {
                            /* PORT 1.1 (25/11/26, idea utente): TRE CLIC RAPIDI nella
                               zona vuota di una lista (sotto l'ultimo file) =
                               rileggi quella cartella, come Rescan. Ogni clic entro
                               il tempo del doppio clic delle Preferenze, tutti nella
                               stessa lista e tutti sul vuoto. Non per la lista dei
                               dischi, le liste speciali e gli archivi. */
                            static int tc_n=0,tc_win=-1;
                            static ULONG tc_s=0,tc_m=0;
                            struct DirectoryWindow *dw=dopus_curwin[a];
                            int riga=(y-scrdata_dirwin_ypos[a])/scrdata_font_ysize;
                            int vuoto=(riga>=0 && dw->offset+riga>=dw->total && dw->directory[0] &&
                                !(dw->flags&DWF_ARCHIVE) &&
                                !(dw->firstentry && (dw->firstentry->type==ENTRY_CUSTOM ||
                                                     dw->firstentry->type==ENTRY_DEVICE)));

                            if (vuoto) {
                                if (tc_win==a && tc_n>0 &&
                                    DoubleClick(tc_s,tc_m,time_current_sec,time_current_micro)) tc_n++;
                                else tc_n=1;
                                tc_win=a; tc_s=time_current_sec; tc_m=time_current_micro;
                            }
                            else tc_n=0;

                            if (vuoto && tc_n>=3) {
                                struct DirWindowPars rescanpars;

                                tc_n=0;
                                dtrace("TRIPLO CLIC: rileggo la cartella\n");
                                rescanpars.reselection_list=NULL;
                                makereselect(&rescanpars,a);
                                startgetdir(a,0);
                                doreselect(&rescanpars,0);
                                makereselect(&rescanpars,-1);
                            }
                            else { dopus_clic_qual=qual; doselection(a,TRUE); }   /* PORT 1.1: Ctrl+doppio clic */
                        }
                        else if (x>=scrdata_xoffset && x<scrdata_xoffset+scrdata_clock_width &&
                            y>scrdata_clock_ypos-3) {
nextgadgetbank:
                            if ((data_gadgetrow_offset+=scr_gadget_rows)>=6) {
                                data_gadgetrow_offset=0;
                                bank=dopus_curgadbank;
                                if (dopus_curgadbank && dopus_curgadbank->next)
                                    dopus_curgadbank=dopus_curgadbank->next;
                                else dopus_curgadbank=dopus_firstgadbank;
                                if (bank!=dopus_curgadbank || scr_gadget_rows<6) drawgadgets(0,0);
                            }
                            else drawgadgets(0,0);
                            fixgadgetprop();
                        }
                    }
                    else if (code==MENUDOWN) {
                        if ((a=DoRMBGadget(mainrmbgads,Window))>-1) {
                            if (a==FUNC_ROOT) {
                                if (x<scrdata_xoffset+3) makeactive(0,0);
                                else makeactive(1,0);
                            }
                            function=a;
                        }
                        else if (y<scrdata_diskname_ypos ||
                            y>scrdata_yoffset+scrdata_height ||
                            x<scrdata_xoffset ||
                            x>scrdata_xoffset+scrdata_width)
                              quickfixmenus();

                        else if (y>=scrdata_diskname_ypos && y<=scrdata_dispwin_ypos) {  /* diskname bar */
                            if (x<scrdata_dispwin_center) a=1;
                            else a=0;
                            if (data_active_window==a) {
                                if (DoubleClick(time_previous_sec,time_previous_micro,
                                    time_current_sec,time_current_micro)) {
                                    swapdirwin();
                                    time_previous_sec=0;
                                }
                                makeactive(1-a,1);
                            }
                            else {
                                time_previous_sec=time_current_sec;
                                time_previous_micro=time_current_micro;
                                if (/*(dopus_curwin[1-a] != dopus_specialwin[1-a]) &&*/ dopus_curwin[1-a]->directory[0] && sortmenu)
                                 {
                                  struct DirWindowPars rescanpars;
                                  struct Hook MenuHandler;
                                  ULONG sortorder;         // Holds the current sort order
                                  long r;
                                  BOOL changed = FALSE;
                                  char newsort;

                                  MenuHandler.h_Entry = (HOOKFUNC) MenuHandlerFunc;
                                  MenuHandler.h_Data  = &sortorder;

                                  for (r = DISPLAY_NAME; r <= DISPLAY_NETPROT; r++)
                                    PM_SetItemAttrs(PM_FindItem(sortmenu,1+r),PM_Checked,config->sortmethod[1-a] == r,TAG_END);

                                  PM_SetItemAttrs(PM_FindItem(sortmenu,10),PM_Checked,config->sortflags&(a?SORT_LREVERSE:SORT_RREVERSE),TAG_END);
                                  PM_SetItemAttrs(PM_FindItem(sortmenu,100),PM_Checked,( ( config->listerdisplayflags[1-a] & SIZE_KMG ) == SIZE_KMG ? TRUE : FALSE ),TAG_END); // HUX
                                  for (r = 0; r < 4; r++)   /* PORT (13/11/26): modo dei nomi */
                                    PM_SetItemAttrs((struct PopupMenu *)PM_FindItem(sortmenu,200+r),PM_Checked,SORT_NAMEMODE(config->sortflags)==r,TAG_END);

                                  sortorder = (config->sortmethod[1-a] + 1) + ((config->sortflags & (a?SORT_LREVERSE:SORT_RREVERSE)) ? sbReverse : 0) ;
                                  sortorder |= (ULONG)(SORT_NAMEMODE(config->sortflags)+1)<<24;

                                  PM_OpenPopupMenu(Window, PM_Menu, sortmenu,
                                                           PM_MenuHandler, &MenuHandler,
                                                           PM_ForceFont, scr_font[FONT_MENUS],
                                                           TAG_END);
//kprintf("%lx new\n",sortorder);
/*
                                  if (PM_ItemChecked(sortmenu,1)) r = DISPLAY_NAME;
                                  else if (PM_ItemChecked(sortmenu,2)) r = DISPLAY_SIZE;
                                  else if (PM_ItemChecked(sortmenu,3)) r = DISPLAY_PROTECT;
                                  else if (PM_ItemChecked(sortmenu,4)) r = DISPLAY_DATE;
                                  else if (PM_ItemChecked(sortmenu,5)) r = DISPLAY_COMMENT;
                                  else if (PM_ItemChecked(sortmenu,6)) r = DISPLAY_FILETYPE;
                                  else if (PM_ItemChecked(sortmenu,7)) r = DISPLAY_OWNER;
                                  else if (PM_ItemChecked(sortmenu,8)) r = DISPLAY_GROUP;
                                  else r = DISPLAY_NETPROT;*/
                                  if (config->sortmethod[1-a] != ((sortorder&0xFFFF) - 1))
                                   {
                                    config->sortmethod[1-a] = (sortorder&0xFFFF)-1;
                                    changed = TRUE;
                                   }
//                                  r = PM_ItemChecked(sortmenu,10) ? ~0 : 0;
                                  r = (sortorder & sbReverse) ? ~0 : 0;
                                  /* PORT (13/11/26): si cambia SOLO il bit "inverso" di
                                     questa lista; prima si riscriveva tutto sortflags
                                     (avrebbe cancellato il modo dei nomi) */
                                  newsort = (config->sortflags & ~(a?SORT_LREVERSE:SORT_RREVERSE)) |
                                            ((a?SORT_LREVERSE:SORT_RREVERSE) & r);
                                  if (config->sortflags != newsort)
                                   {
                                    config->sortflags = newsort;
                                    changed = TRUE;
                                   }
                                  {   /* PORT (13/11/26): modo dei nomi, vale per tutte e due */
                                    int modo = ((sortorder>>24)&0xF);
                                    if (modo>=1 && modo<=4 && (modo-1)!=SORT_NAMEMODE(config->sortflags)) {
                                      config->sortflags = (config->sortflags & ~SORT_NAMEMASK) |
                                                          ((modo-1)<<SORT_BITPOS);
                                      changed = TRUE;
                                      if (dopus_curwin[a]->directory[0]) {   /* anche l'altra lista */
                                        struct DirWindowPars altrepars;
                                        altrepars.reselection_list=NULL;
                                        makereselect(&altrepars,a);
                                        startgetdir(a,0);
                                        doreselect(&altrepars,0);
                                        makereselect(&altrepars,-1);
                                      }
                                    }
                                  }
/*                                    config->sortflags &= ~(a?SORT_LREVERSE:SORT_RREVERSE);
                                  config->sortflags |= (a?SORT_LREVERSE:SORT_RREVERSE) & r;
*/
// HUX: begin
                                  r = PM_ItemChecked(sortmenu,100) ? SIZE_KMG : 0;
                                  if ( ( config->listerdisplayflags[1-a] & SIZE_KMG ) != r )
                                   {
                                    if ( r & SIZE_KMG ) config->listerdisplayflags[1-a] |= SIZE_KMG;
                                    else config->listerdisplayflags[1-a] &= ~SIZE_KMG;
// HUX: end
                                    if (! changed) refreshwindow(1-a,0);
                                   }

                                  if (changed)
                                   {
                                    rescanpars.reselection_list=NULL;
                                    makereselect(&rescanpars,1-a);
                                    startgetdir(1-a,0);
                                    doreselect(&rescanpars,0);
                                    makereselect(&rescanpars,-1);
                                   }
                                 }
                            }
                            checksize(1-a);
                        }
                        else if (x>=scrdata_xoffset && x<scrdata_xoffset+scrdata_clock_width &&
                            y>scrdata_clock_ypos-3) {
                            if (qual&IEQUALIFIER_ANYSHIFT) {
                                drawgadgets(0,GADCOUNT/2);
                                FOREVER {
                                    while (getintuimsg()) {
                                        class=IMsg->Class; code=IMsg->Code;
                                        ReplyMsg((struct Message *) IMsg);
                                        if (class==MOUSEBUTTONS && code==MENUUP) break;
                                    }
                                    if (class==MOUSEBUTTONS && code==MENUUP) break;
                                    Wait(1<<Window->UserPort->mp_SigBit);
                                }
                                drawgadgets(0,0);
                            }
                            else {
prevgadgetbank:
                                if ((data_gadgetrow_offset-=scr_gadget_rows)<0) {
                                    data_gadgetrow_offset=6-scr_gadget_rows;
                                    bank1=dopus_curgadbank;
                                    bank=dopus_firstgadbank;
                                    while (bank && bank->next && bank->next!=dopus_curgadbank) bank=bank->next;
                                    if (!bank) dopus_curgadbank=dopus_firstgadbank;
                                    else dopus_curgadbank=bank;
                                    if (bank1!=dopus_curgadbank || scr_gadget_rows<6) drawgadgets(0,0);
                                }
                                else drawgadgets(0,0);
                                fixgadgetprop();
                            }
                        }
                        else if (y>scrdata_dispwin_ypos+1 &&
                            y<scrdata_dispwin_height+scrdata_dispwin_ypos+2) {
                            /* PORT (13/11/26, da 4.17): opzione "Parent alla
                               FileMaster": il clic destro sulla lista va alla
                               cartella superiore (della lista sotto il puntatore) */
                            if (x>1 && x<scrdata_dispwin_center-13) {
                                if (config->generalflags&GENERAL_FMPARENT) {
                                    makeactive(0,0);
                                    function=FUNC_PARENT;
                                }
                                else {
                                    doselinfo(0);
                                    dormbscroll(0);
                                }
                            }
                            else if (x>scrdata_dispwin_center+12 &&
                                x<screen_gadgets[SCRGAD_RIGHTPARENT].LeftEdge) {
                                if (config->generalflags&GENERAL_FMPARENT) {
                                    makeactive(1,0);
                                    function=FUNC_PARENT;
                                }
                                else {
                                    doselinfo(1);
                                    dormbscroll(1);
                                }
                            }
                        }
                        else if (x>=scrdata_gadget_xpos && y>=scrdata_gadget_ypos &&
                            y<scrdata_gadget_ypos+(scr_gadget_rows*scrdata_gadget_height)+1 &&
                            dopus_curgadbank) {

                            if ((c=gadgetfrompos(x,y))>-1) {
                                a=c+(GADCOUNT/2)+(data_gadgetrow_offset*7);
                                if (isvalidgad(&dopus_curgadbank->gadgets[a])) {
                                    x1=scrdata_gadget_xpos+((c%7)*scrdata_gadget_width);
                                    y1=scrdata_gadget_ypos+((c/7)*scrdata_gadget_height)-1;
                                    if (!(dormbgadget(x1,y1,
                                        &dopus_curgadbank->gadgets[c+(data_gadgetrow_offset*7)],
                                        &dopus_curgadbank->gadgets[a]))) {
                                        dofunctionstring(dopus_curgadbank->gadgets[a].function,
                                            dopus_curgadbank->gadgets[a].name,NULL,
                                            (struct dopusfuncpar *)&dopus_curgadbank->gadgets[a].which);
                                    }
                                }
                            }
                        }
                    }
                    break;
            }
            if (function) internal_function(function,0,NULL,NULL);
            status_haveaborted=0;
        }
    }
    goto foreverloop;
}

struct IntuiMessage *getintuimsg()
{
    return((IMsg=(struct IntuiMessage *)GetMsg(Window->UserPort)));
}
