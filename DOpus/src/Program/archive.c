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
#include <proto/xadmaster.h>
#include "vloc.h"

#define EXALL_NUM 40   /* PORT: era 2 (~400 byte di buffer). Misurato con
                          tools/bench.c su SYS:C (280 voci): ExAll passa da
                          ~2.0 ms a 1.35 ms con 8 KB, oltre non guadagna.
                          40 * ~200 byte = ~8 KB di buffer. */

int readarchive(struct DirectoryWindow *dir,int win)
{
   BPTR lock;
   long len, i;
   struct xadFileInfo *xfi;
   struct DateStamp ds;
   unsigned char arcname[256], arcdir[256], buf[FILEBUF_SIZE], buf2[FILEBUF_SIZE],*c;
   int type;

   strcpy(arcdir,"");
D(bug("readarchive: %s\n",dir->directory)); //Delay(100);
   strcpy(arcname, dir->directory);
   if (len = strlen(arcname)) if (arcname[len-1] == '/') arcname[len-1] = 0;
   while(!(lock = Lock(arcname, ACCESS_READ)))
    {
     c = FilePart(arcname);
     if (c == arcname) return 0;
     if (c > arcname) *(c-1) = 0;
     strcpy(arcdir,dir->directory+(int)c-(int)arcname);
    }
   len = strlen(arcdir);
//D(bug("arcdir: %s\n",arcdir));
   UnLock(lock);
   if (! dir->xai)
    {
     dostatustext(globstring[STR_OPENING_ARCHIVE]);//HUX
     if (dir->xadfh = Open(arcname, MODE_OLDFILE))
      {
       if (dir->xai = xadAllocObjectA(XADOBJ_ARCHIVEINFO, NULL))
        {
D(bug("Allocated dir->xai: %lx\nOpening the archive...\n",dir->xai));
         if (xadGetInfo(dir->xai, XAD_INFILEHANDLE, (Tag)dir->xadfh, TAG_DONE) == 0)
          {
D(bug("done\n"));
           dir->flags |= DWF_ARCHIVE;
          }
         else
          {
D(bug("failed\n"));
           xadFreeObjectA(dir->xai, NULL);
           dir->xai = NULL;
           Close(dir->xadfh);
           dir->xadfh = 0;   /* PORT: e' un BPTR */
           return(0);
          }
        }
       else
        {
         Close(dir->xadfh);
         dir->xadfh = 0;   /* PORT: e' un BPTR */
         return(0);
        }
      }
     else return(0);
    }
   else D(bug("dir->xai present: %lx\n",dir->xai));
//D(bug("archive: %s\tarcdir: %s\n",arcname,arcdir));
   if (xfi = dir->xai->xai_FileInfo)
    {
//D(bug("xfi = %lx\n",xfi));
     buf2[0]=0;
     while (xfi)
      {
//D(bug("Object: %s\n",xfi->xfi_FileName));
//           if ((len == 0) || (strncmp(arcdir,xfi->xfi_FileName,len) != 0))
        {
         c = xfi->xfi_FileName;
//D(bug("arcdir: %s (%ld)\n",arcdir,len));
         for (i = 0; arcdir[i] == xfi->xfi_FileName[i]; i++) c++;
         if (i >= len)
          {
           for (i = 0; *c && (*c != '/') && (i < (FILEBUF_SIZE-1)); i++, c++) buf[i] = *c;
           buf[i] = 0;

//D(bug("dir cut: %s\n",buf));
           if (Stricmp(buf,buf2))
            {
//D(bug("readarchive/add: %s\n",buf));
             if (*c == '/') type = ST_USERDIR;
             else type = ST_FILE;

             if ((xfi->xfi_Flags & XADFIF_DIRECTORY)==XADFIF_DIRECTORY) type = ST_USERDIR;

             xadConvertDates(XAD_DATEXADDATE, (Tag)&xfi->xfi_Date, XAD_GETDATEDATESTAMP, (Tag)&ds, TAG_END);

             addfile(dir, win, buf,
                     type > 0 ? -1 : (long long)(ULONG)xfi->xfi_Size,
                     type,
                     &ds, xfi->xfi_Comment, xfi->xfi_Protection, 0,
                     FALSE, NULL, NULL, xfi->xfi_OwnerUID, xfi->xfi_OwnerGID);
             strcpy(buf2,buf);
            }
          }
        }
       xfi = xfi -> xfi_Next;
      }
     dostatustext(globstring[STR_OKAY_TITLE]); //HUX
//     dostatustext("OK");
     return(1);
    }
   return(0);
}

void freearchive(struct DirectoryWindow *dir)
{
 if (dir->xai)
  {
D(bug("Freeing dir->xai: %lx\n",dir->xai));
   xadFreeInfo(dir->xai);
   if (dir->xadfh) Close(dir->xadfh);
   dir->xadfh = 0;   /* PORT: e' un BPTR */
   xadFreeObject(dir->xai, TAG_END);
   dir->xai = NULL;
  }
}

BOOL unarcfiledir(const struct DirectoryWindow *dir, const char *path, char *namebuf, const char *file)
{
 if (dir->xai)
  {
   if (dir->xadfh)
    {
     struct xadFileInfo *xfi;
     char arcname[256], arcdir[256], *c;
     int i;

     if (NameFromFH(dir->xadfh,arcname,256))
      {
       c = strstr(dir->directory,FilePart(arcname));
       if (c) for (; c && (*c != '/'); c++);
       if (c) c++;
       strcpy(arcdir,c?c:"");
      }
     else
      {
       BPTR lock;

       strcpy(arcdir,"");
    //D(bug("Get dir: %s\n",dir->directory));
       strcpy(arcname, dir->directory);
       if (i = strlen(arcname)) if (arcname[i-1] == '/') arcname[i-1] = 0;
       while(!(lock = Lock(arcname, ACCESS_READ)))
        {
         c = FilePart(arcname);
         if (c > arcname) *(c-1) = 0;
         strcpy(arcdir,dir->directory+(int)c-(int)arcname);
        }
       UnLock(lock);
      }
     AddPart(arcdir,file,256);
     strcpy(namebuf,"dopustmp");
     lsprintf(arcname,"%08lx",GetUniqueID());
     strcat(namebuf,arcname);
     c = strchr(file,'.');
     if (c) strcat(namebuf,c);
     strcpy(arcname,path);
     strcat(arcname,namebuf);
     for (xfi = dir->xai->xai_FileInfo; xfi; xfi = xfi->xfi_Next) if (LStrCmp(xfi->xfi_FileName,arcdir) == 0) break;
     if (xfi) if (!(xadFileUnArc(dir->xai,XAD_ENTRYNUMBER,xfi->xfi_EntryNumber,XAD_OUTFILENAME,(ULONG)arcname,TAG_END))) return TRUE;
    }
  }
 return FALSE;
}


/* PORT 1.1 (26/11/26): ARCHIVI COME CARTELLE - il modo per entrarci.
   Idea presa da DOpus Ultimate (tommysammy), codice scritto da zero.
   La lettura vera e' readarchive() qui sopra (4.16/4.17). */
UWORD dopus_clic_qual=0;   /* qualificatori dell'ultimo clic nelle liste */

/* 1 = e' un archivio di FILE riconosciuto da xadmaster ed e' stato aperto
   nella lista win. Non per i programmi (si lanciano) ne' per le immagini
   disco (DMS ecc.: niente elenco di file). */
int entra_archivio(int win,char *path,char *name)
{
    char buf[256];
    BPTR fh;
    LONG len,r;
    ULONG *mem;
    struct xadClient *cl=NULL;

    if (win<0 || !OpenXADlib()) return 0;
    strcpy(buf,path);
    TackOn(buf,name,256);
    if (!(fh=Open(buf,MODE_OLDFILE))) return 0;
    len=xadMasterBase->xmb_RecogSize;
    if (len<4) len=4;
    if ((mem=AllocMem(len,MEMF_ANY|MEMF_CLEAR))) {
        r=Read(fh,mem,len);
        if (r>=4 && mem[0]!=0x3F3) cl=xadRecogFileA(r,mem,NULL);
        FreeMem(mem,len);
    }
    Close(fh);
    if (!cl || !(cl->xc_Flags&XADCF_FILEARCHIVER)) return 0;
    dtrace("ARCHIVIO: entro\n");
    strcpy(str_pathbuffer[win],buf);
    startgetdir(win,SGDFLAGS_CANMOVEEMPTY|SGDFLAGS_CANCHECKBUFS);
    return 1;
}

/* comando EnterArchive: il primo file selezionato della lista attiva */
void entra_archivio_selezionato(void)
{
    int win=data_active_window;
    struct Directory *f;
    char nome[FILEBUF_SIZE];

    for (f=dopus_curwin[win]->firstentry;f;f=f->next)
        if (f->selected && ENTRYTYPE(f->type)==ENTRY_FILE) break;
    if (!f) { dostatustext(globstring[STR_SELECT_A_FILE]); return; }
    strcpy(nome,f->name);
    if (dopus_curwin[win]->flags&DWF_ARCHIVE || !entra_archivio(win,str_pathbuffer[win],nome))
        dostatustext(globstring[STR_OPERATION_NOT_SUPPORTED]);
}

/* 1 = la lista e' un archivio: niente modifiche (xadmaster sa solo leggere) */
int archivio_sola_lettura(int win)
{
    if (win<0 || !(dopus_curwin[win]->flags&DWF_ARCHIVE)) return 0;
    /* 27/11/26: la riga di stato veniva coperta subito (l'utente non vedeva
       nulla): requester, una volta per operazione */
    simplerequest(S(VS_ARC_SOLALETTURA),str_okaystring,NULL);
    return 1;
}
