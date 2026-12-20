/* pp_stub.c - PORT ADDITION
 *
 * Sostituto minimo di ppLoadData() di powerpacker.library per le build che non
 * vogliono dipendere da quella libreria. Con DECR_NONE il comportamento
 * originale e' comunque "carica il file cosi' com'e'", quindi lo facciamo
 * davvero: leggiamo il file in un blocco MEMF_CLEAR e restituiamo puntatore e
 * lunghezza. Ritorna 0 = successo (stessa convenzione dell'originale).
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>

ULONG ppLoadData(char *name, ULONG mode, ULONG memflags, APTR *dest, ULONG *size, ...)
{
    BPTR f;
    LONG len, got;
    APTR mem;

    if (!name || !dest || !size)
        return 1;
    if (!(f = Open((STRPTR)name, MODE_OLDFILE)))
        return 1;
    Seek(f, 0, OFFSET_END);
    len = Seek(f, 0, OFFSET_BEGINNING);
    if (len <= 0) {
        Close(f);
        return 1;
    }
    if (!(mem = AllocMem((ULONG)len, memflags & (MEMF_CHIP|MEMF_PUBLIC|MEMF_CLEAR)))) {
        Close(f);
        return 1;
    }
    got = Read(f, mem, len);
    Close(f);
    if (got != len) {
        FreeMem(mem, (ULONG)len);
        return 1;
    }
    *dest = mem;
    *size = (ULONG)len;
    return 0;
}
