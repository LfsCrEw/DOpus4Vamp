/* proto/all.h - ponte di compatibilita' (port GCC)
 *
 * SAS/C forniva <proto/all.h> come aggregatore di tutte le proto di sistema
 * e alcuni tipi non standard (SHORT/USHORT). Ne' l'NDK ne' GCC li hanno:
 * questo header li fornisce a Directory Opus senza toccare il codice.
 */
#ifndef DP_PROTO_ALL_H
#define DP_PROTO_ALL_H

#include <exec/nodes.h>      /* prima di tasks.h: struct Task contiene un Node */
#include <exec/ports.h>
#include <exec/tasks.h>
#include <exec/types.h>
#include <stddef.h>

/* tipi SAS/C assenti nell'NDK */
typedef short          SHORT;
typedef unsigned short USHORT;

#include <dos/dosextens.h>
#include <dos/filehandler.h>
#include <clib/alib_protos.h>    /* amiga.lib: CreatePort, CreateExtIO, ... */

#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/layers.h>
#include <proto/utility.h>
#include <proto/diskfont.h>
#include <proto/icon.h>
#include <proto/iffparse.h>
#include <proto/wb.h>
#include <proto/asl.h>
#include <proto/rexxsyslib.h>
#include <proto/datatypes.h>
#include <proto/locale.h>
#include <proto/gadtools.h>
#include <proto/keymap.h>

#endif /* DP_PROTO_ALL_H */
