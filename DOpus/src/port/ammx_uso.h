/* ammx_uso.h - PORT ADDITION 1.1 (25/11/26): AMMX usato davvero da DOpus.
 *
 * Interruttori per flusso, in ENV:DOpusAMMX (e ENVARC:, li scrive la pagina
 * AMMX del Vampire Center): un numero, somma dei bit qui sotto. Senza la
 * variabile valgono tutti e due accesi (provati identici al 68k il
 * 25/11/26). Senza 68080 l'AMMX non si usa mai, qualunque sia il valore.
 *
 * Ogni funzione fa lo stesso lavoro anche in 68k: chi chiama non deve
 * sapere se c'e' l'AMMX.
 */
#ifndef PORT_AMMX_USO_H
#define PORT_AMMX_USO_H

#include <exec/types.h>

#define AMMX_AUDIO    1     /* WAV: 16 bit little->big endian, 8 bit con segno */
#define AMMX_VISORE   2     /* visore IFF in finestra: piani -> chunky */
#define AMMX_TUTTI    (AMMX_AUDIO | AMMX_VISORE)

int  ammx_c_e(void);                 /* 1 = c'e' un 68080 */
int  ammx_flussi(void);              /* bit accesi (0 senza 68080) */
int  ammx_flussi_impostati(void);    /* il valore scelto, anche senza 68080 */

void ammx_scambia16(const UBYTE *s, UBYTE *d, ULONG nbyte);   /* AMMX_AUDIO */
void ammx_segno8(const UBYTE *s, UBYTE *d, ULONG nbyte);      /* AMMX_AUDIO */
/* AMMX_VISORE: 1 = fatto in AMMX, 0 = chi chiama usi la strada 68k */
int  ammx_p2c(UBYTE *piani[8], ULONG rowbytes, int depth, int w, int h, UBYTE *out);

#endif
