#ifndef TREMOR_OV_WRAPPERS_H
#define TREMOR_OV_WRAPPERS_H

/*
**  tremor.library -- the vorbisfile calls that cannot go through a
**  register based library vector unchanged.
**
**  A library vector takes 32 bit registers only.  Functions that take an
**  ov_callbacks structure by value, or take or return an ogg_int64_t,
**  therefore exist in the library as OvXxx() with a pointer in place of
**  the wide argument.  The static inline functions below put the original
**  signatures back, so existing vorbisfile code compiles unchanged.
**
**  Do not include this file directly, use <tremor/ivorbisfile.h>.
*/

#ifndef TREMOR_INLINE
#  if defined(__GNUC__)
#    define TREMOR_INLINE static __inline__ __attribute__((unused))
#  else
#    define TREMOR_INLINE static inline
#  endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

TREMOR_INLINE int ov_open_callbacks(void *datasource, OggVorbis_File *vf,
    const char *initial, long ibytes, ov_callbacks callbacks){
  return OvOpenCallbacks(datasource, vf, initial, ibytes, &callbacks);
}

TREMOR_INLINE int ov_test_callbacks(void *datasource, OggVorbis_File *vf,
    const char *initial, long ibytes, ov_callbacks callbacks){
  return OvTestCallbacks(datasource, vf, initial, ibytes, &callbacks);
}

TREMOR_INLINE ogg_int64_t ov_raw_total(OggVorbis_File *vf, int i){
  ogg_int64_t r; OvRawTotal(vf, i, &r); return r;
}
TREMOR_INLINE ogg_int64_t ov_pcm_total(OggVorbis_File *vf, int i){
  ogg_int64_t r; OvPcmTotal(vf, i, &r); return r;
}
TREMOR_INLINE ogg_int64_t ov_time_total(OggVorbis_File *vf, int i){
  ogg_int64_t r; OvTimeTotal(vf, i, &r); return r;
}

TREMOR_INLINE int ov_raw_seek(OggVorbis_File *vf, ogg_int64_t pos){
  return OvRawSeek(vf, &pos);
}
TREMOR_INLINE int ov_pcm_seek(OggVorbis_File *vf, ogg_int64_t pos){
  return OvPcmSeek(vf, &pos);
}
TREMOR_INLINE int ov_pcm_seek_page(OggVorbis_File *vf, ogg_int64_t pos){
  return OvPcmSeekPage(vf, &pos);
}
TREMOR_INLINE int ov_time_seek(OggVorbis_File *vf, ogg_int64_t pos){
  return OvTimeSeek(vf, &pos);
}
TREMOR_INLINE int ov_time_seek_page(OggVorbis_File *vf, ogg_int64_t pos){
  return OvTimeSeekPage(vf, &pos);
}

TREMOR_INLINE ogg_int64_t ov_raw_tell(OggVorbis_File *vf){
  ogg_int64_t r; OvRawTell(vf, &r); return r;
}
TREMOR_INLINE ogg_int64_t ov_pcm_tell(OggVorbis_File *vf){
  ogg_int64_t r; OvPcmTell(vf, &r); return r;
}
TREMOR_INLINE ogg_int64_t ov_time_tell(OggVorbis_File *vf){
  ogg_int64_t r; OvTimeTell(vf, &r); return r;
}

#ifdef TREMOR_STDIO
/*
**  ov_open(), ov_fopen() and ov_test() on a FILE *.
**
**  A FILE belongs to the C runtime of the program, not to the library, so
**  these run in the caller and hand fread/fseek/ftell/fclose to the
**  library as callbacks.  Define TREMOR_STDIO before including
**  <tremor/ivorbisfile.h> to get them.
*/
#include <stdio.h>

TREMOR_INLINE size_t _ov_stdio_read(void *ptr, size_t size, size_t nmemb,
    void *f){
  return fread(ptr, size, nmemb, (FILE *)f);
}
TREMOR_INLINE int _ov_stdio_seek(void *f, ogg_int64_t off, int whence){
  if(f==NULL) return -1;
  return fseek((FILE *)f, (long)off, whence);
}
TREMOR_INLINE int _ov_stdio_close(void *f){
  return fclose((FILE *)f);
}
TREMOR_INLINE long _ov_stdio_tell(void *f){
  return ftell((FILE *)f);
}

TREMOR_INLINE int ov_open(FILE *f, OggVorbis_File *vf, const char *initial,
    long ibytes){
  ov_callbacks cb;
  cb.read_func  = _ov_stdio_read;
  cb.seek_func  = _ov_stdio_seek;
  cb.close_func = _ov_stdio_close;
  cb.tell_func  = _ov_stdio_tell;
  return OvOpenCallbacks((void *)f, vf, initial, ibytes, &cb);
}

TREMOR_INLINE int ov_test(FILE *f, OggVorbis_File *vf, const char *initial,
    long ibytes){
  ov_callbacks cb;
  cb.read_func  = _ov_stdio_read;
  cb.seek_func  = _ov_stdio_seek;
  cb.close_func = _ov_stdio_close;
  cb.tell_func  = _ov_stdio_tell;
  return OvTestCallbacks((void *)f, vf, initial, ibytes, &cb);
}

TREMOR_INLINE int ov_fopen(const char *path, OggVorbis_File *vf){
  int ret;
  FILE *f = fopen(path, "rb");
  if(!f) return -1;
  ret = ov_open(f, vf, NULL, 0);
  if(ret) fclose(f);
  return ret;
}
#endif /* TREMOR_STDIO */

#ifdef __cplusplus
}
#endif

#endif /* TREMOR_OV_WRAPPERS_H */
