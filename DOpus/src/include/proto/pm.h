/* libraries/pm.h - stub "spento" di popupmenu.library.
 *
 *  L'API originale e' fatta di MACRO (PMMenu, PMCheckItem, PM_ExLst, End...)
 *  che costruiscono una lista di tag. Qui le azzeriamo: sortmenu resta NULL,
 *  e tutte le chiamate sono gia' protette da "if (sortmenu)". Risultato:
 *  il programma funziona ma senza i menu pop-up di ordinamento.
 *
 *  Da riattivare quando avremo il dev kit vero di popupmenu.library.
 */
#ifndef DP_PM_H
#define DP_PM_H
#include <exec/types.h>
#include <intuition/intuition.h>

struct PopupMenuBase { LONG dummy; };
struct PopupMenu     { LONG dummy; ULONG ID; ULONG Flags; };

#define POPUPMENU_NAME   "popupmenu.library"

/* builder di menu: inerti */
#define PMMenu(n)        ((struct PopupMenu *)0)
#define PMCheckItem(n,i) (0L)
#define PMBar            (0L)
#define PM_Exclude       (0L)
#define PM_ExLst(...)    (0L)
#define End              (0L)

/* costanti e tag */
#define PM_Menu          0x0001
#define PM_Checked       0x0003
#define PM_CHECKED       0x0004
#define PM_Hidden        0x0007
#define PM_MenuHandler   0x0008
#define PM_ForceFont     0x0009
#define PM_OKAY          1
#define PM_CANCEL        0

/* funzioni usate a runtime */
struct PopupMenu *PM_OpenPopupMenu(struct Window *w, ULONG tag, ...);
void PM_FreePopupMenu(struct PopupMenu *pm);
void PM_SetItemAttrs(struct PopupMenu *pm, ULONG item, ULONG tag, ...);
ULONG PM_FindItem(struct PopupMenu *pm, ULONG tag, ...);
BOOL PM_ItemChecked(struct PopupMenu *pm, ULONG item);
#define CLOSE_PM_LIB  do { if (PopupMenuBase) { CloseLibrary((struct Library *)PopupMenuBase); PopupMenuBase = NULL; } } while (0)

#endif
