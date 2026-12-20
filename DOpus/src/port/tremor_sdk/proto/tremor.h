#ifndef PROTO_TREMOR_H
#define PROTO_TREMOR_H

/*
**  tremor.library -- C prototypes and inline calls
*/

#include <exec/types.h>
#include <exec/libraries.h>
#include <libraries/tremor.h>
#include <clib/tremor_protos.h>

#ifndef __NOLIBBASE__
extern struct Library *TremorBase;
#endif

#ifdef __GNUC__
#  include <inline/tremor.h>
#else
#  error "tremor.library: inline calls exist for GCC only; generate yours from include/sfd/tremor_lib.sfd"
#endif

/* ov_open_callbacks(), ov_pcm_total(), ov_time_seek() ... with the
   original vorbisfile signatures.  Must come after the inline macros. */
#include <tremor/ov_wrappers.h>

#endif /* PROTO_TREMOR_H */
