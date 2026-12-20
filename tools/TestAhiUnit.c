/* TestAhiUnit.c - PORT ADDITION (11/11/26)
 *
 * Sonda dei device audio: prova ad aprire ahi.device (unita' 0..4) E
 * audio.device (unita' 0..3) e stampa l'esito di ognuna.
 *
 * Perche' serve: Play16 (programma del 1998) dice "could not open audio
 * device" su questa macchina anche a freddo, senza DOpus. Con questa sonda si
 * vede in due secondi SE il problema e' il device, l'unita' o il programma.
 * Su V4SA: ahi.device apre 0 e 4, le unita' 1..3 non esistono.
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/ports.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <devices/audio.h>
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

    /* ---- audio.device (il device "classico" del 1992: e' quello che usano i
       programmi vecchi come Play16; su questa macchina non da' canali) ---- */
    put("\naudio.device: prova unita'\n");
    for (unit = 0; unit <= 3; unit++) {
        struct MsgPort *port;
        struct IOStdReq *areq;
        int err;
        char d[4];
        int k = 0, u = unit;

        if (!(port = CreateMsgPort())) return(10);
        if (!(areq = (struct IOStdReq *)AllocVec(sizeof(struct IOStdReq), MEMF_PUBLIC | MEMF_CLEAR))) {
            DeleteMsgPort(port); return(10);
        }
        areq->io_Message.mn_ReplyPort = port;
        areq->io_Message.mn_Length = sizeof(struct IOStdReq);

        strcpy(line, "  unit ");
        if (!u) d[k++] = '0';
        while (u) { d[k++] = (char)('0' + u % 10); u /= 10; }
        while (k) { char c[2]; c[0]=d[--k]; c[1]=0; strcat(line, c); }
        put(line);
        put(" -> ");

        err = OpenDevice((CONST_STRPTR)"audio.device", unit, (struct IORequest *)areq, 0);
        if (err) {
            put("NON apre, io_Error=");
            putn((long)areq->io_Error);
            put("\n");
        }
        else {
            /* quello che fa Play16: chiedere i canali (ADCMD_ALLOCATE).
               Il driver scrive la maschera dei canali CONCESSI dentro l'array
               che gli passiamo, non in io_Data. */
            {
                UBYTE mask[4];

                mask[0] = 0x0F; mask[1] = mask[2] = mask[3] = 0;
                areq->io_Command = ADCMD_ALLOCATE;
                areq->io_Data    = (APTR)mask;
                areq->io_Length  = 4;
                if (DoIO((struct IORequest *)areq)) {
                    put("canali: richiesta FALLITA, io_Error=");
                    putn((long)areq->io_Error);
                }
                else {
                    put("canali ottenuti: ");
                    putn((long)(mask[0] & 0x0F));
                    if ((mask[0] & 0x0F) == 0)
                        put("  <-- NESSUNO: i programmi audio.device non possono suonare");
                }
            }
            put("\n");
            CloseDevice((struct IORequest *)areq);
        }
        FreeVec(areq);
        DeleteMsgPort(port);
    }
    return(0);
}
