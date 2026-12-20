/* stackmark.c - PORT ADDITION (14/11/26): quanto stack usano davvero i task
 * di DOpus (sospetto del blocco totale segnalato da un tester).
 *
 *   StackMark FILL    riempie con un motivo la parte LIBERA dello stack
 *                     (sotto il puntatore attuale, con 256 byte di margine)
 *                     di ogni task di DOpus
 *   StackMark CHECK   per ogni task: dimensione, uso attuale e uso massimo
 *                     da quando si e' fatto FILL
 *
 * Task considerati: nome che inizia con "dopus" (maiuscole o no),
 * "DirectoryOpus", "ConfigOpus".
 *
 * Perche' e' sicuro: tutto si fa sotto Forbid(), quando gli altri task sono
 * fermi; si scrive solo SOTTO il loro puntatore di stack salvato (zona non
 * in uso). Gli interrupt del 68k usano lo stack supervisore, non quello del
 * task.
 */
#include <exec/types.h>
#include <exec/execbase.h>
#include <exec/tasks.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <string.h>

#define MOTIVO   0x5354414BUL     /* "STAK" */
#define MARGINE  256
#define MAXT     24

extern struct ExecBase *SysBase;

struct ris {
    char  nome[32];
    ULONG dim, ora, massimo;
    int   segnato;
};

static struct ris r[MAXT];
static int nr;

/* confronto senza maiuscole sui primi n caratteri (n<0: tutta la stringa) */
static int uguali(const char *a, const char *b, int n)
{
    char x, y;

    while (n--) {
        x = *a++; y = *b++;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return 0;
        if (!x) return 1;
    }
    return 1;
}

static int interessa(const char *n)
{
    if (!n) return 0;
    if (uguali(n, "dopus", 5)) return 1;
    if (!strcmp(n, "DirectoryOpus")) return 1;
    if (!strcmp(n, "ConfigOpus")) return 1;
    return 0;
}

static void lavora(struct Task *t, int riempi)
{
    ULONG *lo = (ULONG *)(((ULONG)t->tc_SPLower + 3) & ~3UL);
    ULONG *sp = (ULONG *)t->tc_SPReg;
    ULONG  up = (ULONG)t->tc_SPUpper;
    ULONG *p;
    struct ris *x;

    if (nr >= MAXT || !interessa(t->tc_Node.ln_Name)) return;
    if ((ULONG)sp <= (ULONG)lo || (ULONG)sp > up) return;
    x = &r[nr++];
    strncpy(x->nome, t->tc_Node.ln_Name, 31);
    x->nome[31] = 0;
    x->dim = up - (ULONG)t->tc_SPLower;
    x->ora = up - (ULONG)sp;

    if (riempi) {
        ULONG *fine = (ULONG *)(((ULONG)sp - MARGINE) & ~3UL);
        for (p = lo; p < fine; p++) *p = MOTIVO;
        x->segnato = 1;
        x->massimo = x->ora;
    }
    else {
        p = lo;
        while (p < sp && *p == MOTIVO) p++;
        x->segnato = (p != lo);
        x->massimo = up - (ULONG)p;
    }
}

static void giro(struct List *l, int riempi)
{
    struct Node *n;

    for (n = l->lh_Head; n->ln_Succ; n = n->ln_Succ)
        lavora((struct Task *)n, riempi);
}

int main(void)
{
    int riempi, i;
    char *a = (char *)GetArgStr();     /* argv del crt0 non e' affidabile */

    while (a && (*a == ' ' || *a == '\t')) a++;
    if (!a || !(uguali(a, "FILL", 4) || uguali(a, "CHECK", 5))) {
        Printf((STRPTR)"uso: StackMark FILL | CHECK\n");
        return 5;
    }
    riempi = uguali(a, "FILL", 4);

    nr = 0;
    Forbid();
    giro(&SysBase->TaskWait, riempi);
    giro(&SysBase->TaskReady, riempi);
    Permit();

    if (!nr) {
        Printf((STRPTR)"nessun task di DOpus trovato\n");
        return 5;
    }
    Printf((STRPTR)"%-22s %8s %8s %8s %5s\n", (ULONG)"task", (ULONG)"stack",
           (ULONG)"ora", (ULONG)"massimo", (ULONG)"%");
    for (i = 0; i < nr; i++) {
        if (!r[i].segnato && !riempi)
            Printf((STRPTR)"%-22s %8ld %8ld %8s   motivo assente: FILL non fatto o STACK USATO TUTTO\n",
                   (ULONG)r[i].nome, r[i].dim, r[i].ora, (ULONG)"?");
        else
            Printf((STRPTR)"%-22s %8ld %8ld %8ld %4ld%%%s\n",
                   (ULONG)r[i].nome, r[i].dim, r[i].ora, r[i].massimo,
                   r[i].massimo * 100 / (r[i].dim ? r[i].dim : 1),
                   (ULONG)(r[i].massimo + MARGINE >= r[i].dim ? "  <-- AL LIMITE" : ""));
    }
    return 0;
}
