/* ahitest.c - PORT ADDITION (11/11/26)
 *
 * Sonda: prova ad aprire ahi.device su piu' unita' e stampa l'esito.
 * Serve a capire perche' Play16 dice "could not open audio device" mentre
 * il nostro motore (unita' 0) suona.
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/ports.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <string.h>

#define AHINAME "ahi.device"

struct AHIRequest {
    struct IOStdReq ahir_Std;
    UWORD ahir_Version;
    UWORD ahir_Pad1;
    ULONG ahir_Private[2];
    ULONG ahir_Type;
    ULONG ahir_Frequency;
    LONG  ahir_Volume;
    LONG  ahir_Position;
    struct AHIRequest *ahir_Link;
};

static void put(const char *s) { if (s && s[0]) Write(Output(), (APTR)s, strlen(s)); }
static void putn(long v)
{
    char b[16], o[18];
    int i = 0, j = 0;
    ULONG u = (v < 0) ? (ULONG)-v : (ULONG)v;

    do { b[i++] = (char)('0' + (u % 10)); u /= 10; } while (u);
    if (v < 0) o[j++] = '-';
    while (i) o[j++] = b[--i];
    o[j] = 0;
    put(o);
}

int main(void)
{
    int unit;
    char line[80];

    put("ahi.device: prova unita'\n");

    for (unit = 0; unit <= 4; unit++) {
        struct MsgPort *port;
        struct AHIRequest *req;
        int err;

        if (!(port = CreateMsgPort())) { put("niente porte\n"); return(10); }
        if (!(req = AllocVec(sizeof(struct AHIRequest), MEMF_PUBLIC | MEMF_CLEAR))) {
            DeleteMsgPort(port); return(10);
        }
        req->ahir_Std.io_Message.mn_ReplyPort = port;
        req->ahir_Std.io_Message.mn_Length = sizeof(struct AHIRequest);
        req->ahir_Version = 4;

        strcpy(line, "  unit ");
        { char d[4]; int k = 0, u = unit; if (!u) d[k++] = '0'; while (u) { d[k++] = (char)('0' + u % 10); u /= 10; } while (k) { char c[2]; c[0]=d[--k]; c[1]=0; strcat(line, c); } }
        put(line);
        put(" -> ");

        err = OpenDevice((CONST_STRPTR)AHINAME, unit, (struct IORequest *)req, 0);
        if (err) {
            put("NON apre, io_Error=");
            putn((long)req->ahir_Std.io_Error);
            put("\n");
        }
        else {
            put("aperto, driver v");
            putn((long)req->ahir_Version);
            put("  ");
            if (req->ahir_Std.io_Device) {
                struct Library *drv = (struct Library *)req->ahir_Std.io_Device;
                if (drv->lib_Node.ln_Name) put(drv->lib_Node.ln_Name);
            }
            put("\n");
            CloseDevice((struct IORequest *)req);
        }
        FreeVec(req);
        DeleteMsgPort(port);
    }
    return(0);
}
