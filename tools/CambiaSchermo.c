/* CambiaSchermo: apre per 4 secondi uno schermo RTG di un'altra misura e lo
   richiude, cosi' la scheda riprogramma l'uscita video. SkIzZoLFs / LfsCrew */
#include <exec/types.h>
#include <exec/libraries.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <graphics/modeid.h>
#include <graphics/displayinfo.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    ULONG id = INVALID_ID, scelto = INVALID_ID;
    struct Screen *s;
    while ((id = NextDisplayInfo(id)) != INVALID_ID) {
        struct NameInfo n; struct DimensionInfo d;
        memset(&n, 0, sizeof(n));
        if (!GetDisplayInfoData(NULL, (UBYTE *)&n, sizeof(n), DTAG_NAME, id)) continue;
        if (strncmp((char *)n.Name, "SAGA", 4)) continue;
        if (!GetDisplayInfoData(NULL, (UBYTE *)&d, sizeof(d), DTAG_DIMS, id)) continue;
        printf("%08lx depth %ld %s\n", (unsigned long)id, (long)d.MaxDepth, n.Name);
        if (scelto == INVALID_ID && d.MaxDepth >= 15 && strstr((char *)n.Name, "640x480")) scelto = id;
    }
    if (scelto == INVALID_ID) { printf("nessun 640x480\n"); return 10; }
    s = OpenScreenTags(NULL, SA_DisplayID, scelto, SA_Width, 640, SA_Height, 480,
        SA_Depth, 16, SA_Type, CUSTOMSCREEN, SA_Title, (ULONG)"Prova cambio schermo", TAG_END);
    if (!s) { printf("schermo non aperto\n"); return 10; }
    printf("aperto %08lx %ldx%ld\n", (unsigned long)scelto, (long)s->Width, (long)s->Height);
    Delay(200);
    CloseScreen(s);
    WBenchToFront();
    printf("richiuso\n");
    return 0;
}
