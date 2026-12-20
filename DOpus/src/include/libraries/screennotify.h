/* libraries/screennotify.h - stub (screennotify.library opzionale) */
#ifndef DP_SCREENNOTIFY_LIB_H
#define DP_SCREENNOTIFY_LIB_H
#include <exec/types.h>
#include <exec/memory.h>
struct ScreenNotifyMessage {
    struct Message snm_Message;
    LONG           snm_Type;
    LONG           snm_Value;
    LONG           snm_Code;
};
#define SNM_PUBSCREEN_OPEN   1
#define SNM_PUBSCREEN_CLOSE  2
#define SCREENNOTIFY_TYPE_WORKBENCH 1
#define SCREENNOTIFY_TYPE_PUBSCREEN 2
#endif
