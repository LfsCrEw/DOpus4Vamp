/* vloc.c - PORT ADDITION (11/11/26): vedi vloc.h */
#include <exec/types.h>
#include <libraries/locale.h>
#include <proto/exec.h>

/* base privata: il nome LocaleBase appartiene gia' a DirectoryOpus */
#define LocaleBase vloc_LocaleBase
#include <proto/locale.h>

#include "vloc.h"

struct LocaleBase *vloc_LocaleBase = NULL;
static struct Catalog *vloc_cat = NULL;
static int vloc_provato = 0;

#define VS(id, en, it) en,
static const char *vs_en[VS_NUM + 1] = {
#include "vamp_strings.def"
    ""
};
#undef VS

const char *vloc_str(int id)
{
    const char *def;

    if (id < 0 || id >= VS_NUM) return "";
    def = vs_en[id];

    if (!vloc_provato) {
        vloc_provato = 1;
        if ((vloc_LocaleBase = (struct LocaleBase *)OpenLibrary((CONST_STRPTR)"locale.library", 38))) {
            struct TagItem t[2];

            t[0].ti_Tag = OC_BuiltInLanguage; t[0].ti_Data = (ULONG)"english";
            t[1].ti_Tag = TAG_DONE;           t[1].ti_Data = 0;
            vloc_cat = OpenCatalogA(NULL, (STRPTR)"dopus4_vamp.catalog", t);
        }
    }
    if (vloc_cat) return (const char *)GetCatalogStr(vloc_cat, id, (STRPTR)def);
    return def;
}

void vloc_chiudi(void)
{
    if (vloc_cat) { CloseCatalog(vloc_cat); vloc_cat = NULL; }
    if (vloc_LocaleBase) { CloseLibrary((struct Library *)vloc_LocaleBase); vloc_LocaleBase = NULL; }
    vloc_provato = 0;
}
