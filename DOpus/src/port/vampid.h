/* vampid.h - PORT ADDITION (13/11/26): "c'e' un Vampire?" in UN posto solo.
 *
 * DOpus4 Vampire deve funzionare anche fuori dal Vampire (PiStorm,
 * acceleratrici 68020..68060, emulatori) senza perdere nulla sul Vampire:
 * le parti specifiche si accendono solo se questo controllo risponde si'.
 *
 * Regola: il 68080 imposta il bit 10 di ExecBase->AttnFlags (AFF_68080 nel
 * SDK Apollo; su questa macchina AttnFlags = 0x847F). Solo se c'e' quel bit
 * si leggono i registri Apollo (a 16 bit, vedi SAGA-doc):
 *   $DFF3FC  VAMPIRE VERSION: scheda (byte alto) | moltiplicatore
 * PORT 1.1.3 (23/12/26): la A6000 e' la scheda 8 e il vecchio limite 1..7 la
 * lasciava fuori (Realstar). Decide il bit 10; la scheda basta che non sia 0
 * o $FF, cosi' funzionano anche le schede future.
 * Senza il bit 10 NON si legge nessun registro: su altre macchine quegli
 * indirizzi restituiscono valori a caso (es. About diceva "68080" per sbaglio).
 */
#ifndef PORT_VAMPID_H
#define PORT_VAMPID_H

#include <exec/types.h>
#include <exec/execbase.h>

#define VAMPID_AFF_68080   (1U << 10)
#define VAMPID_REG_VERSION ((volatile UWORD *)0x00DFF3FC)

/* nome corto della scheda (ApolloKnowledgeBase, core/saga-registers/system.md) */
static inline const char *vamp_nome_scheda(int card)
{
    static const char * const nome[9] = { "Apollo", "V600", "V500", "V4", "V4-1200",
                                          "V4SA", "V1200", "V4-600", "A6000" };

    return nome[(card >= 1 && card <= 8) ? card : 0];
}

/* 1 = Vampire (68080 + scheda Apollo); in *ver il registro VERSION */
static inline int vamp_rilevato(UWORD *ver)
{
    extern struct ExecBase *SysBase;
    UWORD v, card;

    if (!(SysBase->AttnFlags & VAMPID_AFF_68080)) return 0;
    v = *VAMPID_REG_VERSION;
    card = (v >> 8) & 0xFF;
    if (card == 0 || card == 0xFF) return 0;
    if (ver) *ver = v;
    return 1;
}

#endif
