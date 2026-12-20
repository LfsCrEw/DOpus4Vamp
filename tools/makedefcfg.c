/* MakeDefCfg - PORT (13/11/26): scrive la configurazione di DEFAULT di
 * Directory Opus 4.16 Vampire Edition in un file, senza toccare quella
 * dell'utente.
 *
 *   MakeDefCfg <file>        es. MakeDefCfg RAM:DirectoryOpus.CFG.def
 *
 * Usa le stesse funzioni della libreria che usa DOpus quando non trova
 * nessuna .CFG (DefaultConfig + SaveConfig). Unica differenza: i pulsanti
 * dei drive. DefaultConfig li riempie con i dispositivi del sistema su cui
 * gira (DoGetDevices), quindi un file fatto sulla macchina di sviluppo
 * conterrebbe volumi privati (Work:, Work2:...). Qui si sostituiscono con un
 * elenco di soli volumi e assegnazioni standard di AmigaOS.
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <dopus/config.h>
#include <proto/dopus.h>
#include <string.h>

struct DOpusBase *DOpusBase = NULL;

static const char *drive_std[][2] = {
    { "DF0:",    "DF0:"    },
    { "RAM:",    "RAM:"    },
    { "SYS:",    "SYS:"    },
    { "DOpus",   "PROGDIR:"},
    { "C:",      "C:"      },
    { "S:",      "S:"      },
    { "L:",      "L:"      },
    { "LIBS:",   "LIBS:"   },
    { "DEVS:",   "DEVS:"   },
    { "FONTS:",  "FONTS:"  },
    { "LOCALE:", "LOCALE:" },
    { "ENV:",    "ENV:"    },
    { "ENVARC:", "ENVARC:" },
    { "T:",      "T:"      },
    { "HELP:",   "HELP:"   },
    { NULL, NULL }
};

int main(void)
{
    struct ConfigStuff cs;
    struct Config *cfg;
    struct RDArgs *rda;
    LONG argv_rd[1] = { 0 };
    char nome[256];
    int i, rc = 20;

    /* ReadArgs: con questo startup argv non arriva (nome vuoto) */
    if (!(rda = ReadArgs((STRPTR)"FILE/A", argv_rd, NULL))) {
        Printf((STRPTR)"Usage: MakeDefCfg <file>\n");
        return 10;
    }
    strncpy(nome, (char *)argv_rd[0], sizeof(nome) - 1);
    nome[sizeof(nome) - 1] = 0;
    FreeArgs(rda);
    if (!(DOpusBase = (struct DOpusBase *)OpenLibrary((STRPTR)"dopus4vamp.library", 22))) {
        Printf((STRPTR)"cannot open dopus4vamp.library\n");
        return 20;
    }
    if (!(cfg = (struct Config *)AllocMem(sizeof(struct Config), MEMF_CLEAR))) {
        CloseLibrary((struct Library *)DOpusBase);
        return 20;
    }
    memset(&cs, 0, sizeof(cs));
    cs.config = cfg;

    DefaultConfig(&cs);

    /* drive: via quelli del sistema, dentro solo quelli standard. Le stringhe
       vecchie restano allocate (programma che esce subito: non importa);
       NON si chiama FreeConfig, che proverebbe a liberare quelle statiche. */
    for (i = 0; i < DRIVECOUNT; i++) {
        /* tutto il campo: azzerare solo il primo byte lasciava nel file i
           resti dei nomi del sistema (es. "iami:", "ython:") */
        memset(&cfg->drive[i], 0, sizeof(cfg->drive[i]));
        cfg->drive[i].function = NULL;
    }
    for (i = 0; drive_std[i][0] && i < DRIVECOUNT; i++) {
        strncpy(cfg->drive[i].name, drive_std[i][0], sizeof(cfg->drive[i].name) - 1);
        cfg->drive[i].function = (char *)drive_std[i][1];
        cfg->drive[i].key  = 0xff;
        cfg->drive[i].qual = 0;
        cfg->drive[i].fpen = 1;
        cfg->drive[i].bpen = 0;
    }

    {   /* il file si puo' creare? (diagnosi: SaveConfig non dice perche') */
        BPTR f = Open((STRPTR)nome, MODE_NEWFILE);
        if (!f) { Printf((STRPTR)"cannot create %s (%ld)\n", (LONG)nome, IoErr()); goto fine; }
        Close(f);
    }
    if (SaveConfig(nome, &cs)) {
        Printf((STRPTR)"saved %s\n", (LONG)nome);
        rc = 0;
    }
    else Printf((STRPTR)"SaveConfig failed (%ld)\n", IoErr());

fine:
    CloseLibrary((struct Library *)DOpusBase);
    return rc;
}
