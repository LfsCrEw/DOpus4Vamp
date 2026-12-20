/* diagmark.c - PORT ADDITION (non e' codice originale)
 *
 * Marcatori di passo per diagnosticare i blocchi di sistema.
 *
 * Perche' il titolo e non il disco: se la macchina si ferma di colpo le ultime
 * scritture su disco possono non arrivare al supporto (il log si ferma righe
 * prima del punto vero). Il TITOLO della finestra invece resta sullo schermo
 * com'era e si legge a macchina bloccata. E' cosi' che sono stati trovati i
 * tre difetti dei moduli esterni (cartella Modules/, crt0 che passa il
 * messaggio WBStartup in argv[0], tracce inaffidabili).
 *
 * Attivo solo compilando con -DDOpus_DIAG (EDIZIONE=DIAG ./build-gcc.sh):
 * in una build normale queste funzioni sono vuote.
 *
 * PORT (14/11/26): build diagnostica per il blocco totale segnalato da un
 * tester (V4 SA, OS 3.2.3, core 12856). Il titolo mostra tre parti, ognuna
 * scritta da chi la possiede:
 *     M:<programma>  C:<task orologio>  H:<task tasti rapidi>
 * Solo diagmark() scrive anche su disco (e' l'unico chiamato dal processo
 * principale); diagclk()/diaghk() girano in task semplici, dove le chiamate
 * DOS sono vietate, e toccano solo il titolo.
 */
#include "dopus.h"

#ifdef DOpus_DIAG

#include <proto/intuition.h>

static char d_main[48] = "avvio", d_clk[24] = "-", d_hk[16] = "-";
static char d_tit[2][112];
static int  d_cur = 0;

static void dcopia(char *dst, const char *s, int max)
{
    int i;

    for (i = 0; s[i] && i < max - 1; i++) dst[i] = s[i];
    dst[i] = 0;
}

static void dcat(char *dst, int *k, const char *s, int max)
{
    while (*s && *k < max - 1) dst[(*k)++] = *s++;
    dst[*k] = 0;
}

/* compone il titolo e lo mette solo se e' cambiato. Due buffer alternati:
   Intuition tiene il puntatore, non una copia. */
static void aggiorna(void)
{
    char *t = d_tit[d_cur ^ 1];
    int k = 0;

    if (!Window) return;
    dcat(t, &k, "DIAG M:", 112);
    dcat(t, &k, d_main, 112);
    dcat(t, &k, "  C:", 112);
    dcat(t, &k, d_clk, 112);
    dcat(t, &k, "  H:", 112);
    dcat(t, &k, d_hk, 112);
    if (!strcmp(t, d_tit[d_cur])) return;
    d_cur ^= 1;
    SetWindowTitles(Window, (CONST_STRPTR)t, (CONST_STRPTR)-1);
}

/* processo principale: titolo + riga nel trace */
void diagmark(const char *s)
{
    dcopia(d_main, s, sizeof(d_main));
    aggiorna();
    dtrace(s);
    dtrace("\n");
}

/* processo principale, passi frequenti: solo titolo (niente disco) */
void diagvis(const char *s)
{
    dcopia(d_main, s, sizeof(d_main));
    aggiorna();
}

/* task orologio: solo titolo */
void diagclk(const char *s)
{
    dcopia(d_clk, s, sizeof(d_clk));
    aggiorna();
}

/* task tasti rapidi: solo titolo */
void diaghk(const char *s)
{
    dcopia(d_hk, s, sizeof(d_hk));
    aggiorna();
}

#else

/* diagclk()/diaghk() esistono solo nella build diagnostica: i loro punti di
   chiamata sono tutti dentro #ifdef DOpus_DIAG, cosi' la Full e l'Aminet
   restano identiche a prima. */
void diagmark(const char *s)
{
    (void)s;
}

void diagvis(const char *s)
{
    (void)s;
}

#endif
