/* proto/screennotify.h - stub */
#ifndef DP_PROTO_SCREENNOTIFY_H
#define DP_PROTO_SCREENNOTIFY_H
#include <libraries/screennotify.h>
extern struct Library *ScreenNotifyBase;
BOOL ScreenNotifySetPort(STRPTR name, struct MsgPort *port);
BOOL ScreenNotifyRemovePort(STRPTR name);
#endif
