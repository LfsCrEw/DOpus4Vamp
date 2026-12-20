/* volinfo.c - tipo di filesystem e geometria di un volume (sola lettura) */
#include <exec/types.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>

int main(void)
{
    char si[] = "Work:";
    BPTR lock;
    struct InfoData id;
    ULONG dt;

    if (!(lock = Lock((CONST_STRPTR)si, SHARED_LOCK))) {
        Printf((CONST_STRPTR)"Work: non si blocca\n");
        return 5;
    }
    if (Info(lock, &id)) {
        dt = id.id_DiskType;
        Printf((CONST_STRPTR)"DiskType  : %08lx  (%c%c%c%c)\n", dt,
               (dt>>24)&0xff, (dt>>16)&0xff, (dt>>8)&0xff, dt&0xff);
        Printf((CONST_STRPTR)"Blocchi   : %ld da %ld byte (tot %ld KB)\n",
               (long)id.id_NumBlocks, (long)id.id_BytesPerBlock,
               (long)((double)id.id_NumBlocks * id.id_BytesPerBlock / 1024.0));
        Printf((CONST_STRPTR)"In uso    : %ld blocchi\n", (long)id.id_NumBlocksUsed);
        Printf((CONST_STRPTR)"Stato     : %ld   errori soft: %ld\n",
               (long)id.id_DiskState, (long)id.id_NumSoftErrors);
    }
    UnLock(lock);
    return 0;
}
