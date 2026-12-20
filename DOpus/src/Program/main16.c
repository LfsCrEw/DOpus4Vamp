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
#include "ifwin.h"          /* PORT (10/11/26): anteprima font in finestra */
#include "trace.h"          /* PORT: traccia unica (ENV:DOpusTrace) */
/* niente <stdio.h>: qui dentro proto/all.h ha gia' dichiarato select()/dprintf()
   e il stdio nuovo di GCC 6.50 va in conflitto ("conflicting types"). */
/* la formattazione si fa con lsprintf (dopusproto.h, gia' incluso): e' il
   RawDoFmt del 1992, nessun stdio da tirare in ballo. */
//#include <proto/powerpacker.h>

/* -------------------------------------------------------------------------
 * PORT (10/11/26): ANTEPRIMA FONT IN FINESTRA sul Workbench.
 *
 * Il 1992 apriva uno schermo suo a 1 piano (setupfontdisplay) e ci scriveva
 * sopra tutto il set di caratteri, uno accanto all'altro, finche' ce n'era
 * spazio; poi aspettava un clic. Qui si fa la stessa cosa in una finestra
 * sullo schermo dove si sta lavorando: niente cambio di schermo (su questa
 * macchina un modo sbagliato puo' anche mandare il monitor fuori sincronismo)
 * e nessuna palette da prendere in prestito.
 *
 * Convenzioni di ritorno identiche a showfont: 1 = l'utente ha chiuso la
 * finestra, -1 = niente da mostrare. -2 (solo interna) = finestra non
 * aperta: il chiamante prosegue con lo schermo del 1992.
 *
 * Pen fisse 1 su fondo 0 come nel visore di testo (view.c): i pen di
 * config->statusfg/statusbg sono pen della palette del SUO schermo e sul
 * Workbench possono coincidere col fondo (caselle "vuote").
 * ------------------------------------------------------------------------- */

static void fontwin_disegna(struct Window *win, struct TextFont *font)
{
    struct RastPort *rp = win->RPort;
    int x0 = win->BorderLeft, y0 = win->BorderTop;
    int w  = win->Width  - win->BorderLeft - win->BorderRight;
    int h  = win->Height - win->BorderTop  - win->BorderBottom;
    int ys = (font->tf_YSize > 0) ? font->tf_YSize : 1;
    int base = font->tf_Baseline;
    int righe, riga, len, t, cw;
    unsigned char a = font->tf_LoChar;
    char buf[256];

    if (w < 8 || h < ys + 2) return;

    SetFont(rp, font);
    SetDrMd(rp, JAM1);
    SetAPen(rp, 0);
    RectFill(rp, x0, y0, x0 + w - 1, y0 + h - 1);
    SetAPen(rp, 1);
    SetBPen(rp, 0);

    righe = (h - 2) / ys;
    if (righe < 1) righe = 1;

    for (riga = 0; riga < righe; riga++) {
        for (t = 0, len = 0; t < 250; ) {
            cw = TextLength(rp, (char *)&a, 1);
            if (t > 0 && len + cw > w) break;
            buf[t++] = (char)a;
            len += cw;
            if (a >= font->tf_HiChar) a = font->tf_LoChar;
            else ++a;
        }
        if (t > 0) {
            Move(rp, x0, y0 + base + riga * ys);
            Text(rp, buf, t);
        }
    }
}

static int showfont_finestra(struct TextFont *font, char *nome, int size)
{
    struct Screen *scr;
    struct Window *win;
    char titolo[200];
    int ww, wh, wl, wt, fatto = 0;
    ULONG sig;

    if (!Window || !Window->WScreen) return -2;
    scr = Window->WScreen;

    ww = scr->Width  * 3 / 4;
    wh = scr->Height * 3 / 4;
    if (ww > 900) ww = 900;
    if (wh > 700) wh = 700;
    if (ww < 200) ww = scr->Width  - 20;
    if (wh < 100) wh = scr->Height - 40;
    wl = (scr->Width  - ww) / 2;
    wt = (scr->Height - wh) / 2 - 20;
    if (wl < 0) wl = 0;
    if (wt < 0) wt = 0;

    /* PORT (12/11/26): strcpy/strcat senza limite: un nome di font lungo
       sforava titolo[200]. Niente snprintf: stdio.h qui va in conflitto con dopus.h. */
    strcpy(titolo, "Anteprima font: ");                     /* 16 caratteri */
    strncat(titolo, (nome && nome[0]) ? nome : "?", sizeof(titolo) - 60);
    strcat(titolo, " (clic o ESC per chiudere)");           /* 26 + NUL */

    TraceLine("fontwin: apro la finestra");
    win = OpenWindowTags(NULL,
            WA_CustomScreen, (ULONG)scr,
            WA_InnerWidth,   (ULONG)ww,
            WA_InnerHeight,  (ULONG)wh,
            WA_Left,         (ULONG)wl,
            WA_Top,          (ULONG)wt,
            WA_Title,        (ULONG)titolo,
            WA_AutoAdjust,   TRUE,
            WA_Flags,        WFLG_DRAGBAR | WFLG_DEPTHGADGET | WFLG_CLOSEGADGET |
                             WFLG_ACTIVATE,
            WA_IDCMP,        IDCMP_CLOSEWINDOW | IDCMP_REFRESHWINDOW |
                             IDCMP_VANILLAKEY | IDCMP_RAWKEY |
                             IDCMP_MOUSEBUTTONS,
            TAG_END);

    if (!win) {
        TraceLine("fontwin: finestra non aperta, resto sullo schermo del 1992");
        return -2;
    }

    WindowToFront(win);
    ActivateWindow(win);
    fontwin_disegna(win, font);
    show_global_font = font;
    TraceLine("fontwin: finestra aperta");

    sig = 1L << win->UserPort->mp_SigBit;
    while (!fatto) {
        struct IntuiMessage *msg;

        Wait(sig);
        while ((msg = (struct IntuiMessage *)GetMsg(win->UserPort))) {
            ULONG cls  = msg->Class;
            UWORD code = msg->Code;

            ReplyMsg((struct Message *)msg);

            switch (cls) {
                case IDCMP_CLOSEWINDOW:
                    fatto = 1;
                    break;

                case IDCMP_REFRESHWINDOW:
                    /* PORT: senza questo la finestra resta "sporca" quando
                       viene scoperta (succedeva gia' al visore di testo). */
                    BeginRefresh(win);
                    fontwin_disegna(win, font);
                    EndRefresh(win, TRUE);
                    break;

                case IDCMP_VANILLAKEY:
                    if (code == 27 || code == 'q' || code == 'Q') fatto = 1;
                    break;

                case IDCMP_RAWKEY:
                    if (!(code & 0x80) && code == 0x45) fatto = 1;   /* ESC */
                    break;

                case IDCMP_MOUSEBUTTONS:
                    if (code == SELECTDOWN) fatto = 1;
                    break;

                default:
                    break;
            }
        }
    }

    show_global_font = NULL;
    CloseWindow(win);
    TraceLine("fontwin: finestra chiusa");
    return 1;
}

showfont(name,size,np)
char *name;
int size,np;
{
    int base,y,fred,t,len;
    unsigned char a;
    struct TextFont *font;
    char fontbuf[256],*fontptr;
    static UWORD fcols[2]={0xfff,0};
    struct TextAttr sfattr;

    sfattr.ta_Name=(STRPTR)name;
    sfattr.ta_Style=sfattr.ta_Flags=0;
    sfattr.ta_YSize=size;

    if (DiskfontBase) font=OpenDiskFont(&sfattr);
    else font=OpenFont(&sfattr);
    if (!font) {
        doerror(IoErr());
        return(0);
    }

    /* PORT (10/11/26): preferenza "finestra" (la stessa delle immagini e del
       visore di testo) -> anteprima nella finestra sul Workbench. */
    if (ifwin_finestra_preferita()) {
        fred=showfont_finestra(font,name,size);
        if (fred!=-2) {
            CloseFont(font);
            return(fred);
        }
    }

    if (!setupfontdisplay(1,NULL)) {
        doerror(IoErr());
        CloseFont(font);
        return(0);
    }

    base=font->tf_Baseline;
    SetFont(font_rp,font);
    SetAPen(font_rp,1);
    SetDrMd(font_rp,JAM1);

    y=base;
    a=font->tf_LoChar;
    len=t=0;

    Move(font_rp,0,y);
    fontptr=fontbuf;

    FOREVER {
        len+=TextLength(font_rp,(char *)&a,1);
        if (len>fontscreen->Width || t>254) {
            Text(font_rp,fontbuf,t);
            y+=size;
            Move(font_rp,0,y);
            len=t=0; fontptr=fontbuf;
            if (y-base>fontscreen->Height) break;
        }
        *(fontptr++)=a; ++t;
        if ((++a)>font->tf_HiChar) a=font->tf_LoChar;
    }

    ScreenToFront(fontscreen);
    ActivateWindow(fontwindow);
    FadeRGB4(fontscreen,fcols,2,1,config->fadetime);
    show_global_font=font;

    fred=WaitForMouseClick(0,fontwindow);

    show_global_font=NULL;
    if (fred!=-3) FadeRGB4(fontscreen,fcols,2,-1,config->fadetime);

    cleanup_fontdisplay();
    CloseFont(font);

    return((fred==0)?1:-1);
}
    
setupfontdisplay(depth,coltab)
int depth;
UWORD *coltab;
{
    struct DimensionInfo dims;

    font_scr.Width=GfxBase->NormalDisplayColumns;
    font_scr.Height=STDSCREENHEIGHT;
    font_scr.Depth=depth;
//    if (system_version2 >= OSVER_39)
     {
      font_scr.Extension[0].ti_Data = BestModeID(BIDTAG_DesiredWidth, font_scr.Width,
                                                 BIDTAG_DesiredHeight, font_scr.Height,
                                                 BIDTAG_Depth, font_scr.Depth,
                                                 BIDTAG_MonitorID, GetVPModeID(&Window->WScreen->ViewPort) & MONITOR_ID_MASK,
                                                 TAG_END);
#ifdef DEBUG
kprintf("Font screen ModeID: %lx\n",font_scr.Extension[0].ti_Data);
#endif
      if (font_scr.Extension[0].ti_Data == INVALID_ID) font_scr.Extension[0].ti_Data = HIRES_KEY;
      if (GetDisplayInfoData(NULL,&dims,sizeof(struct DimensionInfo),DTAG_DIMS,font_scr.Extension[0].ti_Data))
       {
        font_scr.Width = dims.Nominal.MaxX-dims.Nominal.MinX+1;
        font_scr.Height = dims.Nominal.MaxY-dims.Nominal.MinY+1;
       }
     }
    if (!(fontscreen=OpenScreen((struct NewScreen *)&font_scr))) return(0);
    font_win.Width=fontscreen->Width;
    font_win.Height=fontscreen->Height;
    font_win.Screen=fontscreen;
    if (!(fontwindow=OpenWindow(&font_win))) {
        CloseScreen(fontscreen);
        return(0);
    }
    font_rp=fontwindow->RPort;
    if (coltab) {
        int a,num;

        num=1<<depth;
//        if (num>16) num=16;
        for (a=0;a<num;a++) coltab[a]=GetRGB4(fontscreen->ViewPort.ColorMap,a);
    }
    LoadRGB4(&fontscreen->ViewPort,nullpalette,1<<depth);
    setnullpointer(fontwindow);
    return(1);
}

void cleanup_fontdisplay()
{
    if (blankscreen) ScreenToFront(blankscreen);
    else ScreenToFront(Window->WScreen);
    if (fontwindow) {
        CloseWindow(fontwindow);
        fontwindow=NULL;
    }
    if (fontscreen) {
        CloseScreen(fontscreen);
        fontscreen=NULL;
    }
    ActivateWindow(Window);
}

void readhelp(file)
char *file;
{
    doreadhelp(file);
    if (dopus_firsthelp) screen_gadgets[SCRGAD_TINYHELP].Flags&=~GFLG_DISABLED;
    else screen_gadgets[SCRGAD_TINYHELP].Flags|=GFLG_DISABLED;
    if (Window && config->generalscreenflags&SCR_GENERAL_TINYGADS)
        dolittlegads(&screen_gadgets[SCRGAD_TINYHELP],&globstring[STR_TINY_BUTTONS][4],1);
}

void doreadhelp(file)
char *file;
{
    int a,b,helpsize,inmsg;
    int nhelp=0;                        /* PORT: contatore per la traccia */
    char *helpbuf,*buf;
    struct Help *temph,*curhelp;

    freehelp();
    if (!file[0] || !(buf=AllocMem(10000,MEMF_CLEAR))) return;
    if (readfile(file,&helpbuf,&helpsize)) {
        dtrace("HLP: readfile FALLITA\n");        /* PORT: traccia */
        FreeMem(buf,10000);
        return;
    }
    dtracehex("HLP byte letti", (ULONG)helpsize);

    curhelp=NULL;
    inmsg=0;
    for (a=0;a<helpsize;a++) {
        if (helpbuf[a]=='*' && !inmsg) {
            inmsg=1; b=0;
            continue;
        }
        else {
            if (inmsg==1) {
                if (b==9999 || helpbuf[a]=='\n') {
                    buf[b]=0;
                    if (!(temph=LAllocRemember(&help_key,sizeof(struct Help),MEMF_CLEAR))) break;
                    if (!(temph->lookup=LAllocRemember(&help_key,b+1,MEMF_CLEAR))) break;
                    CopyMem(buf,temph->lookup,b);
                    if (curhelp) curhelp->next=temph;
                    else dopus_firsthelp=temph;
                    curhelp=temph;
                    ++nhelp;
                    inmsg=2; b=0;
                    continue;
                }                   
                buf[b]=helpbuf[a];
                ++b;
                continue;
            }
            else if (inmsg==2) {
                if (b==9999 || helpbuf[a]=='^') {
                    if (curhelp) {
                        buf[b]=0;
                        if (!(curhelp->message=LAllocRemember(&help_key,b+1,MEMF_CLEAR))) break;
                        CopyMem(buf,curhelp->message,b);
                    }
                    inmsg=0; b=0;
                    continue;
                }
                buf[b]=helpbuf[a];
                ++b;
                continue;
            }
        }
    }
    dtracehex("HLP voci lette", (ULONG)nhelp);
    FreeMem(buf,10000);
    FreeVec(helpbuf);
}

void dohelp(name,func,key,qual,defmsg)
char *name,*func;
int key,qual;
char *defmsg;
{
    char *msg=NULL,*buf=NULL,buf1[40],buf2[30];
    struct Help *help;
    int s,s1;

    if (!dopus_firsthelp) return;
    help=dopus_firsthelp;
    while (help) {
        if (help->lookup) {
            if (help->lookup[0]=='*' && func) {
                if (Stricmp(help->lookup,func)==0) {
                    msg=help->message;
                    break;
                }
            }
            else if (name) {
                if (Stricmp(help->lookup,name)==0) {
                    msg=help->message;
                    break;
                }
            }
        }
        help=help->next;
    }
    if (!msg) {
        if (defmsg) msg=defmsg;
        else msg=globstring[STR_HELP_NOT_AVAILABLE];
    }
    if (key>0) {
        RawkeyToStr(key,qual,buf2,NULL,30);
        strcpy(buf1,globstring[STR_KEY]); strcat(buf1,buf2); strcat(buf1,"\n\n");
        s1=strlen(buf1);
        s=strlen(msg)+1;
        if (buf=AllocMem(s+s1,MEMF_CLEAR)) {
            CopyMem(buf1,buf,s1);
            CopyMem(msg,&buf[s1],s);
            s+=s1;
            msg=buf;
        }
    }
    simplerequest(msg,globstring[STR_CONTINUE],NULL);
    unbusy();
    if (buf) FreeMem(buf,s);
    return;
}

void checkstringgads(a)
int a;
{
    --a;
    checkdir(str_pathbuffer[a],&path_strgadget[a]);
    strcpy(dopus_curwin[a]->directory,str_pathbuffer[a]);
}

void setdirsize(dir,byte,win)
struct Directory *dir;
long long byte;
int win;
{
    if (status_iconified || win==-1) return;

    if (dir->size>0) {
        dopus_curwin[win]->bytestot-=dir->size;
        if (dir->selected) dopus_curwin[win]->bytessel-=dir->size;
    }
    if (byte<-1) byte=-1;
    dir->size=byte;
    if (dir->size!=-1) {
        dopus_curwin[win]->bytestot+=byte;
        if (dir->selected) dopus_curwin[win]->bytessel+=byte;
    }
}
