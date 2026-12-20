/* Automatically generated header (sfdc 1.13)! Do not edit! */

#ifndef CLIB_TREMOR_PROTOS_H
#define CLIB_TREMOR_PROTOS_H

/*
**   $VER: tremor_protos.h 1.0 (05.10.2026)
**
**   C prototypes. For use with 32 bit integers only.
**
**   Copyright (c) 2001 Amiga, Inc.
**       All Rights Reserved
*/

#include <exec/types.h>
#include <tremor/ivorbisfile.h>

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */


/* "tremor.library" */
int ov_clear(OggVorbis_File * vf);
int OvOpenCallbacks(void * datasource, OggVorbis_File * vf, const char * initial, long ibytes, const ov_callbacks * callbacks);
int OvTestCallbacks(void * datasource, OggVorbis_File * vf, const char * initial, long ibytes, const ov_callbacks * callbacks);
int ov_test_open(OggVorbis_File * vf);
long ov_bitrate(OggVorbis_File * vf, int i);
long ov_bitrate_instant(OggVorbis_File * vf);
long ov_streams(OggVorbis_File * vf);
long ov_seekable(OggVorbis_File * vf);
long ov_serialnumber(OggVorbis_File * vf, int i);
void OvRawTotal(OggVorbis_File * vf, int i, ogg_int64_t * result);
void OvPcmTotal(OggVorbis_File * vf, int i, ogg_int64_t * result);
void OvTimeTotal(OggVorbis_File * vf, int i, ogg_int64_t * result);
int OvRawSeek(OggVorbis_File * vf, const ogg_int64_t * pos);
int OvPcmSeek(OggVorbis_File * vf, const ogg_int64_t * pos);
int OvPcmSeekPage(OggVorbis_File * vf, const ogg_int64_t * pos);
int OvTimeSeek(OggVorbis_File * vf, const ogg_int64_t * pos);
int OvTimeSeekPage(OggVorbis_File * vf, const ogg_int64_t * pos);
void OvRawTell(OggVorbis_File * vf, ogg_int64_t * result);
void OvPcmTell(OggVorbis_File * vf, ogg_int64_t * result);
void OvTimeTell(OggVorbis_File * vf, ogg_int64_t * result);
vorbis_info * ov_info(OggVorbis_File * vf, int link);
vorbis_comment * ov_comment(OggVorbis_File * vf, int link);
long ov_read(OggVorbis_File * vf, char * buffer, int length, int * bitstream);
char * vorbis_comment_query(vorbis_comment * vc, char * tag, int count);
int vorbis_comment_query_count(vorbis_comment * vc, char * tag);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CLIB_TREMOR_PROTOS_H */
