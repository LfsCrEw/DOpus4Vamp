/* flacdec_lib.h - PORT 1.1.2 (20/12/26): quello che serve di flacdec.library
 * (Renaud Schweingruber, decoder basato su dr_flac di David Reid).
 * Struttura e offset presi dal suo pacchetto da sviluppatore (Aminet,
 * util/libs/flacdec.lha). La libreria NON e' nel nostro pacchetto: se c'e' in
 * LIBS: si usa, altrimenti DOpus dice che manca. */
#ifndef FLACDEC_LIB_H
#define FLACDEC_LIB_H

#include <exec/types.h>
#include <inline/macros.h>

struct FLACDecInfo {
    ULONG fdi_SampleRate;
    UWORD fdi_Channels;         /* 1..8 */
    UWORD fdi_BitsPerSample;    /* del file: 4..32 (l'uscita e' a 16) */
    ULONG fdi_TotalFramesHi;
    ULONG fdi_TotalFramesLo;    /* 0 = il file non lo dice */
    ULONG fdi_Reserved[4];
};

#define FLACDecOpenFile(name, info) \
      LP2(0x24, APTR, FLACDecOpenFile, CONST_STRPTR, name, a0, struct FLACDecInfo *, info, a1,, FLACDecBase)
#define FLACDecClose(dec) \
      LP1NR(0x2a, FLACDecClose, APTR, dec, a0,, FLACDecBase)
#define FLACDecRead(dec, buf, frames) \
      LP3(0x30, LONG, FLACDecRead, APTR, dec, a0, WORD *, buf, a1, LONG, frames, d0,, FLACDecBase)
#define FLACDecSeek(dec, frame) \
      LP2(0x36, BOOL, FLACDecSeek, APTR, dec, a0, ULONG, frame, d0,, FLACDecBase)

#endif
