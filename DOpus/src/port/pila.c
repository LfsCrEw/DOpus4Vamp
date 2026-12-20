/* pila.c - PORT ADDITION (14/11/26): stack minimo garantito al programma.
 *
 * Il DOpus originale (SAS/C) si "staccava" in un processo nuovo con lo stack
 * dichiarato in data.c (__stack=16384, Detach di SAS/C). Con GCC quel
 * meccanismo non esiste: __stack non viene letto da nessuno e DOpus girava
 * con lo stack di chi lo lanciava (icona 16000, Shell spesso 4096/8192).
 * Misurato sull'Amiga reale: aprire e chiudere Configura arriva a ~9,3 KB.
 * Sulla macchina di sviluppo non si vedeva perche' StackAttack alza ogni
 * processo a 32000; su un sistema senza StackAttack lo stack poteva finire,
 * con blocco totale (difetto segnalato da un tester: V4 SA, OS 3.2.3, blocco
 * aprendo Configura).
 *
 * Qui main() controlla lo stack che ha e, se e' meno di PILA_MIN, ne prende
 * uno nuovo con StackSwap (port/pila_asm.asm) ed esegue dopus_main() li'.
 * Il programma esce con dopus_esci(): se lo stack e' stato cambiato torna qui
 * con longjmp, rimette lo stack di partenza, libera quello nuovo e solo
 * allora chiama exit()/_exit(): cosi' all'uscita il task ha di nuovo i suoi
 * limiti di stack veri.
 */
#include <exec/types.h>
#include <exec/tasks.h>
#include <exec/memory.h>
#include <proto/exec.h>
#include <setjmp.h>
#include <stdlib.h>

#define PILA_MIN   65536UL

void dopus_main(int, char **);
void pila_esegui(struct StackSwapStruct *, void (*)(void));
void _exit(int);

static struct StackSwapStruct pila_sss;
static jmp_buf pila_salto;
static int     pila_attiva = 0;
static int     pila_modo = 0;       /* 0 = exit(), 1 = _exit() */
static int     p_argc;
static char  **p_argv;

/* gira sullo stack nuovo: qui si torna anche da dopus_esci() */
static void pila_trampolino(void)
{
    pila_attiva = 1;
    if (!setjmp(pila_salto)) dopus_main(p_argc, p_argv);
    pila_attiva = 0;
}

void dopus_esci(int modo)
{
    if (pila_attiva) {
        pila_modo = modo;
        longjmp(pila_salto, 1);
    }
    if (modo) _exit(0);
    exit(0);
}

int main(int argc, char **argv)
{
    struct Task *me = FindTask(NULL);
    ULONG dim = (ULONG)me->tc_SPUpper - (ULONG)me->tc_SPLower;
    APTR mem;

    if (dim >= PILA_MIN || !(mem = AllocMem(PILA_MIN, MEMF_ANY))) {
        dopus_main(argc, argv);          /* stack gia' sufficiente */
        dopus_esci(0);
    }

    p_argc = argc;
    p_argv = argv;
    pila_sss.stk_Lower   = mem;
    pila_sss.stk_Upper   = (ULONG)mem + PILA_MIN;
    pila_sss.stk_Pointer = (APTR)((ULONG)mem + PILA_MIN);

    pila_esegui(&pila_sss, pila_trampolino);

    FreeMem(mem, PILA_MIN);
    if (pila_modo) _exit(0);
    exit(0);
    return 0;
}

/* per la diagnostica (trace): dimensione dello stack in uso */
ULONG pila_dimensione(void)
{
    struct Task *me = FindTask(NULL);

    return (ULONG)me->tc_SPUpper - (ULONG)me->tc_SPLower;
}
