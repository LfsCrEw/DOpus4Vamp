/* proto/xfdmaster.h - stub di xfdmaster.library (decrunch immagini disattivato) */
#ifndef DP_PROTO_XFDMASTER_H
#define DP_PROTO_XFDMASTER_H
#include <exec/types.h>
#include <exec/memory.h>

#define XFDOBJ_BUFFERINFO 1

struct xfdBufferInfo {
    APTR  xfdbi_SourceBuffer;
    ULONG xfdbi_SourceBufLen;
    ULONG xfdbi_Flags;
    APTR  xfdbi_TargetBuffer;
    ULONG xfdbi_TargetBufLen;
    ULONG xfdbi_TargetBufMemType;
    ULONG xfdbi_TargetBufSaveLen;
};

extern struct xfdMasterBase *xfdMasterBase;
struct xfdMasterBase { LONG dummy; };

APTR xfdAllocObject(ULONG type);
void xfdFreeObject(APTR obj);
BOOL xfdRecogBuffer(struct xfdBufferInfo *xfdbi);
BOOL xfdDecrunchBuffer(struct xfdBufferInfo *xfdbi);
#endif
