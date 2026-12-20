/* opusfile_lib.h - PORT 1.1.2 (20/12/26): le poche funzioni che servono di
 * opusfile.library 1.1 (Matthias Muench; opusfile, libopus, libogg di Xiph.Org,
 * licenza BSD). Offset dal suo SDK (Aminet, util/libs/opusfile.lha). */
#ifndef OPUSFILE_LIB_H
#define OPUSFILE_LIB_H
#include <exec/types.h>
#include <inline/macros.h>

#define OPF_HOLE (-3)       /* pezzo mancante: si va avanti */

#define OPF_Open(path, err) \
      LP2(0x1e, APTR, OPF_Open, const char *, path, a0, int *, err, a1,, OpusFileBase)
#define OPF_Free(of) \
      LP1NR(0x48, OPF_Free, APTR, of, a0,, OpusFileBase)
#define OPF_Channels(of, li) \
      LP2(0x72, int, OPF_Channels, APTR, of, a0, int, li, d0,, OpusFileBase)
#define OPF_PcmTotal(of, li, res) \
      LP3NR(0x9c, OPF_PcmTotal, APTR, of, a0, int, li, d0, long long *, res, a1,, OpusFileBase)
#define OPF_PcmSeek(of, pos) \
      LP2(0xb4, int, OPF_PcmSeek, APTR, of, a0, const long long *, pos, a1,, OpusFileBase)
#define OPF_ReadStereo(of, pcm, n) \
      LP3(0xd2, int, OPF_ReadStereo, APTR, of, a0, WORD *, pcm, a1, int, n, d0,, OpusFileBase)
#endif
