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
#define ASIO_REGARGS
#include <clib/asyncio_protos.h>
//#include <inline/asyncio.h>

copyfile(src,dst,err,/*size,*/password,encryptstate)
char *src,*dst;
int *err/*,size*/;
char *password;
int encryptstate;
{
    struct FileInfoBlock __aligned cfinfo;
    char *buffer;
    int out,length,suc,readsize,ret=0,prog=0,buffer_size;
    /* PORT 1.1.1 (30/11/26): DIFETTO GRAVE (corretto anche in DOpus 4.20):
       size era un int e fib_Size un LONG con segno. Un file da 2 GB o piu'
       dava size negativo, il ciclo "while (size>0)" non partiva e la copia
       risultava RIUSCITA con 0 byte (nel Move l'originale veniva poi
       cancellato). Ora la misura e' senza segno a 64 bit e si legge fino
       alla fine vera del file: oltre 4 GB fib_Size non basta, conta l'EOF. */
    long long size,size_read,size_write,size_total;
    int inhandle, outhandle;
    struct AsyncFile *infile;
/*
    struct AsyncFile *outfile;
*/
    struct DateStamp ds,*dsp;
    ULONG owner_info;

    buffer=NULL;
    infile=NULL;
/*
    outfile=NULL;
*/
    inhandle=0;
    outhandle=0;

    if (password) {
        int a,encrypt=1;

        for (a=0;password[a];a++) encrypt*=password[a];
        Seed(encrypt);
    }

    if (config->dynamicflags&UPDATE_PROGRESSIND_COPY) prog=1;

    suc=lockandexamine(src,&cfinfo);
/*
    if (size==0) {
kprintf("copy zero-length file\n");
        if (suc) {
kprintf("source examined\n");
            if (cfinfo.fib_Size==0) {
                if ((out=Open(dst,MODE_NEWFILE))) Close(out);
                else goto failed;
            }
            if (config->copyflags&COPY_DATE) setdate(dst,&(cfinfo.fib_Date));
            if (config->copyflags&COPY_PROT) SetProtection(dst,cfinfo.fib_Protection);
            if (config->copyflags&COPY_NOTE) SetComment(dst,cfinfo.fib_Comment);
//            if (system_version2) {
                owner_info=(cfinfo.fib_OwnerUID<<16)|cfinfo.fib_OwnerGID;
                if (owner_info) SetOwner(dst,owner_info);
//            }
        }
        filloutcopydatafile(dst);
        if (suc) return(1);
    }
*/
    if (!suc) {
        *err=IoErr();
        return(0);
    }

    if (!(size=misura_fib(NULL,src,&cfinfo))) {   /* PORT 1.1.1: oltre 4 GB la misura vera */
        if (!(out=Open(dst,MODE_NEWFILE))) goto failed;
        Close(out);
        if (config->copyflags&COPY_DATE) setdate(dst,&(cfinfo.fib_Date));
        if (config->copyflags&COPY_PROT) SetProtection(dst,cfinfo.fib_Protection&((config->copyflags&COPY_COPYARC)?~0UL:~(ULONG)FIBF_ARCHIVE)); /* PORT (13/11/26, 4.17): bit archivio solo con l'opzione */
        if (config->copyflags&COPY_NOTE) SetComment(dst,cfinfo.fib_Comment);
        SetOwner(dst,(cfinfo.fib_OwnerUID<<16)|cfinfo.fib_OwnerGID);
        /* PORT (13/11/26): come per i file non vuoti, si aggiornano anche i
           dati "ultimo file copiato" (prima restavano quelli del file prima) */
        copy_datestamp(&cfinfo.fib_Date,&dos_copy_date);
        dos_copy_protection=cfinfo.fib_Protection;
        if (config->copyflags&COPY_NOTE) strcpy(dos_copy_comment,cfinfo.fib_Comment);
        else dos_copy_comment[0]=0;
        return(1);
    }

    if (size<=COPY_BUF_SIZE) {
        dotaskmsg(hotkeymsg_port,PROGRESS_UPDATE,100,100,NULL,1);
        prog=0;
    }
    else dotaskmsg(hotkeymsg_port,PROGRESS_UPDATE,0,100,NULL,1);

/*
    if (prog) {
        buffer_size=COPY_BUF_SIZE;
        buffer=AllocMem(COPY_BUF_SIZE,0);
        if (infile=OpenAsync(src,MODE_READ,ASYNC_READ_SIZE))
            outfile=OpenAsync(dst,MODE_WRITE,ASYNC_WRITE_SIZE);
        if (!outfile) goto failed;
    }
    else {
        if (size>65536) buffer_size=size/2;
        else buffer_size=size;
        if (buffer_size>122880) buffer_size=122880;

        while (buffer_size>0) {
            if (buffer=AllocMem(buffer_size,0)) break;
            buffer_size/=2;
        }
        if (inhandle=Open(src,MODE_OLDFILE))
            outhandle=Open(dst,MODE_NEWFILE);
        if (!outhandle) goto failed;
    }

    if (!buffer) goto failed;
*/

    /* PORT 1.1.1 (30/11/26, idea di DOpus 4.20): buffer grande. Prima meta'
       del file e al massimo 120 KB: con file grandi la testina saltava di
       continuo fra sorgente e destinazione. Ora tutto il file se ci sta,
       altrimenti un pezzo, al massimo 4 MB e 3/4 del blocco libero piu'
       grande (minimo 16 KB). Si legge e si scrive a fette da 64 KB, cosi'
       la barra avanza e Esc risponde anche su un dischetto. */
    {
        ULONG largest=AvailMem(MEMF_LARGEST)/4*3;
        long long want=size;
        if (want>COPY_BUF_MAX) want=COPY_BUF_MAX;
        if (want>(long long)largest) want=largest;
        if (want<16384) want=16384;
        buffer_size=(int)want;
    }

    while (buffer_size>0) {
        if (buffer=AllocMem(buffer_size,0)) break;
        buffer_size/=2;
    }

    if (!buffer) goto failed;

    /* lettura anticipata solo se il file non sta tutto nel buffer */
    if (prog && size>buffer_size) infile=OpenAsync(src,MODE_READ,ASYNC_READ_SIZE);
    if (!infile && (!(inhandle=Open(src,MODE_OLDFILE)))) goto failed;
    if (!(outhandle=Open(dst,MODE_NEWFILE))) goto failed;

    DateStamp(&ds);

    size_read=size_write=0;
    /* PORT 1.1 (26/11/26): era size*2 in int: sopra 1 GB diventava negativo
       e la barra di avanzamento della copia impazziva. Ora il totale e' la
       misura del file e l'avanzamento e' la media fra letto e scritto. */
    size_total=size;

    for (;;) {
        int filled=0,eof=0,off;

        /* riempie il buffer a fette; la lettura si ferma solo con l'EOF (0),
           non con la misura del FIB (troncata oltre 4 GB) */
        while (filled<buffer_size) {
            readsize=buffer_size-filled;
            if (readsize>COPY_PROG_SLICE) readsize=COPY_PROG_SLICE;
            if (infile) length=ReadAsync(infile,buffer+filled,readsize);
            else length=Read(inhandle,buffer+filled,readsize);
            if (length<0) goto failed;          /* errore di lettura */
            if (length==0) { eof=1; break; }
            filled+=length;
            size_read+=length;
            if (prog)
                dotaskmsg(hotkeymsg_port,PROGRESS_UPDATE,(int)(((size_read>>1)+(size_write>>1))>>10),(int)(size_total>>10),NULL,1);
            if (status_haveaborted) {
                ret=-1;
                goto failed;
            }
        }

        if (password) {
            int a;
            char enbyte;

            if (encryptstate) {
                for (a=0;a<filled;a++) {
                    enbyte=Random(9999);
                    buffer[a]+=enbyte;
                }
            }
            else {
                for (a=0;a<filled;a++) {
                    enbyte=Random(9999);
                    buffer[a]-=enbyte;
                }
            }
        }

        for (off=0;off<filled;off+=length) {
            length=filled-off;
            if (length>COPY_PROG_SLICE) length=COPY_PROG_SLICE;
            /* PORT (13/11/26): anche la scrittura CORTA e' un errore (disco
               pieno): prima si controllava solo -1 */
            if ((Write(outhandle,buffer+off,length))!=length) goto failed;
            size_write+=length;
            if (prog)
                dotaskmsg(hotkeymsg_port,PROGRESS_UPDATE,(int)(((size_read>>1)+(size_write>>1))>>10),(int)(size_total>>10),NULL,1);
            if (status_haveaborted) {
                ret=-1;
                goto failed;
            }
        }

        if (eof) {
            /* fine del file: se e' arrivato meno di quanto diceva il FIB la
               sorgente si e' accorciata o il disco mente -> errore */
            if (size_read<size) {
                if (!IoErr()) SetIoErr(ERROR_SEEK_ERROR);
                goto failed;
            }
            break;
        }
    }

    if (infile) CloseAsync(infile);
/*
    if (outfile) CloseAsync(outfile);
*/
    if (inhandle) Close(inhandle);
    inhandle=0;
    /* PORT (13/11/26): Close puo' fallire (ultimo blocco non scritto, disco
       pieno): prima l'esito era ignorato e la copia data per buona */
    if (outhandle && !Close(outhandle)) {
        *err=IoErr();
        DeleteFile(dst);
        FreeMem(buffer,buffer_size);
        return(0);
    }

    FreeMem(buffer,buffer_size);

    if (config->copyflags&COPY_DATE) {
        setdate(dst,&(cfinfo.fib_Date));
        dsp=&cfinfo.fib_Date;
    }
    else dsp=&ds;
    copy_datestamp(dsp,&dos_copy_date);
    if (config->copyflags&COPY_PROT) SetProtection(dst,cfinfo.fib_Protection&((config->copyflags&COPY_COPYARC)?~0UL:~(ULONG)FIBF_ARCHIVE)); /* PORT (13/11/26, 4.17): bit archivio solo con l'opzione */
    dos_copy_protection=cfinfo.fib_Protection;
    if (config->copyflags&COPY_NOTE) {
        SetComment(dst,cfinfo.fib_Comment);
        strcpy(dos_copy_comment,cfinfo.fib_Comment);
    }
    else dos_copy_comment[0]=0;
    return(1);

failed:
    *err=IoErr();
    if (buffer) FreeMem(buffer,buffer_size);
    if (infile) CloseAsync(infile);
    if (inhandle) Close(inhandle);
    if (/* outfile || */ outhandle) {
/*
        if (outfile) CloseAsync(outfile);
        else
*/
        Close(outhandle);
        DeleteFile(dst);
    }
    return(ret);
}

struct Directory *checktot(dir)
struct DirectoryWindow *dir;
{
    struct Directory *first;

    if (!dir) return(NULL);
    first=dir->firstentry;
    while (first) {
        if (first->selected && first->type<=ENTRY_FILE) break;
        first=first->next;
    }
    return(first);
}

struct Directory *checkdirtot(dir)
struct DirectoryWindow *dir;
{
    struct Directory *first;

    if (!dir) return(NULL);
    first=dir->firstentry;
    while (first) {
        if (first->selected && ENTRYTYPE(first->type)==ENTRY_DIRECTORY) break;
        first=first->next;
    }
    return(first);
}

struct Directory *checkdevtot(dir)
struct DirectoryWindow *dir;
{
    struct Directory *first;

    if (!dir) return(NULL);
    first=dir->firstentry;
    while (first) {
        if (first->selected && first->type==ENTRY_DEVICE) break;
        first=first->next;
    }
    return(first);
}

struct Directory *checkalltot(dir)
struct DirectoryWindow *dir;
{
    struct Directory *first;

    if (!dir) return(NULL);
    first=dir->firstentry;
    while (first) {
        if (first->selected && first->type!=ENTRY_DEVICE && first->type!=ENTRY_CUSTOM) break;
        first=first->next;
    }
    return(first);
}

/* Enforcer HIT: with ARexx script sameselect.dopus */

struct Directory *findfile(dir,name,count)
struct DirectoryWindow *dir;
char *name;
int *count;
{
    struct Directory *find;
/*
    char parsebuf[100];

    LParsePatternI(name,parsebuf);
*/

    if (dir) {
        find=dir->firstentry;
        if (count) *count=0;
        while (find) {
/*
            if (find->name && (LMatchPatternI(parsebuf,find->name))) return(find);
*/
            if (find->name && !(Stricmp(name,find->name))) return(find);

            find=find->next;
            if (count) ++(*count);
        }
    }
    return(NULL);
}

delfile(name,nam,errs,unprotect,errcheck)
char *name,*nam,*errs;
int unprotect,errcheck;
{
    int suc,a,err,try=0,recplus=0;
    char buf[300],buf2[100];

loop:
    suc=DeleteFile(name);
    if (!suc) {
        if ((err=IoErr())==ERROR_OBJECT_NOT_FOUND) suc=1;
        else {
            if (err==ERROR_DIRECTORY_NOT_EMPTY) return(-2);
            else if (err==ERROR_DELETE_PROTECTED && try==0) {
                if (!(config->deleteflags&DELETE_SET)) {
                    if (!unprotect) {
                        doerror(ERROR_DELETE_PROTECTED);
                        geterrorstring(buf2,ERROR_DELETE_PROTECTED);
                        lsprintf(buf,globstring[STR_ERROR_OCCURED],globstring[STR_DELETING],nam,buf2);
                        strcat(buf,globstring[STR_SELECT_UNPROTECT]);
                        if (!(a=simplerequest(buf,globstring[STR_UNPROTECT],
                            globstring[STR_ABORT],globstring[STR_UNPROTECT_ALL],globstring[STR_SKIP],NULL)))
                            return(-1);
                        if (a==3) return(0);
                        if (a==2) recplus=1;
                    }
                }
                try=1;
                SetProtection(name,0);
                goto loop;
            }
            else if (!errcheck) return(-2);
            doerror(err);
            if ((a=checkerror(errs,nam,err))==3) return(-1);
            if (a==1) goto loop;
        }
    }
    else {
        if (recplus) suc=2;
        else suc=1;
    }
    return(suc);
}

/* PORT (13/11/26, idea da dopus4-os3 4.17 "Rename function supports multiple
   asterisks"): modelli con PIU' asterischi, es.  *_*.txt -> *-*.TXT.
   Ogni '*' del modello sorgente cattura un pezzo del nome (anche vuoto); i '*'
   del modello di destinazione si sostituiscono, nell'ordine, con quei pezzi.
   Maiuscole e minuscole non contano nel confronto. Riscritta invece di
   copiare la 4.17, che nei cicli dopo un '*' non controllava la fine del nome
   e poteva leggere oltre la stringa. La ricerca prova tutte le divisioni
   (backtracking), quindi trova la corrispondenza se c'e'. */
#define WR_MAXSTAR 9

static int wr_match(const char *pat, const char *nm, const char **cap_s, int *cap_l, int k)
{
    while (*pat && *pat != '*') {
        if (!*nm || ToLower((UBYTE)*pat) != ToLower((UBYTE)*nm)) return 0;
        pat++; nm++;
    }
    if (!*pat) return (*nm == 0);
    /* *pat == '*' */
    if (k >= WR_MAXSTAR) return 0;
    {
        const char *t;
        for (t = nm; ; t++) {               /* il '*' prende da nm a t */
            if (wr_match(pat + 1, t, cap_s, cap_l, k + 1)) {
                cap_s[k] = nm; cap_l[k] = (int)(t - nm);
                return 1;
            }
            if (!*t) break;
        }
    }
    return 0;
}

getwildrename(sname,dname,name,newn)
char *sname,*dname,*name,*newn;
{
    const char *cap_s[WR_MAXSTAR];
    int cap_l[WR_MAXSTAR], ns = 0, nd = 0, k = 0, len = 0;
    const char *p;

    for (p = sname; *p; p++) if (*p == '*') ns++;
    for (p = dname; *p; p++) if (*p == '*') nd++;
    /* come la 4.17: nella destinazione al massimo tanti '*' quanti nella
       sorgente (un '*' in piu' non saprebbe cosa metterci) */
    if (ns > WR_MAXSTAR || nd > ns) return(0);
    if (!wr_match(sname, name, cap_s, cap_l, 0)) return(0);

    for (p = dname; *p && len < FILEBUF_SIZE - 1; p++) {
        if (*p == '*') {
            int l = cap_l[k];
            if (len + l > FILEBUF_SIZE - 1) l = FILEBUF_SIZE - 1 - len;
            CopyMem((char *)cap_s[k], &newn[len], l);
            len += l; k++;
        }
        else newn[len++] = *p;
    }
    newn[len] = 0;
    return(newn[0] != 0);
}

void filloutcopydata(dir)
struct Directory *dir;
{
    dos_copy_date.ds_Days=dir->date.ds_Days;
    dos_copy_date.ds_Minute=dir->date.ds_Minute;
    dos_copy_date.ds_Tick=dir->date.ds_Tick;
    dos_copy_protection=dir->protection;
    if (dir->comment) strcpy(dos_copy_comment,dir->comment);
    else dos_copy_comment[0]=0;
}

void filloutcopydatafile(fil)
char *fil;
{
    struct FileInfoBlock __aligned fileinfo;

    if (lockandexamine(fil,&fileinfo)) {
        dos_copy_date.ds_Days=fileinfo.fib_Date.ds_Days;
        dos_copy_date.ds_Minute=fileinfo.fib_Date.ds_Minute;
        dos_copy_date.ds_Tick=fileinfo.fib_Date.ds_Tick;
        dos_copy_protection=fileinfo.fib_Protection;
        strcpy(dos_copy_comment,fileinfo.fib_Comment);
    }
}

void update_buffer_stamp(win,true)
int win,true;
{
    struct FileInfoBlock __aligned fib;
    char dirbuf[256];
    struct DirectoryWindow *dirwin;

    if (win==-1 || !(config->dirflags&DIRFLAGS_REREADOLD)) return;

    dirwin=dopus_curwin[win];
    strcpy(dirbuf,str_pathbuffer[win]);
    FOREVER {
        if (true) {
            if (lockandexamine(dirbuf,&fib))
                copy_datestamp(&fib.fib_Date,&dirwin->dirstamp);
            if (!(doparent(dirbuf)) ||
                !(dirwin=findbuffer(dirbuf,win,0,1))) break;
        }
        else {
            if (!(dirwin=dirwin->next) ||
                dirwin==dopus_curwin[win]) break;
            if (Strnicmp(dirwin->directory,dirbuf,strlen(dirbuf))==0) {
                dirwin->dirstamp.ds_Days=0;
                dirwin->dirstamp.ds_Minute=0;
                dirwin->dirstamp.ds_Tick=0;
            }
        }
    }
}

check_key_press(func,code,qual)
struct dopusfunction *func;
USHORT code,qual;
{
    if (!func->function ||
        !func->function[0] ||
        (func->key==0xff && func->qual==0) ||
//        func->key==0 ||
        func->qual!=qual) return(0);
    if (func->key==0xff || func->key==code) return(1);
    return(0);
}
