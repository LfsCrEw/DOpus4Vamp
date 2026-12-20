/* amigent.c - PORT ADDITION 1.1 (25/11/26), vedi amigent.h.
 *
 * Solo exec, dos e rexxsyslib: nessuna libc, si usa in DirectoryOpus,
 * DOpusCmd, AgenteIA e Vampire Center. La base di rexxsyslib e' PRIVATA
 * (DirectoryOpus ha gia' la sua RexxSysBase).
 */
#include <exec/types.h>
#include <exec/ports.h>
#include <rexx/storage.h>
#include <rexx/rxslib.h>
#define RexxSysBase am_rxbase
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/rexxsyslib.h>
#include "amigent.h"

struct RxsLib *am_rxbase = NULL;
static int am_muto = 0;        /* non ha risposto una volta: non si chiede piu' */

static int am_len(const char *s) { int n = 0; while (s[n]) n++; return n; }

int amigent_presente(void)
{
    struct MsgPort *p;

    if (am_muto) return 0;
    Forbid();
    p = FindPort((STRPTR)"AMIGENT");
    Permit();
    return p != NULL;
}

int amigent_cmd(const char *cmd, char *out, int max)
{
    struct MsgPort *rp, *p;
    struct RexxMsg *rm;
    int i, ok = -1, mandato = 0;

    if (out && max > 0) out[0] = 0;
    if (am_muto || !amigent_presente()) return 0;
    if (!am_rxbase && !(am_rxbase = (struct RxsLib *)OpenLibrary((CONST_STRPTR)"rexxsyslib.library", 36)))
        return 0;
    if (!(rp = CreateMsgPort())) return 0;
    if (!(rm = CreateRexxMsg(rp, NULL, NULL))) { DeleteMsgPort(rp); return 0; }
    rm->rm_Args[0] = (STRPTR)CreateArgstring((STRPTR)cmd, am_len(cmd));
    rm->rm_Action = RXCOMM | RXFF_RESULT;
    if (!rm->rm_Args[0]) { DeleteRexxMsg(rm); DeleteMsgPort(rp); return 0; }

    Forbid();
    if ((p = FindPort((STRPTR)"AMIGENT"))) { PutMsg(p, (struct Message *)rm); mandato = 1; }
    Permit();
    if (!mandato) {
        DeleteArgstring((UBYTE *)rm->rm_Args[0]);
        DeleteRexxMsg(rm); DeleteMsgPort(rp);
        return 0;
    }

    /* risposta entro ~1 s (50 x 1/50 s) */
    for (i = 0; i < 50; i++) {
        if (GetMsg(rp)) { ok = 1; break; }
        Delay(1);
    }
    if (ok != 1) {
        /* amigentd ha il messaggio e non risponde: non lo si puo' liberare.
           Si lascia tutto com'e' e non lo si interroga piu'. */
        am_muto = 1;
        return -1;
    }
    if (rm->rm_Result1 == 0 && rm->rm_Result2) {
        char *r = (char *)rm->rm_Result2;
        if (out && max > 0) {
            for (i = 0; r[i] && i < max - 1; i++) out[i] = r[i];
            out[i] = 0;
        }
        DeleteArgstring((UBYTE *)rm->rm_Result2);
    }
    else ok = (rm->rm_Result1 == 0) ? 1 : -1;
    DeleteArgstring((UBYTE *)rm->rm_Args[0]);
    DeleteRexxMsg(rm);
    DeleteMsgPort(rp);
    return ok;
}

int amigent_versione(char *out, int max)
{
    char b[80];
    int i = 0, k = 0;

    out[0] = 0;
    if (amigent_cmd("VERSION", b, sizeof(b)) != 1) return 0;
    /* "amigentd 1.5.0 (21.11.2026)" -> "1.5.0" */
    while (b[i] && b[i] != ' ') i++;
    while (b[i] == ' ') i++;
    while (b[i] && b[i] != ' ' && k < max - 1) out[k++] = b[i++];
    out[k] = 0;
    return k > 0;
}

int amigent_agenti(char *primo_ind, int max)
{
    char b[512];
    int i = 0, n = 0;

    if (primo_ind && max > 0) primo_ind[0] = 0;
    if (amigent_cmd("CLIENTS", b, sizeof(b)) != 1) return 0;
    while (b[i]) {
        char ind[48];
        int k = 0;
        /* tipo */
        while (b[i] && b[i] != '\t' && b[i] != '\n') i++;
        if (b[i] == '\t') i++;
        /* indirizzo */
        while (b[i] && b[i] != '\t' && b[i] != '\n' && k < 47) ind[k++] = b[i++];
        ind[k] = 0;
        while (b[i] && b[i] != '\n') i++;
        if (b[i] == '\n') i++;
        if (k > 0 && !(ind[0] == '1' && ind[1] == '2' && ind[2] == '7' && ind[3] == '.')) {
            if (n == 0 && primo_ind) {
                int j;
                for (j = 0; ind[j] && j < max - 1; j++) primo_ind[j] = ind[j];
                primo_ind[j] = 0;
            }
            n++;
        }
    }
    return n;
}

int amigent_occupato(void)
{
    char b[80];
    int i;

    if (amigent_cmd("BUSY", b, sizeof(b)) != 1) return 0;
    for (i = 0; b[i]; i++)
        if (b[i] != ' ' && b[i] != '\n' && b[i] != '\t' && b[i] != '0') return 1;
    return 0;
}

int amigent_aspetta_libero(int decimi)
{
    while (decimi-- > 0) {
        if (!amigent_occupato()) return 1;
        Delay(5);
    }
    return !amigent_occupato();
}

void amigent_pausa(int secondi)
{
    char c[24];
    int k = 0, v = secondi, i;
    char num[12];

    if (secondi <= 0) { amigent_cmd("RESUME", NULL, 0); return; }
    c[k++] = 'P'; c[k++] = 'A'; c[k++] = 'U'; c[k++] = 'S'; c[k++] = 'E'; c[k++] = ' ';
    i = 0;
    do { num[i++] = (char)('0' + v % 10); v /= 10; } while (v && i < 10);
    while (i) c[k++] = num[--i];
    c[k] = 0;
    amigent_cmd(c, NULL, 0);
}
