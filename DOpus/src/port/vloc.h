/* vloc.h - PORT ADDITION (11/11/26)
 *
 * Localizzazione dei moduli nuovi del port (Vampire Center, AgenteIA, motore
 * audio WAV). I testi INTERNI sono in inglese (standard Aminet); le altre
 * lingue arrivano dal catalogo  LOCALE:Catalogs/<lingua>/dopus4_vamp.catalog.
 *
 * Una sola tabella: port/vamp_strings.def  ->  VS(ID, "inglese", "italiano").
 * Da li' lo script catalogs/make_vamp_cd.py genera il .cd e il .ct italiano,
 * cosi' testo inglese, italiano e numero non possono disallinearsi.
 *
 * Uso:   S(VS_QUALCOSA)  -> il testo nella lingua dell'utente.
 * Il catalogo si apre alla prima richiesta; vloc_chiudi() alla fine.
 * Usa una base locale.library PRIVATA: DirectoryOpus ha gia' la sua.
 */
#ifndef PORT_VLOC_H
#define PORT_VLOC_H

#define VS(id, en, it) id,
enum {
#include "vamp_strings.def"
    VS_NUM
};
#undef VS

const char *vloc_str(int id);
void        vloc_chiudi(void);

#define S(id) vloc_str(id)

#endif
