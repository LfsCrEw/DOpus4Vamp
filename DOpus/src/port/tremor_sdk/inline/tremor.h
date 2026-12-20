/* Automatically generated header (sfdc 1.13)! Do not edit! */

#ifndef _INLINE_TREMOR_H
#define _INLINE_TREMOR_H

#ifndef _SFDC_VARARG_DEFINED
#define _SFDC_VARARG_DEFINED
#ifdef __HAVE_IPTR_ATTR__
typedef APTR _sfdc_vararg __attribute__((iptr));
#else
typedef ULONG _sfdc_vararg;
#endif /* __HAVE_IPTR_ATTR__ */
#endif /* _SFDC_VARARG_DEFINED */

#ifndef __INLINE_MACROS_H
#include <inline/macros.h>
#endif /* !__INLINE_MACROS_H */

#ifndef TREMOR_BASE_NAME
#define TREMOR_BASE_NAME TremorBase
#endif /* !TREMOR_BASE_NAME */

#define ov_clear(___vf) \
      LP1(0x1e, int, ov_clear , OggVorbis_File *, ___vf, a0,\
      , TREMOR_BASE_NAME)

#define OvOpenCallbacks(___datasource, ___vf, ___initial, ___ibytes, ___callbacks) \
      LP5(0x24, int, OvOpenCallbacks , void *, ___datasource, a0, OggVorbis_File *, ___vf, a1, const char *, ___initial, a2, long, ___ibytes, d0, const ov_callbacks *, ___callbacks, a3,\
      , TREMOR_BASE_NAME)

#define OvTestCallbacks(___datasource, ___vf, ___initial, ___ibytes, ___callbacks) \
      LP5(0x2a, int, OvTestCallbacks , void *, ___datasource, a0, OggVorbis_File *, ___vf, a1, const char *, ___initial, a2, long, ___ibytes, d0, const ov_callbacks *, ___callbacks, a3,\
      , TREMOR_BASE_NAME)

#define ov_test_open(___vf) \
      LP1(0x30, int, ov_test_open , OggVorbis_File *, ___vf, a0,\
      , TREMOR_BASE_NAME)

#define ov_bitrate(___vf, ___i) \
      LP2(0x36, long, ov_bitrate , OggVorbis_File *, ___vf, a0, int, ___i, d0,\
      , TREMOR_BASE_NAME)

#define ov_bitrate_instant(___vf) \
      LP1(0x3c, long, ov_bitrate_instant , OggVorbis_File *, ___vf, a0,\
      , TREMOR_BASE_NAME)

#define ov_streams(___vf) \
      LP1(0x42, long, ov_streams , OggVorbis_File *, ___vf, a0,\
      , TREMOR_BASE_NAME)

#define ov_seekable(___vf) \
      LP1(0x48, long, ov_seekable , OggVorbis_File *, ___vf, a0,\
      , TREMOR_BASE_NAME)

#define ov_serialnumber(___vf, ___i) \
      LP2(0x4e, long, ov_serialnumber , OggVorbis_File *, ___vf, a0, int, ___i, d0,\
      , TREMOR_BASE_NAME)

#define OvRawTotal(___vf, ___i, ___result) \
      LP3NR(0x54, OvRawTotal , OggVorbis_File *, ___vf, a0, int, ___i, d0, ogg_int64_t *, ___result, a1,\
      , TREMOR_BASE_NAME)

#define OvPcmTotal(___vf, ___i, ___result) \
      LP3NR(0x5a, OvPcmTotal , OggVorbis_File *, ___vf, a0, int, ___i, d0, ogg_int64_t *, ___result, a1,\
      , TREMOR_BASE_NAME)

#define OvTimeTotal(___vf, ___i, ___result) \
      LP3NR(0x60, OvTimeTotal , OggVorbis_File *, ___vf, a0, int, ___i, d0, ogg_int64_t *, ___result, a1,\
      , TREMOR_BASE_NAME)

#define OvRawSeek(___vf, ___pos) \
      LP2(0x66, int, OvRawSeek , OggVorbis_File *, ___vf, a0, const ogg_int64_t *, ___pos, a1,\
      , TREMOR_BASE_NAME)

#define OvPcmSeek(___vf, ___pos) \
      LP2(0x6c, int, OvPcmSeek , OggVorbis_File *, ___vf, a0, const ogg_int64_t *, ___pos, a1,\
      , TREMOR_BASE_NAME)

#define OvPcmSeekPage(___vf, ___pos) \
      LP2(0x72, int, OvPcmSeekPage , OggVorbis_File *, ___vf, a0, const ogg_int64_t *, ___pos, a1,\
      , TREMOR_BASE_NAME)

#define OvTimeSeek(___vf, ___pos) \
      LP2(0x78, int, OvTimeSeek , OggVorbis_File *, ___vf, a0, const ogg_int64_t *, ___pos, a1,\
      , TREMOR_BASE_NAME)

#define OvTimeSeekPage(___vf, ___pos) \
      LP2(0x7e, int, OvTimeSeekPage , OggVorbis_File *, ___vf, a0, const ogg_int64_t *, ___pos, a1,\
      , TREMOR_BASE_NAME)

#define OvRawTell(___vf, ___result) \
      LP2NR(0x84, OvRawTell , OggVorbis_File *, ___vf, a0, ogg_int64_t *, ___result, a1,\
      , TREMOR_BASE_NAME)

#define OvPcmTell(___vf, ___result) \
      LP2NR(0x8a, OvPcmTell , OggVorbis_File *, ___vf, a0, ogg_int64_t *, ___result, a1,\
      , TREMOR_BASE_NAME)

#define OvTimeTell(___vf, ___result) \
      LP2NR(0x90, OvTimeTell , OggVorbis_File *, ___vf, a0, ogg_int64_t *, ___result, a1,\
      , TREMOR_BASE_NAME)

#define ov_info(___vf, ___link) \
      LP2(0x96, vorbis_info *, ov_info , OggVorbis_File *, ___vf, a0, int, ___link, d0,\
      , TREMOR_BASE_NAME)

#define ov_comment(___vf, ___link) \
      LP2(0x9c, vorbis_comment *, ov_comment , OggVorbis_File *, ___vf, a0, int, ___link, d0,\
      , TREMOR_BASE_NAME)

#define ov_read(___vf, ___buffer, ___length, ___bitstream) \
      LP4(0xa2, long, ov_read , OggVorbis_File *, ___vf, a0, char *, ___buffer, a1, int, ___length, d0, int *, ___bitstream, a2,\
      , TREMOR_BASE_NAME)

#define vorbis_comment_query(___vc, ___tag, ___count) \
      LP3(0xa8, char *, vorbis_comment_query , vorbis_comment *, ___vc, a0, char *, ___tag, a1, int, ___count, d0,\
      , TREMOR_BASE_NAME)

#define vorbis_comment_query_count(___vc, ___tag) \
      LP2(0xae, int, vorbis_comment_query_count , vorbis_comment *, ___vc, a0, char *, ___tag, a1,\
      , TREMOR_BASE_NAME)

#endif /* !_INLINE_TREMOR_H */
