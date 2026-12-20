/********************************************************************
 *                                                                  *
 * THIS FILE IS PART OF THE Ogg CONTAINER SOURCE CODE.              *
 * USE, DISTRIBUTION AND REPRODUCTION OF THIS LIBRARY SOURCE IS     *
 * GOVERNED BY A BSD-STYLE SOURCE LICENSE INCLUDED WITH THIS SOURCE *
 * IN 'COPYING'. PLEASE READ THESE TERMS BEFORE DISTRIBUTING.       *
 *                                                                  *
 * THE OggVorbis SOURCE CODE IS (C) COPYRIGHT 1994-2002             *
 * by the Xiph.Org Foundation http://www.xiph.org/                  *
 *                                                                  *
 ********************************************************************

 function: Define a consistent set of types -- AmigaOS m68k version
           for tremor.library

 ********************************************************************/
#ifndef _OS_TYPES_H
#define _OS_TYPES_H

#include <stddef.h>

/* Fixed for m68k-amigaos.  The structures in ogg.h, ivorbiscodec.h and
   ivorbisfile.h are shared between tremor.library and its callers, so
   "int" must be 32 bit: do not build callers with -mshort. */
typedef short              ogg_int16_t;
typedef unsigned short     ogg_uint16_t;
typedef int                ogg_int32_t;
typedef unsigned int       ogg_uint32_t;
typedef long long          ogg_int64_t;
typedef unsigned long long ogg_uint64_t;

#ifdef TREMOR_BUILD_LIBRARY
/* Inside the library all memory comes from an Exec pool, see
   src/amiga/lib_mem.c. */
void *tremor_malloc(size_t size);
void *tremor_calloc(size_t nmemb, size_t size);
void *tremor_realloc(void *ptr, size_t size);
void  tremor_free(void *ptr);
#  define _ogg_malloc  tremor_malloc
#  define _ogg_calloc  tremor_calloc
#  define _ogg_realloc tremor_realloc
#  define _ogg_free    tremor_free
#else
#  define _ogg_malloc  malloc
#  define _ogg_calloc  calloc
#  define _ogg_realloc realloc
#  define _ogg_free    free
#endif

#endif  /* _OS_TYPES_H */
