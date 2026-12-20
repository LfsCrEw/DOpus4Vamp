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

#include "diskop.h"

enum {
    DISKCOPY_VERIFY,
    DISKCOPY_BUMPNAMES,
    DISKCOPY_DISKCOPY,
    DISKCOPY_CANCEL,
    DISKCOPY_CHECK};

struct TagItem
    diskcopy_source_list[]={
        {RO_Type,OBJECT_LISTVIEW},
        {RO_ListViewID,0},
        {RO_Top,1},
        {RO_LeftFine,2},
        {RO_Width,10},
        {RO_Height,6},
        {RO_HeightFine,30},
        {RO_TextNum,STR_DISKCOPY_FROM},
        {RO_TextPos,TEXTPOS_ABOVE},
        {RO_HighRecess,TRUE},
        {TAG_END,0}},
    diskcopy_destination_list[]={
        {RO_Type,OBJECT_LISTVIEW},
        {RO_ListViewID,1},
        {RO_Top,1},
        {RO_Left,33},
        {RO_LeftFine,-18},
        {RO_Width,10},
        {RO_Height,6},
        {RO_HeightFine,30},
        {RO_TextNum,STR_DISKCOPY_TO},
        {RO_TextPos,TEXTPOS_ABOVE},
        {RO_HighRecess,TRUE},
        {TAG_END,0}},

    diskcopy_verify_gadget[]={
        {RO_Type,OBJECT_GADGET},
        {RO_GadgetType,GADGET_CHECK},
        {RO_GadgetID,DISKCOPY_VERIFY},
        {RO_Left,14},
        {RO_Top,4},
        {RO_TextNum,STR_FORMAT_VERIFY},
        {RO_TextPos,TEXTPOS_RIGHT},
        {RO_LeftFine,-2},
        {RO_BoolOn,TRUE},
        {TAG_END,0}},

    diskcopy_bumpnames_gadget[]={
        {RO_Type,OBJECT_GADGET},
        {RO_GadgetType,GADGET_CHECK},
        {RO_GadgetID,DISKCOPY_BUMPNAMES},
        {RO_Left,14},
        {RO_Top,6},
        {RO_TextNum,STR_BUMP_NAMES},
        {RO_TextPos,TEXTPOS_RIGHT},
        {RO_LeftFine,-2},
        {RO_BoolOn,TRUE},
        {TAG_END,0}},

    diskcopy_info_box[]={
        {RO_Type,OBJECT_BORDER},
        {RO_BorderType,BORDER_RECESSED},
        {RO_LeftFine,2},
        {RO_Top,7},
        {RO_TopFine,36},
        {RO_Width,43},
        {RO_WidthFine,-4},
        {RO_Height,1},
        {RO_HeightFine,4},
        {TAG_END,0}},

    diskcopy_diskcopy_gadget[]={
        {RO_Type,OBJECT_GADGET},
        {RO_GadgetType,GADGET_BOOLEAN},
        {RO_GadgetID,DISKCOPY_DISKCOPY},
        {RO_Top,8},
        {RO_TopFine,45},
        {RO_Width,13},
        {RO_Height,1},
        {RO_HeightFine,4},
        {RO_TextNum,STR_DISKCOPY_DISKCOPY},
        {RO_TextPos,TEXTPOS_CENTER},
        {RO_HighRecess,TRUE},
        {TAG_END,0}},

    diskcopy_check_gadget[]={
        {RO_Type,OBJECT_GADGET},
        {RO_GadgetType,GADGET_BOOLEAN},
        {RO_GadgetID,DISKCOPY_CHECK},
        {RO_Left,15},
        {RO_Top,8},
        {RO_TopFine,45},
        {RO_Width,13},
        {RO_Height,1},
        {RO_HeightFine,4},
        {RO_TextNum,STR_DISKCOPY_CHECK},
        {RO_TextPos,TEXTPOS_CENTER},
        {RO_HighRecess,TRUE},
        {TAG_END,0}},

    diskcopy_cancel_gadget[]={
        {RO_Type,OBJECT_GADGET},
        {RO_GadgetType,GADGET_BOOLEAN},
        {RO_GadgetID,DISKCOPY_CANCEL},
        {RO_Left,30},
        {RO_Top,8},
        {RO_TopFine,45},
        {RO_Width,13},
        {RO_Height,1},
        {RO_HeightFine,4},
        {RO_TextNum,STR_FORMAT_EXIT},
        {RO_TextPos,TEXTPOS_CENTER},
        {RO_HighRecess,TRUE},
        {TAG_END,0}},

    *diskcopy_gadgets[]={
        diskcopy_verify_gadget,
        diskcopy_bumpnames_gadget,
        diskcopy_diskcopy_gadget,
        diskcopy_check_gadget,
        diskcopy_cancel_gadget,
        NULL};

/* prototypes */
void show_diskcopy_info(struct RequesterBase *reqbase,Object_Border *border,char *name);
void bump_disk_name(char *disk);
unsigned char getkeyshortcut(const char *);
/* end of prototypes */

void diskop_diskcopy(vis,portname,argc,argv)
struct VisInfo *vis;
char *portname;
int argc;
char *argv[];
{
    struct RequesterBase diskcopyreq;
    struct Window *window;
    struct IntuiMessage *msg;
    Object_Border *infobox;
    struct DOpusListView *sourcelist,*destinationlist,*view;
    struct Gadget *gadlist;
    ULONG class;
    USHORT code,gadgetid;
    APTR iaddress;
    int a,b,gadcount=0,ignorechange=0;
    int source=-1,dest=-1,startverify=0,bumpnames=0,oldsel;
    int startcheck=0;
    struct DOpusRemember *destkey=NULL;
    unsigned char keys[5];

    diskcopyreq.rb_width=43;
    diskcopyreq.rb_height=9;
    diskcopyreq.rb_widthfine=16;
    diskcopyreq.rb_heightfine=61;
    diskcopyreq.rb_leftoffset=8;
    diskcopyreq.rb_topoffset=8;
    diskcopyreq.rb_flags=0;

    fill_out_req(&diskcopyreq,vis);

    diskcopyreq.rb_privateflags=0;
    diskcopyreq.rb_screenname=NULL;

    if (diskcopyreq.rb_screen && !(vis->vi_flags&VISF_BORDERS)) {
        diskcopyreq.rb_flags|=RBF_STRINGS;
        diskcopyreq.rb_title=NULL;
    }
    else {
        diskcopyreq.rb_flags|=RBF_BORDERS|RBF_CLOSEGAD|RBF_STRINGS;
        diskcopyreq.rb_title=string_table[STR_WINDOW_DISKCOPY];
    }

    diskcopyreq.rb_extend=NULL;
    diskcopyreq.rb_idcmpflags=0;
    diskcopyreq.rb_string_table=string_table;

    if (!(window=OpenRequester(&diskcopyreq)) ||
        !(gadlist=addreqgadgets(&diskcopyreq,diskcopy_gadgets,0,&gadcount)) ||
        !(infobox=(Object_Border *)
            AddRequesterObject(&diskcopyreq,diskcopy_info_box)) ||
        !(sourcelist=(struct DOpusListView *)
            AddRequesterObject(&diskcopyreq,diskcopy_source_list)) ||
        !(sourcelist->items=get_device_list(&diskcopyreq.rb_memory,NULL)) ||
        !(destinationlist=(struct DOpusListView *)
            AddRequesterObject(&diskcopyreq,diskcopy_destination_list))) {
        CloseRequester(&diskcopyreq);
        return;
    }

    fix_listview(&diskcopyreq,sourcelist);
    fix_listview(&diskcopyreq,destinationlist);

    select_device(sourcelist,NULL);
    get_env("diskcopy",gadlist,gadcount,sourcelist);

    oldsel=sourcelist->itemselected;

    for (a=0;a<argc;a++) {
        if (LStrCmpI(argv[a],"verify")==0) startverify=1;
        else if (LStrnCmpI(argv[a],"bump",4)==0) bumpnames=1;
        else if (LStrnCmpI(argv[a],"check",5)==0) startcheck=1;
        else {
            if (source==-1) {
                for (b=0;sourcelist->items[b];b++) {
                    if (LStrCmpI(argv[a],sourcelist->items[b])==0) {
                        source=b;
                        sourcelist->itemselected=b;
                        destinationlist->items=
                            get_device_list(&destkey,sourcelist->items[b]);
                        break;
                    }
                }
            }
            else if (dest==-1 && destinationlist->items) {
                for (b=0;destinationlist->items[b];b++) {
                    if (LStrCmpI(argv[a],destinationlist->items[b])==0) {
                        dest=b;
                        destinationlist->itemselected=b;
                        break;
                    }
                }
            }
        }
    }

    if (source>-1 && dest==-1) {
        LFreeRemember(&destkey);
        destinationlist->items=NULL;
        sourcelist->itemselected=oldsel;
        startverify=bumpnames=0;
    }

    if (!destinationlist->items) {
        destinationlist->items=
            get_device_list(&destkey,sourcelist->items[sourcelist->itemselected]);
        select_device(destinationlist,sourcelist->items[sourcelist->itemselected]);
        sourcelist->next=destinationlist;
        if (source==-1) get_env("diskcopy",gadlist,gadcount,sourcelist);
    }
    else sourcelist->next=destinationlist;

    if (!(AddListView(sourcelist,2))) {
        CloseRequester(&diskcopyreq);
        LFreeRemember(&destkey);
        return;
    }
    show_sel_item(sourcelist);

    if (startverify) gadlist->Flags|=GFLG_SELECTED;
    else if (dest>-1) gadlist->Flags&=~GFLG_SELECTED;

    if (bumpnames) gadlist->NextGadget->Flags|=GFLG_SELECTED;
    else if (dest>-1) gadlist->NextGadget->Flags&=~GFLG_SELECTED;

    keys[0] = getkeyshortcut(string_table[STR_FORMAT_VERIFY]);
    keys[1] = getkeyshortcut(string_table[STR_BUMP_NAMES]);
    keys[2] = getkeyshortcut(string_table[STR_DISKCOPY_DISKCOPY]);
    keys[3] = getkeyshortcut(string_table[STR_DISKCOPY_CHECK]);
    keys[4] = getkeyshortcut(string_table[STR_FORMAT_EXIT]);

    RefreshRequesterObject(&diskcopyreq,NULL);
    RefreshGList(gadlist,window,NULL,gadcount);
    show_diskcopy_info(&diskcopyreq,infobox,sourcelist->items[sourcelist->itemselected]);

    if (dest>-1) {
        if (do_diskcopy(&diskcopyreq,
            infobox,
            sourcelist->items[sourcelist->itemselected],
            destinationlist->items[destinationlist->itemselected],
            (gadlist->Flags&GFLG_SELECTED),
            (gadlist->NextGadget->Flags&GFLG_SELECTED),
            startcheck)) {
            dopus_message(DOPUSMSG_UPDATEDRIVE,
                (APTR)destinationlist->items[destinationlist->itemselected],
                portname);
        }
        RemoveListView(sourcelist,2);
        CloseRequester(&diskcopyreq);
        LFreeRemember(&destkey);
        return;
    }

    FOREVER {
        while (msg=(struct IntuiMessage *)GetMsg(window->UserPort)) {
            if ((view=(struct DOpusListView *)ListViewIDCMP(sourcelist,msg))==
                (struct DOpusListView *)-1) {
                class=msg->Class; code=msg->Code;
                iaddress=msg->IAddress;
                ReplyMsg((struct Message *)msg);

                switch (class) {
                    case IDCMP_DISKINSERTED:
                    case IDCMP_DISKREMOVED:
                        if (ignorechange) ignorechange=0;
                        else {
                            show_diskcopy_info(&diskcopyreq,
                                infobox,
                                sourcelist->items[sourcelist->itemselected]);
                        }
                        break;

                    case IDCMP_VANILLAKEY:  
                        code=LToLower(code);
                        if (code == keys[0]) {
                                gadlist->Flags^=GFLG_SELECTED;
                                RefreshGList(gadlist,window,NULL,1);
                        }
                        else if (code == keys[1]) {
                                gadlist->NextGadget->Flags^=GFLG_SELECTED;
                                RefreshGList(gadlist,window,NULL,-1);
                        }
                        else if ((code == keys[2]) || (code == keys[3]) || (code == '\r')) {
                                if (do_diskcopy(&diskcopyreq,
                                    infobox,
                                    sourcelist->items[sourcelist->itemselected],
                                    destinationlist->items[destinationlist->itemselected],
                                    (gadlist->Flags&GFLG_SELECTED),
                                    (gadlist->NextGadget->Flags&GFLG_SELECTED),
                                    code == keys[3])) {
                                    ignorechange=1;
                                    dopus_message(DOPUSMSG_UPDATEDRIVE,
                                        (APTR)destinationlist->items[destinationlist->itemselected],
                                        portname);
                                }
                        }
                        else if ((code == keys[4]) || (code == 0x1b)) {
                                set_env("diskcopy",gadlist,gadcount,sourcelist);
                                RemoveListView(sourcelist,2);
                                CloseRequester(&diskcopyreq);
                                LFreeRemember(&destkey);
                                return;
                        }
                        break;

                    case IDCMP_GADGETDOWN:
                    case IDCMP_GADGETUP:
                        gadgetid=((struct Gadget *)iaddress)->GadgetID;
                    case IDCMP_CLOSEWINDOW:
                        if (class==IDCMP_CLOSEWINDOW) gadgetid=DISKCOPY_CANCEL;

                        switch (gadgetid) {
                            case DISKCOPY_CANCEL:
                                set_env("diskcopy",gadlist,gadcount,sourcelist);
                                RemoveListView(sourcelist,2);
                                CloseRequester(&diskcopyreq);
                                LFreeRemember(&destkey);
                                return;
                            case DISKCOPY_DISKCOPY:
                            case DISKCOPY_CHECK:
                                if (do_diskcopy(&diskcopyreq,
                                    infobox,
                                    sourcelist->items[sourcelist->itemselected],
                                    destinationlist->items[destinationlist->itemselected],
                                    (gadlist->Flags&GFLG_SELECTED),
                                    (gadlist->NextGadget->Flags&GFLG_SELECTED),
                                    (gadgetid==DISKCOPY_CHECK))) {
                                    ignorechange=1;
                                    dopus_message(DOPUSMSG_UPDATEDRIVE,
                                        (APTR)destinationlist->items[destinationlist->itemselected],
                                        portname);
                                }
                                break;
                        }
                        break;
                }
            }
            else if (view) {
                switch (view->listid) {
                    case 0:
                        LFreeRemember(&destkey);
                        destinationlist->items=get_device_list(&destkey,view->items[view->itemselected]);
                        select_device(destinationlist,view->items[view->itemselected]);
                        RefreshListView(destinationlist,1);
                        show_diskcopy_info(&diskcopyreq,infobox,sourcelist->items[sourcelist->itemselected]);
                        break;
                }
            }
        }
        Wait(1<<window->UserPort->mp_SigBit);
    }
}

void show_diskcopy_info(reqbase,border,name)
struct RequesterBase *reqbase;
Object_Border *border;
char *name;
{
    char infobuf[60],sizebuf[20];
    BPTR lock;
    struct FileInfoBlock __aligned fib;
    struct InfoData __aligned info;
    struct Process *myproc;
    APTR wsave;

    myproc=(struct Process *)FindTask(NULL);
    wsave=myproc->pr_WindowPtr;
    myproc->pr_WindowPtr=(APTR)-1;

    border_text(reqbase,border,NULL);

    if (name) {
        if (lock=Lock(name,ACCESS_READ)) {
            Info(lock,&info);
            Examine(lock,&fib);
            UnLock(lock);

            getsizestring(sizebuf,((long long)info.id_NumBlocksUsed)*info.id_BytesPerBlock);
            lsprintf(infobuf,string_table[STR_DISKCOPY_INFODISPLAY],fib.fib_FileName,sizebuf);

            border_text(reqbase,border,infobuf);
        }
        else border_text(reqbase,border,string_table[STR_DISKCOPY_NODISK]);
    }
    myproc->pr_WindowPtr=wsave;
}

/* PORT: differenza di solo NOME del volume.

   Se il volume di destinazione si chiama come la sorgente, AmigaOS lo
   rinomina quando lo rimonta ("Copy_of_<nome>") e scrive nome nuovo +
   checksum nuovo nel suo rootblock: blocco 880 di un disco da 880K, cioe'
   il canale 40 (la meta' esatta dell'immagine). Il confronto traccia per
   traccia vede 25 byte diversi "alla traccia 40", ma la copia e' perfetta:
   e' cambiato solo il nome del volume. Qui si riconosce quel caso, cosi'
   verify/check non segnalano un errore che non c'e'.

   Ritorna 1 se le due tracce differiscono solo dentro un blocco rootblock
   (primo long = 2) e solo nel checksum (+20..23) o nel nome (+432, BSTR).
   I due nomi finiscono in name_a/name_b (buffer da almeno 40 byte). */
static int track_only_volume_name(void *va, void *vb, int longs,
                                  char *name_a, char *name_b)
{
    unsigned char *a=va, *b=vb;
    int i,block=-1,len;

    if (name_a) name_a[0]=0;
    if (name_b) name_b[0]=0;

    for (i=0;i<longs*4;i++) {
        if (a[i]==b[i]) continue;
        if (block<0) block=(i/512)*512;
        else if ((i/512)*512!=block) return(0);
    }
    if (block<0) return(0);
    if (((ULONG *)(a+block))[0]!=2) return(0);

    for (i=0;i<longs*4;i++) {
        if (a[i]==b[i]) continue;
        if (i>=block+20 && i<block+24) continue;
        if (i>=block+432 && i<block+432+256) continue;
        return(0);
    }

    if (name_a) {
        len=a[block+432];
        if (len>38) len=38;
        for (i=0;i<len;i++) name_a[i]=a[block+433+i];
        name_a[len]=0;
    }
    if (name_b) {
        len=b[block+432];
        if (len>38) len=38;
        for (i=0;i<len;i++) name_b[i]=b[block+433+i];
        name_b[len]=0;
    }
    return(1);
}

do_diskcopy(reqbase,border,source,dest,verify,bump,check)
struct RequesterBase *reqbase;
Object_Border *border;
char *source,*dest;
int verify,bump,check;
{
    char vol_src[40],vol_dst[40],name_note[100];
    int name_differs=0;
    struct IOExtTD *device_req[2];
    struct MsgPort *device_port[2];
    struct DeviceNode *source_node,*dest_node;
    struct FileSysStartupMsg *startup;
    struct DosEnvec *dosenvec;
    struct Requester busyreq;
    ULONG tracksize,lowtrack[2],numtracks,memtype,deviceunit[2],deviceflags[2],track;
    ULONG trackcount,trackmod,curtrack,offset;
    char devicename[2][40],infobuf[80];
    int a,b,drives,abort=0,err=0,cmpsize,txt=-1;
    char *buffer=NULL,*dev_table[2];
    ULONG *verifybuffer=NULL,*cmpbuffer;
    struct DOpusRemember *memkey=NULL;

    if (!source || !dest ||
        !(source_node=find_device(source)) ||
        !(dest_node=find_device(dest))) return(0);

    if (check) verify=1;
    if (LStrCmpI(source,dest)==0) drives=1;
    else drives=2;

    dev_table[0]=source; dev_table[1]=dest;

    for (a=0;a<2;a++) {
        device_port[a]=NULL;
        device_req[a]=NULL;
    }

    startup=(struct FileSysStartupMsg *)BADDR(source_node->dn_Startup);
    BtoCStr((BPTR)startup->fssm_Device,devicename[0],40);
    deviceunit[0]=startup->fssm_Unit;
    deviceflags[0]=startup->fssm_Flags;

    dosenvec=(struct DosEnvec *)BADDR(startup->fssm_Environ);
    tracksize=(dosenvec->de_SizeBlock<<2)*dosenvec->de_Surfaces*dosenvec->de_BlocksPerTrack;
    lowtrack[0]=dosenvec->de_LowCyl;
    numtracks=dosenvec->de_HighCyl-dosenvec->de_LowCyl+1;
    memtype=dosenvec->de_BufMemType;

    Forbid();

    if (drives==2) trackcount=1;
    else {
        if ((trackcount=AvailMem(memtype|MEMF_LARGEST)/tracksize)>1) {
            if (numtracks%trackcount) {
                trackmod=(numtracks/trackcount)+1;
                trackcount=numtracks/trackmod;
            }
        }
    }

    if (trackcount>0) buffer=LAllocRemember(&memkey,tracksize*trackcount,memtype);

    Permit();

    if (!buffer) {
        border_text(reqbase,border,string_table[STR_MEMORY_ERROR]);
        return(0);
    }

    { char tb[100];
      sprintf(tb,"diskcopy: numtracks=%ld tracksize=%ld low0=%ld low1=%ld memtype=%08lx",
              (long)numtracks,(long)tracksize,(long)lowtrack[0],(long)lowtrack[1],
              (long)memtype);
      dktrace(tb); }
    { char tb[120];
      char n0[40],n1[40];
      BtoCStr((BPTR)((struct FileSysStartupMsg *)BADDR(dest_node->dn_Startup))->fssm_Device,n1,40);
      BtoCStr((BPTR)startup->fssm_Device,n0,40);
      sprintf(tb,"dev0=[%s] dev1=[%s] unit0=%ld unit1=%ld verify=%ld check=%ld",
              n0,n1,(long)deviceunit[0],(long)deviceunit[1],(long)verify,(long)check);
      dktrace(tb); }
    cmpbuffer=(ULONG *)buffer;

    if (verify) {
        verifybuffer=(ULONG *)LAllocRemember(&memkey,tracksize,memtype);
        cmpsize=tracksize>>2;
    }
    if (check && !verifybuffer) {
        border_text(reqbase,border,string_table[STR_MEMORY_ERROR]);
        return(0);
    }

    startup=(struct FileSysStartupMsg *)BADDR(dest_node->dn_Startup);
    BtoCStr((BPTR)startup->fssm_Device,devicename[1],40);
    deviceunit[1]=startup->fssm_Unit;
    deviceflags[1]=startup->fssm_Flags;

    {   /* PORT: traccia: geometria della DESTINAZIONE (mai confrontata!) */
        struct DosEnvec *denv=(struct DosEnvec *)BADDR(startup->fssm_Environ);
        char tb[120];

        sprintf(tb,"dest env: low=%ld high=%ld surf=%ld bpt=%ld sizeblock=%ld",
                (long)denv->de_LowCyl,(long)denv->de_HighCyl,
                (long)denv->de_Surfaces,(long)denv->de_BlocksPerTrack,
                (long)denv->de_SizeBlock);
        dktrace(tb);
        sprintf(tb,"src  env: low=%ld high=%ld surf=%ld bpt=%ld sizeblock=%ld",
                (long)dosenvec->de_LowCyl,(long)dosenvec->de_HighCyl,
                (long)dosenvec->de_Surfaces,(long)dosenvec->de_BlocksPerTrack,
                (long)dosenvec->de_SizeBlock);
        dktrace(tb);
    }

    dosenvec=(struct DosEnvec *)BADDR(startup->fssm_Environ);
    lowtrack[1]=dosenvec->de_LowCyl;

    for (a=0;a<2;a++) {
        if (!(device_port[a]=LCreatePort(NULL,0)) ||
            !(device_req[a]=(struct IOExtTD *)
            LCreateExtIO(device_port[a],sizeof(struct IOExtTD)))) break;
        if (OpenDevice(devicename[a],deviceunit[a],
            (struct IORequest *)device_req[a],deviceflags[a])) {
            LDeleteExtIO((struct IORequest *)device_req[a]);
            device_req[a]=NULL;
            break;
        }
    }

    if (a==2) {
        InitRequester(&busyreq);
        busyreq.Flags=NOISYREQ;
        Request(&busyreq,reqbase->rb_window);
        SetBusyPointer(reqbase->rb_window);

        if (drives==2) {
            border_text(reqbase,border,string_table[STR_CHECKING_DISKS]);

            for (a=0;a<2;a++) {
                if (!(check_disk(reqbase,device_req[a],dev_table[a],(check)?0:a))) break;
                if (a==1 && !check && !(check_blank_disk(reqbase,dev_table[a],
                    string_table[STR_WINDOW_DISKCOPY])))
                    break;
            }
        }
        else a=2;

        if (a==2) {
            inhibit_drive(source,DOSTRUE);
            if (drives==2) inhibit_drive(dest,DOSTRUE);

            for (a=0;a<drives;a++) drive_motor(device_req[a],1);

            for (track=0;track<numtracks;track+=trackcount) {

                offset=(lowtrack[0]+track)*tracksize;

                if (drives==1) {
                    lsprintf(infobuf,string_table[STR_DISKCOPY_INSERTSOURCE],source);
                    border_text(reqbase,border,infobuf);
                    drive_motor(device_req[0],0);
                    if (!(check_error(reqbase,infobuf,STR_PROCEED)) ||
                        !(check_disk(reqbase,device_req[0],source,0))) {
                        err=ERROR_ABORTED;
                        break;
                    }
                    drive_motor(device_req[0],1);
                }

                for (curtrack=0;curtrack<trackcount;curtrack++) {

                    lsprintf(infobuf,string_table[STR_DISKCOPY_READING],
                        track+curtrack,numtracks-curtrack-track-1);
                    border_text(reqbase,border,infobuf);

                    if (check_abort(reqbase->rb_window)) {
                        abort=1;
                        err=ERROR_ABORTED;
                        break;
                    }

                    FOREVER {
                        device_req[0]->iotd_Req.io_Command=CMD_READ;
                        device_req[0]->iotd_Req.io_Data=(APTR)&buffer[curtrack*tracksize];
                        device_req[0]->iotd_Req.io_Offset=offset;
                        device_req[0]->iotd_Req.io_Length=tracksize;

                        if (!(DoIO((struct IORequest *)device_req[0]))) {
                            if (device_req[0]->iotd_Req.io_Actual!=tracksize) {
                                char tb[100];
                                sprintf(tb,"IO CORTO src: track=%ld actual=%ld atteso=%ld",
                                        (long)(track+curtrack),
                                        (long)device_req[0]->iotd_Req.io_Actual,(long)tracksize);
                                dktrace(tb);            /* PORT: traccia */
                            }
                            break;
                        }

                        lsprintf(infobuf,string_table[STR_DISKCOPY_READERROR],track+curtrack);
                        border_text(reqbase,border,infobuf);
                        if (!(check_error(reqbase,infobuf,STR_RETRY))) {
                            abort=1;
                            err=ERROR_FAILED;
                            break;
                        }
                    }

                    if (abort) break;
                    offset+=tracksize;
                }

                if (abort) break;

                if (trackcount>1) {            /* PORT: solo nel percorso a 1 drive
                                                  (due drive = 1 traccia per volta:
                                                  80 righe inutili di traccia) */
                  char tb[80];
                  sprintf(tb,"chunk: track=%ld trackcount=%ld off0=%ld off1=%ld",
                          (long)track,(long)trackcount,(long)((lowtrack[0]+track)*tracksize),
                          (long)((lowtrack[1]+track)*tracksize));
                  dktrace(tb); }
                offset=(lowtrack[1]+track)*tracksize;

                if (drives==1) {
                    lsprintf(infobuf,string_table[STR_DISKCOPY_INSERTDEST],dest);
                    border_text(reqbase,border,infobuf);
                    drive_motor(device_req[0],0);
                    if (!(check_error(reqbase,infobuf,STR_PROCEED)) ||
                        !(check_disk(reqbase,device_req[1],dest,1))) {
                        err=ERROR_ABORTED;
                        abort=1;
                        break;
                    }
                    drive_motor(device_req[0],1);
                }

                for (curtrack=0;curtrack<trackcount;curtrack++) {

                    if (!check) {
                        lsprintf(infobuf,string_table[STR_DISKCOPY_WRITING],
                            track+curtrack,numtracks-curtrack-track-1);
                        border_text(reqbase,border,infobuf);

                        if (check_abort(reqbase->rb_window)) {
                            abort=1;
                            err=ERROR_ABORTED;
                            break;
                        }

                        FOREVER {
                            device_req[1]->iotd_Req.io_Command=TD_FORMAT;
                            device_req[1]->iotd_Req.io_Data=(APTR)&buffer[curtrack*tracksize];
                            device_req[1]->iotd_Req.io_Offset=offset;
                            device_req[1]->iotd_Req.io_Length=tracksize;

                            if (!(DoIO((struct IORequest *)device_req[1]))) {
                                if (device_req[1]->iotd_Req.io_Actual!=tracksize) {
                                    char tb[100];
                                    sprintf(tb,"IO CORTO dst: track=%ld actual=%ld atteso=%ld",
                                            (long)(track+curtrack),
                                            (long)device_req[1]->iotd_Req.io_Actual,(long)tracksize);
                                    dktrace(tb);        /* PORT: traccia */
                                }
                                if (!verifybuffer) break;
                                device_req[1]->iotd_Req.io_Command=CMD_UPDATE;
                                if (!(DoIO((struct IORequest *)device_req[1]))) break;
                            }

                            lsprintf(infobuf,string_table[STR_DISKCOPY_WRITEERROR],track+curtrack);
                            border_text(reqbase,border,infobuf);
                            if (!(check_error(reqbase,infobuf,STR_RETRY))) {
                                abort=1;
                                err=ERROR_FAILED;
                                break;
                            }
                        }

                        if (abort) break;
                    }

                    if (verifybuffer) {
                        lsprintf(infobuf,string_table[STR_FORMAT_VERIFYING],
                            track+curtrack,numtracks-curtrack-track-1);
                        border_text(reqbase,border,infobuf);

                        FOREVER {
                            device_req[1]->iotd_Req.io_Command=CMD_READ;
                            device_req[1]->iotd_Req.io_Data=(APTR)verifybuffer;
                            device_req[1]->iotd_Req.io_Offset=offset;
                            device_req[1]->iotd_Req.io_Length=tracksize;

                            if (!(DoIO((struct IORequest *)device_req[1]))) {
                                if (device_req[1]->iotd_Req.io_Actual!=tracksize) {
                                    char tb[100];
                                    sprintf(tb,"IO CORTO verify: track=%ld actual=%ld atteso=%ld",
                                            (long)(track+curtrack),
                                            (long)device_req[1]->iotd_Req.io_Actual,(long)tracksize);
                                    dktrace(tb);        /* PORT: traccia */
                                }
                                for (a=0,b=curtrack*cmpsize;a<cmpsize;a++,b++) {
                                    if (verifybuffer[a]!=cmpbuffer[b]) break;
                                }
                                if (a==cmpsize) break;

                                /* PORT: se cambia solo il nome del volume
                                   (rinominato da AmigaOS) non e' un errore. */
                                if (track_only_volume_name(
                                        cmpbuffer+curtrack*cmpsize,verifybuffer,
                                        cmpsize,vol_src,vol_dst)) {
                                    char tb[120];

                                    name_differs=1;
                                    dktrace("VERIFY solo nome volume diverso: non e' un errore di copia");
                                    sprintf(tb,"VERIFY nome src=[%s] dst=[%s]",
                                            vol_src,vol_dst);
                                    dktrace(tb);
                                    break;
                                }

                                { char tb[120];
                                  long a2,b2;

                                  sprintf(tb,"VERIFY DIVERSO track=%ld long=%ld got=%08lx want=%08lx",
                                          (long)(track+curtrack),(long)a,
                                          (unsigned long)verifybuffer[a],(unsigned long)cmpbuffer[b]);
                                  dktrace(tb);

                                  /* PORT: seconda lettura indipendente: se ora coincide
                                     col buffer, il primo dato era un artefatto del
                                     device (cache); se resta diversa, la scrittura
                                     ha davvero perso quei byte. */
                                  device_req[1]->iotd_Req.io_Command=CMD_READ;
                                  device_req[1]->iotd_Req.io_Data=(APTR)verifybuffer;
                                  device_req[1]->iotd_Req.io_Offset=offset;
                                  device_req[1]->iotd_Req.io_Length=tracksize;
                                  if (!(DoIO((struct IORequest *)device_req[1]))) {
                                      for (a2=0,b2=curtrack*cmpsize;a2<cmpsize;a2++,b2++)
                                          if (verifybuffer[a2]!=cmpbuffer[b2]) break;
                                      sprintf(tb,"VERIFY 2a lettura: long=%ld (prima %ld) got=%08lx",
                                              (long)a2,(long)a,(unsigned long)verifybuffer[a2]);
                                  }
                                  else sprintf(tb,"VERIFY 2a lettura: errore io=%ld",(long)IoErr());
                                  dktrace(tb); }
                                lsprintf(infobuf,string_table[STR_FORMAT_VERIFYERROR],track+curtrack);
                                err=ERROR_VERIFY;
                            }
                            else {
                                lsprintf(infobuf,string_table[STR_DISKCOPY_READERROR],track+curtrack);
                                err=ERROR_FAILED;
                            }

                            { char tb[80]; sprintf(tb,"VERIFY LETTURA FALLITA track=%ld ioerr=%ld",
                                                   (long)(track+curtrack),(long)IoErr()); dktrace(tb); }
                            border_text(reqbase,border,infobuf);
                            if (!(check_error(reqbase,infobuf,STR_RETRY))) {
                                abort=1;
                                break;
                            }
                            err=0;
                        }

                        if (abort) break;
                    }

                    offset+=tracksize;
                }

            }

            for (a=0;a<drives;a++) drive_motor(device_req[a],0);

            switch (err) {
                case 0:
                    if (bump && !check) {
                        border_text(reqbase,border,string_table[STR_BUMPING_NAME]);
                        inhibit_drive(dest,FALSE);
                        bump_disk_name(dest);
                    }
                    txt=STR_SUCCESS;
                    break;
                case ERROR_ABORTED: txt=STR_ABORTED; break;
                case ERROR_FAILED: txt=STR_FAILED_ERROR; break;
                case ERROR_VERIFY: txt=-1; break;
            }

            inhibit_drive(source,FALSE);
            if (drives==2) inhibit_drive(dest,FALSE);
        }
        else txt=STR_ABORTED;

        EndRequest(&busyreq,reqbase->rb_window);
        ClearPointer(reqbase->rb_window);
    }
    else txt=STR_NODEVICE_ERROR;

    if (txt>-1) {
        if (txt==STR_SUCCESS && name_differs) {
            /* PORT: si dice *perche'* i due dischi non sono identici byte per byte */
            sprintf(name_note,"%s (nome volume: %.19s / %.19s)",
                    (char *)string_table[STR_SUCCESS],vol_src,vol_dst);
            border_text(reqbase,border,name_note);
        }
        else border_text(reqbase,border,string_table[txt]);
    }

    for (a=0;a<2;a++) {
        if (device_req[a]) {
            CloseDevice((struct IORequest *)device_req[a]);
            LDeleteExtIO((struct IORequest *)device_req[a]);
        }
        if (device_port[a]) LDeletePort(device_port[a]);
    }

    LFreeRemember(&memkey);
    return((txt==STR_SUCCESS));
}

void bump_disk_name(disk)
char *disk;
{
    if (IconBase) {
        struct Process *myproc;
        APTR wsave;
        BPTR lock;

        myproc=(struct Process *)FindTask(NULL);
        wsave=myproc->pr_WindowPtr;
        myproc->pr_WindowPtr=(APTR)-1;

        if (lock=Lock(disk,ACCESS_READ)) {
            struct FileInfoBlock __aligned info;
            char namebuf[FILEBUF_SIZE];
            struct MsgPort *port;

            Examine(lock,&info);
            UnLock(lock);

            BumpRevision(namebuf,info.fib_FileName);

            if (port=(struct MsgPort *)DeviceProc(disk)) {
                char __aligned bstr_name[FILEBUF_SIZE+4];
                ULONG arg;

                bstr_name[0]=strlen(namebuf);
                strcpy(&bstr_name[1],namebuf);
                arg=(ULONG)bstr_name>>2;
                SendPacket(port,ACTION_RENAME_DISK,&arg,1);
            }
        }
        myproc->pr_WindowPtr=wsave;
    }
}
