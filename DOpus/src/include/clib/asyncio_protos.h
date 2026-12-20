/* clib/asyncio_protos.h - stub (libreria async di DOpus) */
#ifndef DP_CLIB_ASYNCIO_H
#define DP_CLIB_ASYNCIO_H
#include <exec/types.h>
#define MODE_READ        1
#define MODE_WRITE       2
#define ASYNC_READ_SIZE  (64*1024)
#define ASYNC_WRITE_SIZE (64*1024)
APTR OpenAsync(char *name, LONG mode, ULONG size);
LONG ReadAsync(APTR fh, APTR buf, ULONG len);
LONG WriteAsync(APTR fh, APTR buf, ULONG len);
void CloseAsync(APTR fh);
#endif
