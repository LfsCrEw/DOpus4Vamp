/* audioprobe.c - PORT ADDITION: sonda audio con registri LEGGIBILI.
 *
 * Lezione: AUDxL e' in SOLA SCRITTURA, rileggerlo da 0 e non prova niente.
 * Si leggono invece:
 *   DMACONR ($DFF002) bit 0 = AUD0 DMA acceso
 *   INTREQR ($DFF01E) bit 7 = AUD0 finito (Paula lo alza a campione esaurito)
 * e si stampa l'indirizzo del buffer: il DMA audio classico vuole memoria
 * sotto i 16 MB (sul V4SA la "chip" e' tanta, ma va verificato).
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <devices/audio.h>
#include <hardware/custom.h>
#include <proto/exec.h>
#include <proto/dos.h>

#define CUSTOM ((volatile struct Custom *)0x00DFF000)
#define R(u)   (*(volatile UWORD *)(u))

#define N 1100                  /* ~25 ms: corto, cosi' il campione finisce */

static UWORD buf16[N];
static BYTE  buf8[N];

int main(void)
{
    struct MsgPort *port;
    struct IOAudio *req;
    UWORD d0, i0, i1;
    int i;

    for (i = 0; i < N; i++) {
        WORD v = ((i / 5) & 1) ? 8000 : -8000;
        buf16[i] = v;
        buf8[i]  = (BYTE)(v / 256);
    }

    Printf((CONST_STRPTR)"buf16=%08lx  buf8=%08lx  (%ld byte / %ld campioni)\n",
           (long)(ULONG)buf16, (long)(ULONG)buf8, (long)(N * 2), (long)N);
    Printf((CONST_STRPTR)"prima: DMACONR=%04lx INTREQR=%04lx  SAGActrl=%04lx\n",
           (long)R(0x00DFF002), (long)R(0x00DFF01E), (long)R(0x00DFF3EC));

    /* ---- 16 bit su AUD0, lunghezza corta: deve FINIRE e alzare INTREQ ---- */
    CUSTOM->dmacon = 0x0001;
    CUSTOM->aud[0].ac_ptr = (UWORD *)buf16;
    CUSTOM->aud[0].ac_len = (UWORD)((N * 2) / 4);
    CUSTOM->aud[0].ac_per = 80;
    CUSTOM->aud[0].ac_vol = 0x8080;
    CUSTOM->aud[0].ac_dat = 3;
    CUSTOM->dmacon = 0x8201;

    d0 = R(0x00DFF002);  i0 = R(0x00DFF01E);
    Printf((CONST_STRPTR)"subito dopo l'accensione: DMACONR=%04lx (AUD0=%ld) INTREQR=%04lx\n",
           (long)d0, (long)(d0 & 1), (long)i0);

    Delay(5);                       /* 100 ms: molto piu' dei 25 ms del campione */
    d0 = R(0x00DFF002);  i1 = R(0x00DFF01E);
    Printf((CONST_STRPTR)"dopo 100 ms: DMACONR=%04lx (AUD0=%ld) INTREQR=%04lx (AUD0 finito=%ld)\n",
           (long)d0, (long)(d0 & 1), (long)i1, (long)((i1 >> 7) & 1));

    CUSTOM->dmacon = 0x0001;
    if (i1 & 0x80) R(0x00DFF09E) = 0x0080;   /* INTREQ: azzera AUD0 */

    /* ---- 8 bit via audio.device ---- */
    if ((port = CreateMsgPort())) {
        if ((req = (struct IOAudio *)CreateIORequest(port, sizeof(struct IOAudio)))) {
            if (!OpenDevice((CONST_STRPTR)"audio.device", 0, (struct IORequest *)req, 0)) {
                req->ioa_Request.io_Command = CMD_WRITE;
                req->ioa_Request.io_Flags   = ADIOF_PERVOL;
                req->ioa_Data   = (UBYTE *)buf8;
                req->ioa_Length = N;
                req->ioa_Period = 80;
                req->ioa_Volume = 64;
                req->ioa_Cycles = 1;
                BeginIO((struct IORequest *)req);
                d0 = R(0x00DFF002);
                Printf((CONST_STRPTR)"8bit subito dopo BeginIO: DMACONR=%04lx (AUD0=%ld AUD1=%ld AUD2=%ld AUD3=%ld)\n",
                       (long)d0, (long)(d0 & 1), (long)((d0 >> 1) & 1),
                       (long)((d0 >> 2) & 1), (long)((d0 >> 3) & 1));
                Delay(4);
                while (!GetMsg(port)) Wait(1L << port->mp_SigBit);
                Printf((CONST_STRPTR)"8bit: finito, io_Error=%ld DMACONR=%04lx\n",
                       (long)req->ioa_Request.io_Error, (long)R(0x00DFF002));
                CloseDevice((struct IORequest *)req);
            }
            else Printf((CONST_STRPTR)"audio.device NON apre\n");
            DeleteIORequest((struct IORequest *)req);
        }
        DeleteMsgPort(port);
    }
    return 0;
}
