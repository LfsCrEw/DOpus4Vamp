/* bigsize.c - PORT 1.1.1 (30/11/26): misura vera dei file da 4 GB in su
 *
 * Il FileInfoBlock ha la misura a 32 bit. Un filesystem che tiene file piu'
 * grandi (WinUAE directory, alcune reti) mette 0xFFFFFFFF = "4 GB o piu'".
 * Solo per quel valore si chiede la misura vera col pacchetto di MorphOS
 * ACTION_EXAMINE_OBJECT64 (26408): stessi argomenti di EXAMINE_OBJECT, la
 * misura a 64 bit torna nella parte riservata del FIB (byte 228 = parte
 * alta, 232 = parte bassa). Chi non conosce il pacchetto risponde "azione
 * sconosciuta" e resta il valore a 32 bit. Idea presa da DOpus 4.20.
 * Le liste normali non costano nulla: si chiede solo per 0xFFFFFFFF.
 */
#include "dopus.h"

#define ACTION_EXAMINE_OBJECT64 26408
#define FIB64_ALTO  228
#define FIB64_BASSO 232

/* misura a 64 bit di PATH, -1 se il filesystem non lo sa dire */
long long misura_vera(char *path)
{
    BPTR lock;
    struct FileInfoBlock *fib;
    struct MsgPort *port;
    long long size=-1;

    if (!path || !path[0]) return -1;
    if (!(lock=Lock(path,ACCESS_READ))) return -1;
    if ((fib=(struct FileInfoBlock *)AllocDosObject(DOS_FIB,NULL))) {
        port=((struct FileLock *)BADDR(lock))->fl_Task;
        if (port) {
            UBYTE *b=(UBYTE *)fib;
            int i;
            for (i=0;i<8;i++) b[FIB64_ALTO+i]=0;
            if (DoPkt(port,ACTION_EXAMINE_OBJECT64,(LONG)lock,(LONG)MKBADDR(fib),0,0,0)) {
                ULONG hi=*(ULONG *)(b+FIB64_ALTO),lo=*(ULONG *)(b+FIB64_BASSO);
                long long v=((long long)hi<<32)|lo;
                /* si crede solo a una risposta davvero piu' grande del campo a 32 bit */
                if (v>=0xFFFFFFFFLL) size=v;
            }
        }
        FreeDosObject(DOS_FIB,fib);
    }
    UnLock(lock);
    return size;
}

/* misura di un file gia' esaminato: il campo a 32 bit senza segno, oppure
   quella vera se il campo e' pieno. DIR+NOME o solo NOME (percorso intero). */
long long misura_fib(char *dir,char *nome,struct FileInfoBlock *f)
{
    long long v=FIBSIZE(*f);

    if (f->fib_DirEntryType<0 && (ULONG)f->fib_Size==0xFFFFFFFFUL) {
        char path[300];
        long long big;
        if (dir && dir[0]) StrCombine(path,dir,nome,300);
        else LStrnCpy(path,nome,299);
        if ((big=misura_vera(path))>=0) v=big;
    }
    return v;
}
