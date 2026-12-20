/* do_vamp_ahi.h - PORT ADDITION: definizioni minime di ahi.device
 *
 * Copiate da Work:Coding/WatchDisk/WatchDisk_ahi.h (progetto WatchDisk, che
 * su questa macchina SUONA). Il dev kit AHI non e' installato: qui ci sono
 * solo i tipi e le costanti usati. Layout di struct AHIRequest: NON cambiarlo.
 *
 * Sul V4SA l'audio passa da qui (driver "Arne AHI" 16 bit), non da
 * audio.device (che su questa macchina non accende nessun canale).
 */
#ifndef DO_VAMP_AHI_H
#define DO_VAMP_AHI_H

#include <exec/types.h>
#include <exec/io.h>

#define AHINAME           "ahi.device"
#define AHI_DEFAULT_UNIT  (0U)

#define AHIST_M8S   (0UL)    /* mono  8 bit con segno  */
#define AHIST_M16S  (1UL)    /* mono 16 bit con segno  */
#define AHIST_S8S   (2UL)    /* stereo 8 bit con segno */
#define AHIST_S16S  (3UL)    /* stereo 16 bit con segno */

struct AHIRequest
{
    struct IOStdReq      ahir_Std;
    UWORD                ahir_Version;
    UWORD                ahir_Pad1;
    ULONG                ahir_Private[2];
    ULONG                ahir_Type;
    ULONG                ahir_Frequency;
    LONG                 ahir_Volume;
    LONG                 ahir_Position;
    struct AHIRequest   *ahir_Link;
};

#endif
