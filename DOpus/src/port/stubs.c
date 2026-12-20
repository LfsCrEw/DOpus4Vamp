/* stubs.c - implementazioni minime delle librerie opzionali.
 *  asyncio: rimpiazzata con DOS sincrono (l'archivio a.out originale non e'
 *  utilizzabile con questa toolchain). Le copie funzionano, senza overlap GUI.
 *  xfd/sysinfo/screennotify: inerti (xad e' di nuovo vera dal 13/11/26).
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <libraries/screennotify.h>
#include <proto/screennotify.h>
#include <proto/sysinfo.h>
#include <proto/xadmaster.h>
#include <proto/xfdmaster.h>
#include <clib/asyncio_protos.h>
#include <libraries/pm.h>


BOOL ScreenNotifySetPort(STRPTR name, struct MsgPort *port) { return FALSE; }
BOOL ScreenNotifyRemovePort(STRPTR name) { return FALSE; }
APTR InitSysInfo(void) { return NULL; }
void FreeSysInfo(APTR h) { }
ULONG GetSysInfoA(APTR h, ULONG tag, ...) { return 0; }
/* PORT (13/11/26): tolta la finta xadRecogFile: gli archivi sono di nuovo
   attivi con xadmaster.library vera (header XAD 12.1 in include/) */
APTR xfdAllocObject(ULONG type) { return NULL; }
void xfdFreeObject(APTR o) { }
BOOL xfdRecogBuffer(struct xfdBufferInfo *x) { return FALSE; }
BOOL xfdDecrunchBuffer(struct xfdBufferInfo *x) { return FALSE; }

APTR OpenAsync(char *name, LONG mode, ULONG size)
{
    return (APTR)Open(name, mode == MODE_WRITE ? MODE_NEWFILE : MODE_OLDFILE);
}
LONG ReadAsync(APTR fh, APTR buf, ULONG len)
{
    if (!fh) return -1;
    return Read((BPTR)fh, buf, (LONG)len);
}
LONG WriteAsync(APTR fh, APTR buf, ULONG len)
{
    if (!fh) return -1;
    return Write((BPTR)fh, buf, (LONG)len);
}
void CloseAsync(APTR fh)
{
    if (fh) Close((BPTR)fh);
}

/* ---- popupmenu (inerti) ---- */
struct PopupMenu *PM_OpenPopupMenu(struct Window *w, ULONG t, ...) { return NULL; }
void PM_FreePopupMenu(struct PopupMenu *pm) { }
void PM_SetItemAttrs(struct PopupMenu *pm, ULONG i, ULONG t, ...) { }
ULONG PM_FindItem(struct PopupMenu *pm, ULONG t, ...) { return 0; }
BOOL PM_ItemChecked(struct PopupMenu *pm, ULONG item) { return FALSE; }

/* ---- altri simboli richiesti dal link ---- */
ULONG GetCpuUsage(APTR handle) { return 0; }
void RemWorkbenchClient(void) { }

int stricmp(const char *a, const char *b)
{
    while (*a && *b) {
        int ca = (*a >= 'A' && *a <= 'Z') ? *a + 32 : *a;
        int cb = (*b >= 'A' && *b <= 'Z') ? *b + 32 : *b;
        if (ca != cb) return ca - cb;
        a++; b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

/* workbench.library: controparte di RemWorkbenchClient */
void AddWorkbenchClient(void) { }

/* simbolo richiesto da libnix (rawkeyconvert.o): non usiamo RawKeyConvert
   con il console device, quindi resta nullo */
APTR ConsoleDevice = 0;
