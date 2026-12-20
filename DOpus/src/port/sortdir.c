/* sortdir.c - PORT ADDITION (non e' codice originale)
 *
 * Ordinamento della lista di una directory in un colpo solo, invece
 * dell'inserimento ordinato fatto voce per voce.
 *
 * Perche': `addfile()` inserisce ogni voce nella posizione giusta camminando la
 * lista: O(n^2) confronti per ogni lettura di cartella. Misurato con
 * tools/bench2.c su SYS:C (280 nomi veri): insertion sort 30.7 ms, merge sort
 * 2.7 ms con lo stesso comparatore. Qui si fa il secondo, ma solo quando la
 * semantica e' identica:
 *
 *   - solo se il criterio di ordinamento e' DISPLAY_NAME (per nome): con
 *     dimensione/data/protezione le cartelle usano il nome e i file un altro
 *     criterio, quindi l'ordine non e' esprimibile da un comparatore unico e
 *     si lascia fare all'originale;
 *   - solo durante getdir() (bulk_sorting), mai per gli archivi o per le voci
 *     "custom" (dirtree, lista buffer), che hanno ordinamenti propri.
 *
 * Il comparatore e' `namesort()`, lo stesso usato dall'inserimento, quindi
 * l'ordine risultante e' identico. Alla fine c'e' un controllo: se la lista non
 * risulta ordinata lo scrive sulla traccia invece di sbagliare in silenzio.
 */
#include "dopus.h"

int bulk_sorting = 0;      /* attivo solo durante la lettura massiva */
struct Directory *bulk_tail = NULL;   /* ultima voce accodata */

static struct Directory **sort_arr;
static struct Directory **sort_tmp;
static int sort_reverse;
static int sort_sep;       /* SEPARATE_MIX / DIRSFIRST / FILESFIRST */

static int group_of(struct Directory *e)
{
    return (e->type > ENTRY_FILE) ? 1 : 0;    /* 1 = cartella o device, 0 = file */
}

/* Stesso ordine dell'inserimento originale:
   - prima il gruppo (cartelle/prima o file/prima, secondo la configurazione:
     `reverse` NON inverte i gruppi, nell'originale agisce solo dentro al gruppo);
   - poi il nome con namesort(), invertito se `reverse`. */
static int cmp_entries(struct Directory *a, struct Directory *b)
{
    int c;

    if (sort_sep != SEPARATE_MIX) {
        int ga = group_of(a), gb = group_of(b);
        if (ga != gb)
            return (sort_sep == SEPARATE_DIRSFIRST) ? (gb - ga) : (ga - gb);
    }
    c = namesort(a->name, b->name);
    return sort_reverse ? -c : c;
}

static void msort(int lo, int hi)
{
    int mid, i, j, k;

    if (hi <= lo) return;
    mid = (lo + hi) / 2;
    msort(lo, mid);
    msort(mid + 1, hi);

    i = lo; j = mid + 1; k = lo;
    while (i <= mid && j <= hi) {
        if (cmp_entries(sort_arr[i], sort_arr[j]) <= 0)
            sort_tmp[k++] = sort_arr[i++];
        else
            sort_tmp[k++] = sort_arr[j++];
    }
    while (i <= mid) sort_tmp[k++] = sort_arr[i++];
    while (j <= hi) sort_tmp[k++] = sort_arr[j++];
    for (k = lo; k <= hi; k++) sort_arr[k] = sort_tmp[k];
}

void dir_sort_by_name(struct DirectoryWindow *dir, int reverse, int sep)
{
    struct Directory *e;
    int n = 0, i, bad = 0, alloc_n;

    for (e = dir->firstentry; e; e = e->next) ++n;
    if (n < 2) {
        dtracehex("SORT voci", (ULONG)n);
        return;
    }

    /* PORT (11/11/26): la dimensione allocata si ricorda a parte: prima la
       FreeMem usava `n` dopo che era stato riassegnato */
    alloc_n = n + 1;
    sort_arr = AllocMem(alloc_n * sizeof(struct Directory *), MEMF_PUBLIC);
    sort_tmp = AllocMem(alloc_n * sizeof(struct Directory *), MEMF_PUBLIC);
    if (!sort_arr || !sort_tmp) {
        if (sort_arr) FreeMem(sort_arr, alloc_n * sizeof(struct Directory *));
        if (sort_tmp) FreeMem(sort_tmp, alloc_n * sizeof(struct Directory *));
        dtrace("SORT: memoria insufficiente, resta l'ordine di lettura\n");
        sort_arr = sort_tmp = NULL;
        return;
    }

    i = 0;
    for (e = dir->firstentry; e && i < n; e = e->next) sort_arr[i++] = e;
    n = i;

    sort_reverse = reverse;
    sort_sep = sep;
    msort(0, n - 1);

    /* ricatena nell'ordine nuovo, sistemando i puntatori last */
    for (i = 0; i < n; i++) {
        sort_arr[i]->next = (i + 1 < n) ? sort_arr[i + 1] : NULL;
        sort_arr[i]->last = (i > 0) ? sort_arr[i - 1] : NULL;
    }
    dir->firstentry = sort_arr[0];
    dir->firstdir = NULL;
    dir->firstfile = NULL;
    for (i = 0; i < n; i++) {
        if (sort_arr[i]->type <= ENTRY_FILE) {
            if (!dir->firstfile) dir->firstfile = sort_arr[i];
        }
        else if (!dir->firstdir) dir->firstdir = sort_arr[i];
    }

    /* autoverifica: ordine monotono col comparatore vero, quindi anche i
       gruppi (cartelle prima / file prima) devono risultare in ordine */
    for (i = 0; i + 1 < n; i++) {
        if (cmp_entries(sort_arr[i], sort_arr[i + 1]) > 0) { bad = i + 1; break; }
    }

    FreeMem(sort_arr, alloc_n * sizeof(struct Directory *));
    FreeMem(sort_tmp, alloc_n * sizeof(struct Directory *));
    sort_arr = sort_tmp = NULL;

    dtracehex("SORT voci", (ULONG)n);
    if (bad) dtracehex("SORT ERRORE alla voce", (ULONG)bad);
    else dtrace("SORT ordine ok\n");
}
