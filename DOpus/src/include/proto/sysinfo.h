/* proto/sysinfo.h - stub (sysinfo.library opzionale) */
#ifndef DP_PROTO_SYSINFO_H
#define SYSINFONAME "sysinfo.library"
#define CPU_USAGEF_LASTSEC_IMPLEMENTED 1
#define DP_PROTO_SYSINFO_H
#include <exec/types.h>
extern struct Library *SysInfoBase;
struct SysInfo { ULONG cpu_usage_implemented; };
struct SI_CpuUsage {
    ULONG used_cputime_lastsec;
    ULONG used_cputime_lastsec_hz;
    ULONG used_cputime;
    ULONG used_cputime_hz;
};
APTR InitSysInfo(void);
void FreeSysInfo(APTR handle);
ULONG GetSysInfoA(APTR handle, ULONG tag, ...);
#endif
