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

#include "dopuslib.h"

__saveds DoRawkeyToStr(register USHORT code __asm("d0"),
    register USHORT qual __asm("d1"),
    register char *buf __asm("a0"),
    register char *kbuf __asm("a1"),
    register int len __asm("d2"))
{
    char main[24], *s;

    if (buf) buf[0]=0;
    if (kbuf) kbuf[0]=0;

    /* PORT: con len<=0 StrConcat scriverebbe in buf[-1]. Succede davvero:
       doidcmp.c chiama RawkeyToStr(...,0) a ogni tasto per la ricerca per
       iniziale. Un carattere basta per non uscire dal buffer. */
    if (len<1) len=1;

    /* nessun tasto (0, 0xff e ~0 vogliono tutti dire "nessuno") */
    if (code==0 || code==0xff || code==(USHORT)~0) return(1);

    main[0]=0;
    s=NULL;
    switch (code) {
        case 0x40: s="SPACE"; break;
        case 0x41: s="BACKSPACE"; break;
        case 0x42: s="TAB"; break;
        case 0x43: s="ENTER"; break;
        case 0x44: s="RETURN"; break;
        case 0x45: s="ESCAPE"; break;
        case 0x46: s="DELETE"; break;
        case 0x4c: s="CURSOR-UP"; break;
        case 0x4d: s="CURSOR-DOWN"; break;
        case 0x4e: s="CURSOR-RIGHT"; break;
        case 0x4f: s="CURSOR-LEFT"; break;
        case 0x5f: s="HELP"; break;
    }

    if (s) strcpy(main,s);
    else if (code>=0x50 && code<=0x59) LSprintf(main,"F%ld",(long)(code-0x4f));
    else if (code>=0x10 && code<=0x19) {        /* Q W E R T Y U I O P */
        main[0]="QWERTYUIOP"[code-0x10]; main[1]=0;
    }
    else if (code>=0x20 && code<=0x29) {        /* 1 2 3 4 5 6 7 8 9 0 */
        main[0]="1234567890"[code-0x20]; main[1]=0;
    }
    else if (code>=0x30 && code<=0x3a) {        /* < Z X C V B N M , . / */
        main[0]="<ZXCVBNM,./"[code-0x30]; main[1]=0;
    }
    else LSprintf(main,"$%02lx",(long)code);

    if (kbuf && main[0] && !main[1]) kbuf[0]=main[0];

    if (buf) {
        if (qual&IEQUALIFIER_LCOMMAND) StrConcat(buf,"LAMIGA + ",len);
        if (qual&IEQUALIFIER_RCOMMAND) StrConcat(buf,"RAMIGA + ",len);
        if (qual&IEQUALIFIER_CONTROL) StrConcat(buf,"CONTROL + ",len);
        if (qual&IEQUALIFIER_LSHIFT) StrConcat(buf,"LSHIFT + ",len);
        if (qual&IEQUALIFIER_RSHIFT) StrConcat(buf,"RSHIFT + ",len);
        if (qual&IEQUALIFIER_LALT) StrConcat(buf,"LALT + ",len);
        if (qual&IEQUALIFIER_RALT) StrConcat(buf,"RALT + ",len);
        if (main[1]) StrConcat(buf,main,len);
        else {
            StrConcat(buf,"'",len);
            StrConcat(buf,main,len);
            StrConcat(buf,"'",len);
        }
    }
    return(1);
}

__saveds DoCheckNumGad(register struct Gadget *gad __asm("a0"),
    register struct Window *win __asm("a1"),
    register int min __asm("d0"),
    register int max __asm("d1"))
{
    struct StringInfo *sinfo;
    int a,b;

    sinfo=(struct StringInfo *)gad->SpecialInfo;
    a=b=atoi((char *)sinfo->Buffer);
    if (a<min) a=min;
    else if (a>max) a=max;
    LSprintf((char *)sinfo->Buffer,"%ld",a);
    if (a!=b) {
        if (win) RefreshStrGad(gad,win);
        return(1);
    }
    return(0);
}

__saveds DoCheckHexGad(register struct Gadget *gad __asm("a0"),
    register struct Window *win __asm("a1"),
    register int min __asm("d0"),
    register int max __asm("d1"))
{
    struct StringInfo *sinfo;
    int a,b;

    sinfo=(struct StringInfo *)gad->SpecialInfo;
    b=DoAtoh((char *)sinfo->Buffer,0);
    if (sinfo->Buffer[0]==0) a=0;
    else {
        a=b;
        if (a<min) a=min;
        else if (a>max) a=max;
    }
    LSprintf((char *)sinfo->Buffer,"%lx",a);
    if (a!=b) {
        if (win) RefreshStrGad(gad,win);
        return(1);
    }
    return(0);
}

void __saveds DoDecode_RLE(register char *source __asm("a0"),
    register char *dest __asm("a1"),
    register int size __asm("d0"))
{
    register int a;
    register char copy,count;

    for (a=0;a<size;) {
        if ((count=source[a++])>=0) {
            copy=count+1;
            while (copy--) *dest++=source[a++];
        }
        else if (count!=-128) {
            copy=1-count;
            while (copy--) *dest++=source[a];
            ++a;
        }
    }
}

static struct TagItem
    busytags[2]={
        {WA_BusyPointer,1},
        {TAG_DONE,0}};

//extern USHORT __chip busydata13[];
//extern USHORT __chip busydata20[];

void __saveds DoSetBusyPointer(register struct Window *wind __asm("a0"))
{
//    if (IntuitionBase->LibNode.lib_Version>38)
        SetWindowPointerA(wind,busytags);
//    else if (IntuitionBase->LibNode.lib_Version<36)
//        SetPointer(wind,busydata13,22,16,-6,0);
//    else SetPointer(wind,busydata20,16,16,-6,0);
}
