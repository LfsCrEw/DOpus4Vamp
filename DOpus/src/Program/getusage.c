#include <proto/exec.h>
#include <exec/execbase.h>


ULONG oldidle = 0;
ULONG olddisp = 0;

int getusage(void)
{
    LONG idlediff, dispdiff;
    
    idlediff = SysBase->IdleCount - oldidle;
    dispdiff = SysBase->DispCount - olddisp;
    
    oldidle = SysBase->IdleCount;
    olddisp = SysBase->DispCount;

    /* PORT (12/11/26): contatori fermi (due chiamate ravvicinate, oppure uno
       scheduler come Executive che non aggiorna IdleCount/DispCount) davano
       0/0 -> guru 8000 0005 chiudendo la barra iconificata con "Annulla".
       0 = "nessuna misura": main11.c tiene il valore precedente. */
    if (idlediff + dispdiff <= 0) return 0;
    return (dispdiff * 100 / (idlediff + dispdiff));
    
}
