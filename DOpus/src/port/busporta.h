/* busporta.h - PORT 1.1.2 (20/12/26): trovare la porta del NOSTRO DOpus.
 *
 * Con Directory Opus 5 aperto "DOPUS.1" e' la sua porta e la nostra e'
 * "DOPUS.2": il bus mandava il suo messaggio (che non e' un RexxMsg) a DOpus 5
 * -> Software Failure 80000006 (segnalazione di Andreas, autore di Amigent).
 *
 * DirectoryOpus ora crea anche una porta "segnaposto", DOPUS4_SEGNAPOSTO:
 * nessuno ci scrive, dice solo quale processo siamo. La porta giusta e' la
 * DOPUS.n che appartiene allo stesso processo di un segnaposto.
 */
#ifndef BUSPORTA_H
#define BUSPORTA_H

#include <exec/ports.h>
#include <exec/execbase.h>
#include <proto/exec.h>
#include <string.h>

#define DOPUS4_SEGNAPOSTO "DOpus4Vamp"

extern struct ExecBase *SysBase;

/* NOME (almeno 8 byte) riceve "DOPUS.n".
   1 = trovata; 0 = DOpus 4 non c'e'; -1 = c'e' una DOPUS.n ma non e' un
   DOpus4 1.1.2 (e' DOpus 5, o un DOpus4 piu' vecchio): non scriverle. */
static int bus_trova_porta(char *nome)
{
    struct MsgPort *p;
    struct Node *n;
    int i,esito=0;

    Forbid();
    for (i=1;i<10 && esito<1;i++) {
        strcpy(nome,"DOPUS.1");
        nome[6]=(char)('0'+i);
        if (!(p=FindPort((CONST_STRPTR)nome))) continue;
        esito=-1;
        for (n=SysBase->PortList.lh_Head;n->ln_Succ;n=n->ln_Succ)
            if (n->ln_Name && !strcmp(n->ln_Name,DOPUS4_SEGNAPOSTO) &&
                ((struct MsgPort *)n)->mp_SigTask==p->mp_SigTask) { esito=1; break; }
    }
    Permit();
    if (esito<1) nome[0]=0;
    return esito;
}

#endif
