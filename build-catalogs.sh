#!/bin/sh
# Cataloghi italiani (locale.library) per Directory Opus 4 "Vampire Edition"
#   ./build-catalogs.sh
#
# Produce: build/catalogs/dopus4*.catalog
# Installazione sull'Amiga (i nomi sono quelli che i programmi cercano):
#   LOCALE:Catalogs/italiano/dopus4.catalog
#   LOCALE:Catalogs/italiano/dopus4_config.catalog
#   LOCALE:Catalogs/italiano/dopus4_disk.catalog
#   LOCALE:Catalogs/italiano/dopus4_icon.catalog
#   LOCALE:Catalogs/italiano/dopus4_print.catalog
#
# PERCHE' SERVE UN PASSAGGIO IN PIU' PER Program E Config:
#   GetCatalogStr(catalog, id, default) cerca i messaggi per *numero*, e il
#   numero e' l'indice dell'enum in Program/dopusstrings.h e
#   Config/configstrings.h. Il .cd originale invece contiene segnaposto
#   (STR_recremoved1..4, STR_removed_0..5) che l'enum non ha: numerando il
#   .cd cosi' com'e', dopo il primo segnaposto tutti gli ID slittano e le
#   stringhe finiscono nel posto sbagliato (testi assurdi, non crash).
#   Per quei due si rigenera un .cd "riallineato" all'ordine dell'enum,
#   prendendo i testi inglesi per nome dal .cd originale.
#   Disk/Icon/Print sono gia' allineati e si usano tali e quali.
#
# flexcat: compilato dai sorgenti https://github.com/adtools/flexcat
#   (make HOST=Linux OS=unix DEBUGSYM=-g; link con -liconv su macOS)
#   installato in AmigaVampDEV/Tools/flexcat/flexcat
# NOTA: flexcat esce con 5 quando ci sono solo *warning* (ellissi '...' non
# rispettate, STR_removed_* tolti apposta dal .cd riallineato) ma il catalogo
# lo scrive lo stesso: qui non si usa 'set -e' sui suoi codici di uscita, si
# verifica invece che i file esistano.
set -e

FLEXCAT=${FLEXCAT:-$(cd "$(dirname "$0")/../../../Tools/flexcat" && pwd)/flexcat}
SRC=$(pwd)/DOpus/src
CAT=$SRC/catalogs
OUT=$(pwd)/build/catalogs

if [ ! -x "$FLEXCAT" ]; then
    echo "flexcat non trovato in $FLEXCAT (variabile FLEXCAT per indicarlo)" >&2
    exit 1
fi

mkdir -p "$OUT"
rm -f "$OUT/filtro.log"

# --- .cd riallineati all'ordine dell'enum (solo Program e Config) -----------
# tutti e cinque passano da align_cd.py: ID espliciti dall'enum, nessuna assunzione
python3 "$SRC/catalogs/align_cd.py" "$CAT/DOpus4.cd"        "$SRC/Program/dopusstrings.h"   "$OUT/DOpus4.aligned.cd"
python3 "$SRC/catalogs/align_cd.py" "$CAT/DOpus4_Config.cd" "$SRC/Config/configstrings.h"   "$OUT/DOpus4_Config.aligned.cd"
python3 "$SRC/catalogs/align_cd.py" "$CAT/DOpus4_Disk.cd"   "$SRC/DOpus_Disk/diskstrings.h" "$OUT/DOpus4_Disk.aligned.cd"
python3 "$SRC/catalogs/align_cd.py" "$CAT/DOpus4_Icon.cd"   "$SRC/DOpus_Icon/iconstrings.h" "$OUT/DOpus4_Icon.aligned.cd"
python3 "$SRC/catalogs/align_cd.py" "$CAT/DOpus4_Print.cd"  "$SRC/DOpus_Print/printstrings.h" "$OUT/DOpus4_Print.aligned.cd"

# --- cataloghi --------------------------------------------------------------
# nome                       .cd                                  .ct
mkcat() {   # mkcat <cd> <ct> <catalogo>
    rm -f "$3"                       # cosi' non si tiene un file vecchio per buono
    $FLEXCAT "$1" "$2" catalog="$3" QUIET 2>/dev/null || true
    if [ ! -s "$3" ]; then echo "ERRORE: catalogo non creato: $3" >&2; exit 1; fi
}

mkcat "$OUT/DOpus4.aligned.cd"        "$CAT/italiano/DOpus4.ct"        "$OUT/dopus4.catalog"
mkcat "$OUT/DOpus4_Config.aligned.cd" "$CAT/italiano/DOpus4_Config.ct" "$OUT/dopus4_config.catalog"
mkcat "$OUT/DOpus4_Disk.aligned.cd"    "$CAT/italiano/Dopus4_Disk.ct"   "$OUT/dopus4_disk.catalog"
mkcat "$OUT/DOpus4_Icon.aligned.cd"    "$CAT/italiano/Dopus4_Icon.ct"   "$OUT/dopus4_icon.catalog"
mkcat "$OUT/DOpus4_Print.aligned.cd"   "$CAT/italiano/Dopus4_Print.ct"  "$OUT/dopus4_print.catalog"

# PORT (11/11/26): moduli nuovi (Vampire Center, AgenteIA, messaggi WAV).
# .cd e .ct NASCONO dalla tabella port/vamp_strings.def: stessi numeri dell'enum.
python3 "$CAT/make_vamp_cd.py" "$SRC/port/vamp_strings.def" "$CAT"
# PORT 1.1 (27/11/26): traduzioni de/fr da catalogs/vamp_tr (vedi applica_tr.py)
python3 "$CAT/applica_tr.py"
mkcat "$CAT/DOpus4_Vamp.cd"            "$CAT/italiano/DOpus4_Vamp.ct"   "$OUT/dopus4_vamp.catalog"

# PORT (11/11/26): TUTTE le lingue che hanno un .ct, ognuna nella sua cartella
# (build/catalogs/<lingua>/), pronte per LOCALE:Catalogs/<lingua>/ e per il
# pacchetto Aminet. I file in cima a build/catalogs restano l'italiano.
# PORT (13/11/26): + le traduzioni della 4.17 (dopus4-os3), cartelle con nomi
# ASCII; l'Installer le copia in LOCALE:Catalogs/<nome vero> (catala ->
# catal\xe0, espanol -> espa\xf1ol, francais -> fran\xe7ais, turkce -> t\xfcrk\xe7e,
# cestina -> \xe8e\xb9tina in ISO-8859-2). I testi nuovi nostri restano inglesi.
for LANG in italiano deutsch polski suomi catala espanol francais turkce cestina; do
    mkdir -p "$OUT/$LANG"
    for M in DOpus4 DOpus4_Config DOpus4_Disk DOpus4_Icon DOpus4_Print DOpus4_Vamp; do
        CT=$(ls "$CAT/$LANG/" | grep -i "^$M.ct$" || true)
        [ -z "$CT" ] && continue
        LOW=$(echo "$M" | tr 'A-Z' 'a-z')
        if [ "$M" = "DOpus4_Vamp" ]; then CD="$CAT/DOpus4_Vamp.cd"; else CD="$OUT/$M.aligned.cd"; fi
        # PORT (13/11/26): via le traduzioni con segnaposto printf diversi dal
        # nostro inglese (es. %7s della 4.17 dove noi passiamo un numero: crash)
        python3 "$CAT/filtra_ct.py" "$CD" "$CAT/$LANG/$CT" "$OUT/$LANG/$M.filtrato.ct" >> "$OUT/filtro.log"
        mkcat "$CD" "$OUT/$LANG/$M.filtrato.ct" "$OUT/$LANG/$LOW.catalog"
    done
done

ls -l "$OUT"/dopus4*.catalog "$OUT"/*/dopus4*.catalog
echo "OK: cataloghi in $OUT — copiarli in LOCALE:Catalogs/italiano/"
