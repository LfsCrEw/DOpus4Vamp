/* NoCornice - patch per Directory Opus 4 Vampire Edition 1.1.1
 * (10/12/2026, SkIzZoLFs / LfsCrew)
 *
 * Spegne la cornice del cursore da tastiera nelle liste dei file
 * (richiesta di un tester: usa solo il mouse e la cornice copre il nome).
 * Toglie anche le righe "a blocchi" che compaiono trascinando lo slider
 * orizzontale. I tasti del cursore restano attivi.
 *
 * Cosa fa: nel file DirectoryOpus 1.1.1 (561564 byte) scrive 4 byte
 * all'inizio della funzione che disegna la cornice: RTS + NOP al posto
 * di LINK A5,#0. Prima controlla dimensione e byte del punto, poi fa la
 * copia DirectoryOpus.prima_patch (se non c'e' gia').
 *
 *   NoCornice <percorso>/DirectoryOpus          applica
 *   NoCornice <percorso>/DirectoryOpus UNDO     rimette com'era
 *
 * Solo dos.library: niente startup pesante, gira da 68000 in su.
 */
#include <exec/types.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <string.h>

static const char __attribute__((used)) ver[] = "$VER: NoCornice 1.0 (10.12.2026) DOpus4Vamp 1.1.1";

#define DIMENSIONE 561564L
#define PUNTO      0xA1C2L

static const UBYTE originale[20] = {
    0x4e,0x55,0x00,0x00, 0x48,0xe7,0x30,0x3a, 0x24,0x2d,0x00,0x08,
    0x20,0x2d,0x00,0x0c, 0x67,0x1a,0x4a,0x39 };
static const UBYTE nuovo[4] = { 0x4e,0x75,0x4e,0x71 };   /* RTS ; NOP */

static int uguali(const UBYTE *a,const UBYTE *b,int n)
{
    while (n--) if (*a++!=*b++) return 0;
    return 1;
}

static int scrivi_punto(BPTR fh,const UBYTE *dati)
{
    if (Seek(fh,PUNTO,OFFSET_BEGINNING)<0) return 0;
    return Write(fh,(APTR)dati,4)==4;
}

/* copia FILE in FILE.prima_patch, solo se la copia non esiste */
static int copia_sicurezza(char *nome)
{
    char dest[260];
    BPTR in,out,l;
    APTR buf;
    LONG n;
    int ok=0;

    if (strlen(nome)>240) return 0;
    strcpy(dest,nome); strcat(dest,".prima_patch");
    if ((l=Lock((STRPTR)dest,ACCESS_READ))) {
        UnLock(l);
        PutStr("Backup already there: ");
        PutStr(dest); PutStr("\n");
        return 1;
    }
    if (!(buf=AllocVec(32768,MEMF_ANY))) return 0;
    if ((in=Open((STRPTR)nome,MODE_OLDFILE))) {
        if ((out=Open((STRPTR)dest,MODE_NEWFILE))) {
            ok=1;
            while ((n=Read(in,buf,32768))>0)
                if (Write(out,buf,n)!=n) { ok=0; break; }
            if (n<0) ok=0;
            Close(out);
            if (!ok) DeleteFile((STRPTR)dest);
        }
        Close(in);
    }
    FreeVec(buf);
    if (ok) { PutStr("Backup: "); PutStr(dest); PutStr("\n"); }
    return ok;
}

int main(void)
{
    LONG arg[2]={0,0};
    struct RDArgs *rda;
    BPTR fh;
    UBYTE letti[20];
    LONG dim;
    int rc=RETURN_FAIL,patchato;
    char *nome;

    if (!(rda=ReadArgs((STRPTR)"FILE/A,UNDO/S",arg,NULL))) {
        PutStr("Usage: NoCornice <path>/DirectoryOpus [UNDO]\n");
        return RETURN_FAIL;
    }
    nome=(char *)arg[0];

    if (!(fh=Open((STRPTR)nome,MODE_OLDFILE))) {
        PutStr("Cannot open: "); PutStr(nome); PutStr("\n");
        FreeArgs(rda); return RETURN_FAIL;
    }
    Seek(fh,0,OFFSET_END);
    dim=Seek(fh,0,OFFSET_BEGINNING);
    if (dim!=DIMENSIONE || Seek(fh,PUNTO,OFFSET_BEGINNING)<0 || Read(fh,letti,20)!=20) {
        PutStr("This is not DirectoryOpus 1.1.1 (wrong size): nothing changed.\n");
        goto fine;
    }
    patchato=uguali(letti,nuovo,4) && uguali(letti+4,originale+4,16);
    if (!patchato && !uguali(letti,originale,20)) {
        PutStr("Bytes do not match version 1.1.1: nothing changed.\n");
        goto fine;
    }
    Close(fh); fh=0;

    if (arg[1]) {                                       /* UNDO */
        if (!patchato) { PutStr("Cursor frame is already on: nothing to do.\n"); rc=RETURN_OK; goto fine; }
        if ((fh=Open((STRPTR)nome,MODE_OLDFILE)) && scrivi_punto(fh,originale)) {
            PutStr("Done: cursor frame is on again. Restart Directory Opus.\n"); rc=RETURN_OK;
        }
        else PutStr("Write error.\n");
        goto fine;
    }
    if (patchato) { PutStr("Already patched: cursor frame is already off.\n"); rc=RETURN_OK; goto fine; }
    if (!copia_sicurezza(nome)) {
        PutStr("Cannot make the backup: nothing changed.\n");
        goto fine;
    }
    if ((fh=Open((STRPTR)nome,MODE_OLDFILE)) && scrivi_punto(fh,nuovo)) {
        PutStr("Done: cursor frame is off. Restart Directory Opus.\n"); rc=RETURN_OK;
    }
    else PutStr("Write error.\n");

fine:
    if (fh) Close(fh);
    FreeArgs(rda);
    return rc;
}
