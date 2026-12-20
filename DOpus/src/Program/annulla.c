/*
 * annulla.c - PORT 1.1 (26/11/26): comando interno "Undo".
 *
 * Diario dell'ULTIMA operazione sui file (tutte le voci di un solo comando):
 * Rename, Move nello stesso volume (e' un Rename), Comment, Protect e
 * MakeDir. Undo chiede conferma e rifa' tutto al contrario, dall'ultima
 * voce alla prima. Copy, Delete e Move fra volumi diversi NON si annullano
 * (servirebbe tenere copie dei file): il diario si svuota.
 */
#include "dopus.h"
#include "vloc.h"

#define U_MAX   64
#define U_RIN   1       /* a -> b rinominato */
#define U_COM   2       /* commento di a, vecchio in b */
#define U_PROT  3       /* protezioni di a, vecchie in v */
#define U_DIR   4       /* cartella a creata */

static struct { int tipo; char a[256], b[256]; ULONG v; } u_voci[U_MAX];
static int u_n = 0, u_pieno = 0;

void annulla_nuovo(void)                 /* nuovo comando: diario vuoto */
{
    u_n = 0; u_pieno = 0;
}

static void u_metti(int tipo, const char *a, const char *b, ULONG v)
{
    if (u_n >= U_MAX) { u_pieno = 1; return; }
    u_voci[u_n].tipo = tipo;
    strncpy(u_voci[u_n].a, a, 255); u_voci[u_n].a[255] = 0;
    strncpy(u_voci[u_n].b, b ? b : "", 255); u_voci[u_n].b[255] = 0;
    u_voci[u_n].v = v;
    u_n++;
}

static int u_esamina(const char *nome, struct FileInfoBlock *fib)
{
    BPTR l;
    int ok = 0;

    if ((l = Lock((STRPTR)nome, ACCESS_READ))) { ok = Examine(l, fib) ? 1 : 0; UnLock(l); }
    return ok;
}

LONG annulla_rename(char *da, char *a)
{
    LONG r = Rename((STRPTR)da, (STRPTR)a);
    if (r) u_metti(U_RIN, da, a, 0);
    return r;
}

LONG annulla_commento(char *nome, char *nuovo)
{
    struct FileInfoBlock __aligned fib;
    int c = u_esamina(nome, &fib);
    LONG r = SetComment((STRPTR)nome, (STRPTR)nuovo);
    if (r && c) u_metti(U_COM, nome, fib.fib_Comment, 0);
    return r;
}

LONG annulla_protezione(char *nome, ULONG nuova)
{
    struct FileInfoBlock __aligned fib;
    int c = u_esamina(nome, &fib);
    LONG r = SetProtection((STRPTR)nome, nuova);
    if (r && c) u_metti(U_PROT, nome, NULL, (ULONG)fib.fib_Protection);
    return r;
}

void annulla_cartella(char *nome)         /* dopo un CreateDir riuscito */
{
    u_metti(U_DIR, nome, NULL, 0);
}

void annulla_esegui(void)
{
    char msg[200];
    int i, ok = 0, ko = 0;

    if (!u_n) { dostatustext(S(VS_UNDO_NIENTE)); return; }
    lsprintf(msg, S(VS_UNDO_DOMANDA), (long)u_n);
    if (u_pieno) strcat(msg, S(VS_UNDO_PIENO));
    if (!simplerequest(msg, S(VS_UNDO_SI), S(VS_UNDO_NO), NULL)) return;

    for (i = u_n - 1; i >= 0; i--) {
        LONG r = 0;
        switch (u_voci[i].tipo) {
            case U_RIN:  r = Rename((STRPTR)u_voci[i].b, (STRPTR)u_voci[i].a); break;
            case U_COM:  r = SetComment((STRPTR)u_voci[i].a, (STRPTR)u_voci[i].b); break;
            case U_PROT: r = SetProtection((STRPTR)u_voci[i].a, u_voci[i].v); break;
            case U_DIR:  r = DeleteFile((STRPTR)u_voci[i].a); break;   /* solo se vuota */
        }
        if (r) ok++; else ko++;
    }
    u_n = 0; u_pieno = 0;
    for (i = 0; i < 2; i++) if (str_pathbuffer[i][0]) startgetdir(i, 0);
    lsprintf(msg, S(VS_UNDO_FATTO), (long)ok, (long)ko);
    dostatustext(msg);
}
