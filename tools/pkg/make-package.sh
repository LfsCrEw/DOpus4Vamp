#!/bin/sh
# make-package.sh - PORT ADDITION (11/11/26, aggiornato 13/11/26 per la 1.0)
# Pacchetto di Directory Opus 4 Vampire Edition 1.1.5 (26/12/26).
#
#   tools/pkg/make-package.sh            (dalla cartella DOpus4-GCC)
#
# Produce in dist/:
#   DOpus4Vamp.lha        programma + Installer + cataloghi + guide
#   DOpus4Vamp.readme     il readme Aminet (stesso testo che sta nell'archivio)
#   DOpus4Vamp-src.lha    sorgenti completi (GPL) e script di build
#   DOpus4Vamp-src.readme il readme Aminet dei sorgenti
#   DOpus4Vamp/ e DOpus4Vamp-src/ restano anche scompattati (per copiarli
#   sull'Amiga e fare l'archivio la')
#
# ATTENZIONE: cancella e ricrea dist/. I readme veri stanno in pkg/.
#
# Prima ricompila tutto e rigenera i cataloghi: il pacchetto non puo'
# contenere un binario vecchio.
set -e
ROOT=$(pwd)
SRC=$ROOT/DOpus/src
B=$ROOT/build
OUT=$ROOT/dist
PROG=$B/DirectoryOpus
README=$ROOT/pkg/DOpus4Vamp.readme
ARC=DOpus4Vamp
P=$OUT/DOpus4Vamp
ICO="python3 -I $ROOT/tools/pkg/mkicon.py"
MV="SYS:Utilities/MultiView"

# PORT 1.1.5: testi troppo lunghi = l'Installer non parte (27/12/26)
python3 -I "$ROOT/tools/pkg/controlla-install.py" "$ROOT/pkg/Install"

./build-gcc.sh > /dev/null
./build-catalogs.sh > /dev/null

rm -rf "$OUT"
mkdir -p "$P/Program/Libs" "$P/Program/Modules" "$P/Program/C" "$P/Program/S" \
         "$P/Program/Docs" "$P/Catalogs" "$P/Help" "$P/Default"

# --- programma
cp "$PROG"                   "$P/Program/"
# PORT 1.1.4 (24/12/26): la libreria resta la 22.20 provata della 1.1.2, lo stesso
# file (l'Installer comunque non sostituisce una 22.20 con un'altra 22.20).
# Se manca la copia (sorgenti scaricati) si usa quella appena compilata.
LIB=$ROOT/build/libreria-22.20/dopus4vamp.library
[ -f "$LIB" ] || LIB=$B/dopus4vamp.library
cp "$LIB"                    "$P/Program/Libs/dopus4vamp.library"
for m in ConfigOpus DOpus_Disk DOpus_Icon DOpus_Print DOpus_Vamp DOpus_AgenteIA DOpus_Play DOpus_Tasti; do
    cp "$B/$m" "$P/Program/Modules/"
done
for c in DOpusRT DOpusCmd WavPlay; do cp "$B/$c" "$P/Program/C/"; done
# PORT 1.1.1: strumenti Split/Combine/Checksum/Hilite e file di opzioni d'esempio
for c in Split Combine Checksum Hilite; do cp "$B/strumenti/$c" "$P/Program/C/"; done
cp "$ROOT/pkg/DirectoryOpus.opts.esempio" "$P/Program/"

# --- aiuto (S/ della cartella del programma)
cp "$SRC/Program/DirectoryOpus_English.hlp" "$P/Program/S/DirectoryOpus.HLP"
cp "$SRC/Config/ConfigOpus.HLP"             "$P/Program/S/ConfigOpus.HLP"
cp "$SRC/Config/CO_Deutsch.HLP"             "$P/Program/S/CO_Deutsch.HLP"
cp "$SRC/Program/DirectoryOpus_English.hlp" "$P/Help/DirectoryOpus_English.HLP"
cp "$SRC/Program/DirectoryOpus_Italiano.hlp" "$P/Help/DirectoryOpus_Italiano.HLP"
cp "$SRC/Program/DirectoryOpus.hlp"         "$P/Help/DirectoryOpus_Deutsch.HLP"

# --- cataloghi (una cartella per lingua)
for L in italiano deutsch polski suomi catala espanol francais turkce cestina; do
    mkdir -p "$P/Catalogs/$L"
    cp "$B/catalogs/$L/"*.catalog "$P/Catalogs/$L/"
done

# --- PORT 1.1: sorgenti aperti dei cataloghi (.cd + .ct) per i traduttori
T=$P/Catalogs/Translations
mkdir -p "$T"
cp "$SRC"/catalogs/*.cd "$T/"
for L in italiano deutsch polski suomi catala espanol francais turkce cestina; do
    mkdir -p "$T/$L"; cp "$SRC/catalogs/$L/"*.ct "$T/$L/"
done

# --- documentazione
cp "$ROOT/pkg/DOpus4Vamp.guide"          "$P/Program/Docs/"
cp "$ROOT/pkg/DOpus4Vamp_italiano.guide" "$P/Program/Docs/"
cp "$ROOT/DOpus/README.txt"              "$P/Program/Docs/COPYING"
cp "$ROOT/NOTICE"                        "$P/Program/Docs/NOTICE"
cp "$README"                            "$P/DOpus4Vamp.readme"
cp "$ROOT/pkg/Install"                   "$P/"
# configurazione predefinita (MakeDefCfg: drive standard, menu "Vampire Mods");
# l'Installer la copia solo alla prima installazione
cp "$ROOT/pkg/Default/DirectoryOpus.CFG"  "$P/Default/"
# PORT 1.1: classi dei tipi di file (64), l'Installer le mette in S:
cp "$ROOT/pkg/classi/DirectoryOpus.CLA"   "$P/Default/"
# PORT 1.1 (29/11/26): Bonus, icone 64x64 dell'utente (non si installano)
cp -R "$ROOT/pkg/Bonus" "$P/"
cp "$ROOT/pkg/Bonus.info" "$P/"
# PORT 1.1.1: il cassetto vuoto Casetto sparirebbe dall'archivio (solo file):
# un piccolo testo lo tiene in vita
printf 'Drawer to try the 64x64 drawer icon.\nCassetto per provare l icona 64x64 del cassetto.\n' > "$P/Bonus/Icone64x64/Casetto/ReadMe.txt"

# --- icone: PORT 1.1 (26/11/26) le 23 icone della 1.0.1 (pkg/icons/pacchetto,
# copiate dal pacchetto 1.0.1): MAI
# rigenerarle (regola dell'utente). Il vecchio mkicon.py resta solo per file nuovi.
( cd "$ROOT/pkg/icons/pacchetto" && find . -name '*.info' | while read f; do
    d=$(dirname "$f")
    case "$d" in
      .) cp "$f" "$OUT/" ;;
      ./DOpus4Vamp*) mkdir -p "$OUT/$d" && cp "$f" "$OUT/$f" ;;
    esac
  done )

# --- archivi
cp "$README" "$OUT/$ARC.readme"
cp "$ROOT/pkg/DOpus4Vamp-src.readme" "$OUT/DOpus4Vamp-src.readme"
find "$P" -name '.DS_Store' -delete
# PORT 1.1.1: solo FILE, niente voci di cartella -lhd- (Unarc del 3.9 si ferma
# su "Cartella/"; vedi Scoperte-Amiga/distribuzione.md)
( cd "$OUT" && find DOpus4Vamp DOpus4Vamp.info -type f -print0 | sort -z | xargs -0 lha -aq $ARC.lha )

S=$OUT/src/DOpus4Vamp-src
mkdir -p "$S/tools"
cp -R "$ROOT/DOpus" "$S/"
rm -rf "$S/DOpus/attic"
cp "$ROOT/build-gcc.sh" "$ROOT/build-catalogs.sh" "$S/"
cp "$ROOT"/tools/*.c "$S/tools/"
cp -R "$ROOT/tools/pkg" "$ROOT/pkg" "$S/tools/"
# PORT 1.1.2 (21/12/26): le copie di riserva locali non vanno nei sorgenti
rm -rf "$S"/tools/pkg/_vecchio "$S"/tools/pkg/backup-*
cp "$ROOT/pkg/DOpus4Vamp-src.readme" "$S/"
cp "$ROOT/NOTICE" "$ROOT/LICENSE" "$S/"
find "$S" -name '.DS_Store' -delete
# PORT 1.1.1 (30/11/26): niente percorsi privati nei sorgenti pubblicati
# (cartella del compilatore sul Mac, volumi dell'Amiga di sviluppo).
grep -rlI -e '/Users/' -e 'Dat[i]2\?:' -e 'Progett[i]_Amiga' "$S" | while read f; do
    sed -i '' -e 's|/Users/[^/]*/AmigaVampDEV/Tools/ApolloCrossDev|${HOME}/ApolloCrossDev|g' \
              -e 's|Dat[i]2:|Work2:|g' -e 's|Dat[i]:|Work:|g' \
              -e 's|Progett[i]_Amiga/|Projects/|g' "$f"
done
( cd "$OUT/src" && find DOpus4Vamp-src -type f -print0 | sort -z | xargs -0 lha -aq ../DOpus4Vamp-src.lha )
mv "$S" "$OUT/DOpus4Vamp-src"      # resta anche scompattato
rm -rf "$OUT/src"

ls -l "$OUT"
