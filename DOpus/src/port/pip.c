/* pip.c - PORT ADDITION (11/11/26)
 *
 * Unico punto del progetto che scrive i registri SAGA PiP. I valori dei
 * registri vengono dalla mappa documentata nel progetto DockAwesome
 * (InfoProgrammazione/C/Codice ESEMPI/DockAwesome-main), verificata su questa
 * macchina: base PiP1 $DFF3D0, PiP2 $DFF3B0, revisione core a $DFF3EA.
 *
 *   +0x00  x        inizio orizzontale (fisico, schermo)
 *   +0x02  y        inizio verticale
 *   +0x04  x2       fine orizzontale (esclusa)
 *   +0x06  y2       fine verticale (esclusa)
 *   +0x08  ptr      indirizzo del buffer (32 bit)
 *   +0x0C  modo     2 = RGB565, 0x0100 = chiave sorgente $F81F
 *   +0x0E  padding  0
 *   +0x10  chroma   0 (l'overlay sta davanti)
 *   +0x12  rowbytes 0 = spento; altrimenti byte per riga (abilita il DMA)
 *
 * Regole non negoziabili (dalle prove sul campo):
 *   - larghezza multipla di 32 px (336 dava righe spurie, 352 no);
 *   - buffer e righe allineati a 64 byte, rowbytes = larghezza * 2 (modulo 0);
 *   - i registri sono WRITE-ONLY: un altro utente non si riconosce, quindi si
 *     prende un semaforo di prestito e si rispetta quello degli altri;
 *   - prima di liberare i buffer: rowbytes = 0, un campo di attesa, poi ptr = 0.
 *
 * Costo: si scrive solo il rettangolo. Nessuna conversione nella profondita'
 * dello schermo, nessun ridisegno di finestre, e i pixel $F81F mostrano lo
 * schermo VERO sotto (trasparenza viva, non una copia catturata).
 */
#include "pip.h"

#include <exec/exec.h>
#include <exec/memory.h>
#include <exec/semaphores.h>
#include <graphics/gfx.h>
#include <graphics/gfxbase.h>
#include <intuition/screens.h>

#include <proto/exec.h>
#include <proto/graphics.h>

extern struct GfxBase *GfxBase;      /* fornito dal programma chiamante */

#define PIP1_BASE     0x00DFF3D0UL
#define PIP2_BASE     0x00DFF3B0UL
#define PIP_CORE_REV  0x00DFF3EAUL
#define PIP_CORE_MIN  11900U

#define PIP_LEASE1    "DOpus.PiP1"
#define PIP_LEASE2    "DOpus.PiP2"
/* prestiti usati da DockAwesome: se ci sono, l'unita' e' di un altro. */
#define PIP_ALT1      "DockAwesome.PiP1"
#define PIP_ALT2      "DockAwesome.PiP2"

static ULONG  pip_base;
static int    pip_unit;
static int    pip_ok;
static int    pip_cfg;               /* registri gia' programmati */
static int    pip_chiave = 1;
static int    pip_x, pip_y, pip_w, pip_h;
static int    pip_ox = 16, pip_oy = -1;   /* allineamento fine (prove su V4SA) */
static int    pip_px = -1, pip_py = -1;
static ULONG  pip_row;
static APTR   pip_alloc[2];
static UBYTE *pip_buf[2];
static int    pip_cur = 1;
static ULONG  pip_core_rev;
static char   pip_err[96];
static struct SignalSemaphore pip_lease;
static int    pip_leased;

static void pr16(ULONG off, UWORD v) { *(volatile UWORD *)(pip_base + off) = v; }
static void pr32(ULONG off, ULONG v) { *(volatile ULONG *)(pip_base + off) = v; }

static void errore(const char *t)
{
    int i = 0;

    while (t[i] && i < (int)sizeof(pip_err) - 1) { pip_err[i] = t[i]; i++; }
    pip_err[i] = 0;
}

const char *pip_errore(void) { return pip_err; }
int   pip_aperto(void) { return pip_ok; }
int   pip_core(void)   { return (int)pip_core_rev; }
UBYTE *pip_back(void)  { return pip_ok ? pip_buf[pip_cur ^ 1] : NULL; }
ULONG pip_stride(void) { return pip_row; }

ULONG pip_campo(void)
{
    /* ApolloOS: VBCounter avanza a ogni VBlank prima di svegliare WaitTOF */
    return (ULONG)GfxBase->VBCounter;
}

void pip_offsets(int dx, int dy) { pip_ox = dx; pip_oy = dy; }

void pip_key(int on)
{
    on = on ? 1 : 0;
    if (on != pip_chiave) { pip_chiave = on; pip_cfg = 0; }
}

void pip_close(void)
{
    int i;

    if (pip_cfg) {
        pr16(0x12, 0);              /* spegni il DMA PRIMA di toccare la RAM */
        WaitTOF();
        pr32(0x08, 0);
        pip_cfg = 0;
    }
    for (i = 0; i < 2; i++) {
        if (pip_alloc[i]) FreeVec(pip_alloc[i]);
        pip_alloc[i] = NULL;
        pip_buf[i] = NULL;
    }
    if (pip_leased) {
        Forbid();
        RemSemaphore(&pip_lease);
        Permit();
        pip_leased = 0;
    }
    pip_ok = 0;
    pip_px = pip_py = -1;
    pip_row = 0;
    pip_base = 0;
}

static int posizione_fisica(int *px, int *py)
{
    *px = pip_x + pip_ox;
    *py = pip_y + pip_oy;
    return (*px >= 0 && *py >= 0);
}

int pip_open(struct Screen *scr, int unit, int x, int y, int w, int h)
{
    const char *lease = (unit == PIP_UNIT1) ? PIP_LEASE1 : PIP_LEASE2;
    const char *alt   = (unit == PIP_UNIT1) ? PIP_ALT1   : PIP_ALT2;
    ULONG bytes;
    int i;

    if (pip_ok) pip_close();
    pip_ok = 0;
    errore("");

    if (!scr)                              { errore("nessuno schermo"); return 0; }
    if (w < 32 || h < 1)                   { errore("misura non valida"); return 0; }
    if (w & 31)                            { errore("larghezza non multipla di 32"); return 0; }
    if (x < 0 || y < 1)                    { errore("posizione negativa"); return 0; }
    if (x + w > scr->Width || y + h > scr->Height)
                                           { errore("rettangolo fuori schermo"); return 0; }
    if (GetBitMapAttr(scr->RastPort.BitMap, BMA_DEPTH) < 15)
                                           { errore("serve uno schermo da 16 bit o piu'"); return 0; }

    pip_core_rev = *(volatile UWORD *)PIP_CORE_REV;
    if (pip_core_rev < PIP_CORE_MIN) { errore("core troppo vecchio (serve >= 11900)"); return 0; }

    /* prestito dell'unita': se un altro la usa, non si tocca nulla */
    InitSemaphore(&pip_lease);
    pip_lease.ss_Link.ln_Name = (char *)lease;
    Forbid();
    if (FindSemaphore((STRPTR)lease) || FindSemaphore((STRPTR)alt)) {
        Permit();
        errore(unit == PIP_UNIT1 ? "PiP1 gia' in uso" : "PiP2 gia' in uso");
        return 0;
    }
    AddSemaphore(&pip_lease);
    Permit();
    pip_leased = 1;

    pip_unit = unit;
    pip_base = (unit == PIP_UNIT1) ? PIP1_BASE : PIP2_BASE;
    pip_x = x; pip_y = y; pip_w = w; pip_h = h;
    pip_row = (ULONG)w * 2UL;
    bytes = pip_row * (ULONG)h;

    for (i = 0; i < 2; i++) {
        /* base e righe a 64 byte: il trasporto non perdona disallineamenti */
        pip_alloc[i] = AllocVec(bytes + 63, MEMF_ANY | MEMF_CLEAR);
        if (!pip_alloc[i]) {
            errore("memoria insufficiente per i due buffer");
            pip_close();
            return 0;
        }
        pip_buf[i] = (UBYTE *)(((ULONG)pip_alloc[i] + 63UL) & ~63UL);
    }

    pip_cfg = 0;
    pip_cur = 1;
    pip_px = pip_py = -1;
    pip_ok = 1;
    return 1;
}

int pip_move(int x, int y)
{
    if (!pip_ok) return 0;
    if (x < 0 || y < 1 || x + pip_w > 0xFFFF || y + pip_h > 0xFFFF) return 0;
    pip_x = x;
    pip_y = y;
    pip_cfg = 0;                       /* alla prossima present si riprogramma */
    return 1;
}

int pip_present(void)
{
    int px, py, next;

    if (!pip_ok) return 0;
    if (!posizione_fisica(&px, &py)) return 0;

    next = pip_cur ^ 1;

    if (!pip_cfg || px != pip_px || py != pip_py) {
        /* si riprogramma a DMA spento: mai cambiare geometria a flusso attivo */
        if (pip_cfg) pr16(0x12, 0);
        pr16(0x00, (UWORD)px);
        pr16(0x02, (UWORD)py);
        pr16(0x04, (UWORD)(px + pip_w));
        pr16(0x06, (UWORD)(py + pip_h));
        pr16(0x0C, (UWORD)(2 | (pip_chiave ? 0x0100 : 0)));
        pr16(0x0E, 0);
        pr16(0x10, 0);
        WaitTOF();                     /* confine di campo prima del puntatore */
        pr32(0x08, (ULONG)pip_buf[next]);
        pr16(0x12, (UWORD)pip_row);
        pip_cfg = 1;
        pip_px = px;
        pip_py = py;
    }
    else {
        WaitTOF();                     /* flip al confine di campo: no tearing */
        pr32(0x08, (ULONG)pip_buf[next]);
    }

    pip_cur = next;
    return 1;
}
