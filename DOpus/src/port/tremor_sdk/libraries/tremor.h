#ifndef LIBRARIES_TREMOR_H
#define LIBRARIES_TREMOR_H

/*
**  tremor.library -- integer-only Ogg Vorbis decoder for AmigaOS m68k
**
**  Based on Tremor (libvorbisidec) and libogg,
**  Copyright (c) 2002 Xiph.Org Foundation, BSD-style licence.
**  AmigaOS shared library port (c) 2026 Matthias Münch.
*/

#define TREMOR_NAME     "tremor.library"
#define TREMOR_VERSION  1   /* minimum version to pass to OpenLibrary() */

/* Free stack a caller should have when it calls into the library.
   The library runs on the caller's stack; the default 4096 bytes of a
   Shell are not enough once the read callback calls dos.library. */
#define TREMOR_MIN_STACK 8192

#endif /* LIBRARIES_TREMOR_H */
