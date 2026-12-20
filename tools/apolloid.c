/* apolloid.c - registri Apollo/Vampire (indice SAGA-doc) */
#include <exec/types.h>
#include <exec/execbase.h>
#include <proto/exec.h>
#include <proto/dos.h>

int main(void)
{
    volatile UWORD *core   = (UWORD *)0xDFF3EA;   /* CORE REVISION   */
    volatile UWORD *sagacr = (UWORD *)0xDFF3EC;   /* SAGA CONTROL REG*/
    volatile UWORD *vamp   = (UWORD *)0xDFF3FC;   /* VAMPIRE VERSION */
    volatile UWORD *chip   = (UWORD *)0xDFF3F0;   /* CHIP ID (4 word)*/

    Printf((CONST_STRPTR)"AttnFlags       : %08lx\n", (ULONG)(*(struct ExecBase **)4)->AttnFlags);
    Printf((CONST_STRPTR)"DFF3EA core rev : %04lx  (letto 2 volte %04lx)\n", (ULONG)core[0], (ULONG)core[0]);
    Printf((CONST_STRPTR)"DFF3FC vampire  : %04lx  card=%ld clock=%ld\n",
        (ULONG)vamp[0], (long)(vamp[0] >> 8), (long)(vamp[0] & 0xFF));
    Printf((CONST_STRPTR)"DFF3F0 chip id  : %04lx %04lx %04lx %04lx\n",
        (ULONG)chip[0], (ULONG)chip[1], (ULONG)chip[2], (ULONG)chip[3]);
    Printf((CONST_STRPTR)"DFF3EC saga ctrl: %04lx\n", (ULONG)sagacr[0]);
    return 0;
}
