#!/bin/sh
# Directory Opus 4 "Vampire Edition" - build con m68k-amigaos-gcc (cross)
#   ./build-gcc.sh [clean]
# Produce: build/DirectoryOpus  +  build/dopus4vamp.library
set -e
TC=${TC:-$HOME/AmigaVampDEV/Tools/ApolloCrossDev/Compilers/GCC-6.50-Stable}
CC=$TC/bin/m68k-amigaos-gcc
VASM=$TC/bin/vasmm68k_mot
ASMFLAGS="-Fhunk -m68020 -I$TC/m68k-amigaos/ndk-include"
SRC=$(pwd)/DOpus/src
OUT=$(pwd)/build
mkdir -p $OUT/obj
[ "$1" = "clean" ] && rm -f $OUT/obj/*.o $OUT/DirectoryOpus $OUT/dopus4vamp.library

INC="-I$SRC/include -I$SRC/port"
# PORT 1.1.2: intestazioni di tremor.library, servono solo ad ahiaudio.c
TREMOR="-I$SRC/port/tremor_sdk"

# PORT (13/11/26): EDIZIONE=AMINET ./build-gcc.sh compila SOLO il programma
# con -DDOPUS_AMINET (requester verso l'Apollo Vampire Lair, vedi
# Program/aminet.c) in build/aminet/DirectoryOpus. Libreria, ConfigOpus e
# moduli sono identici nelle due edizioni. Senza EDIZIONE: Full Edition.
if [ "$EDIZIONE" = "AMINET" ]; then
  CC=$TC/bin/m68k-amigaos-gcc
  A=$OUT/aminet; mkdir -p $A/obj
  CFLAGS="-m68020 -O2 -fno-strict-aliasing -Wno-pointer-sign -DDOPUS_AMINET"
  echo "== Program (Aminet Edition)"
  for f in $SRC/Program/*.c; do
    case "$f" in *assembly.c) continue;; esac
    $CC $CFLAGS $INC -I$SRC/Program -c "$f" -o $A/obj/p_$(basename $f .c).o
  done
  for f in stubs dopustrace trace diagmark faststr sortdir chunky pip ammx_uso appunti arnecanali; do
    $CC $CFLAGS $INC -I$SRC/Program -c $SRC/port/$f.c -o $A/obj/port_$f.o
  done
  $CC $CFLAGS $INC -I$SRC/port -c $SRC/port/vloc.c -o $A/obj/port_vloc.o
  $VASM $ASMFLAGS -o $A/obj/a_chipimage.o $SRC/Program/chipimage.asm
  $VASM $ASMFLAGS -o $A/obj/a_assembly.o  $SRC/Program/assembly.asm
  $CC $CFLAGS $INC -c $SRC/port/pila.c -o $A/obj/port_pila.o
  $VASM $ASMFLAGS -o $A/obj/a_pila.o $SRC/port/pila_asm.asm
  $VASM -Fhunk -m68080 -o $A/obj/a_ammx080.o $SRC/port/ammx080.asm
  $CC -m68020 -o $A/DirectoryOpus $A/obj/p_*.o $A/obj/port_*.o \
      $A/obj/a_chipimage.o $A/obj/a_assembly.o $A/obj/a_pila.o $A/obj/a_ammx080.o -lamiga
  echo "OK: $A/DirectoryOpus (Aminet Edition)"
  exit 0
fi
# PORT (14/11/26): EDIZIONE=DIAG ./build-gcc.sh compila SOLO il programma
# (Full Edition) con -DDOpus_DIAG in build/diag/DirectoryOpus: build
# diagnostica per i blocchi di sistema (titolo M:/C:/H: e trace su disco,
# vedi port/diagmark.c). Non e' per la distribuzione.
if [ "$EDIZIONE" = "DIAG" ]; then
  CC=$TC/bin/m68k-amigaos-gcc
  A=$OUT/diag; mkdir -p $A/obj
  CFLAGS="-m68020 -O2 -fno-strict-aliasing -Wno-pointer-sign -DDOpus_DIAG"
  echo "== Program (diagnostica)"
  for f in $SRC/Program/*.c; do
    case "$f" in *assembly.c) continue;; esac
    $CC $CFLAGS $INC -I$SRC/Program -c "$f" -o $A/obj/p_$(basename $f .c).o
  done
  for f in stubs dopustrace trace diagmark faststr sortdir chunky pip ammx_uso appunti arnecanali; do
    $CC $CFLAGS $INC -I$SRC/Program -c $SRC/port/$f.c -o $A/obj/port_$f.o
  done
  $CC $CFLAGS $INC -I$SRC/port -c $SRC/port/vloc.c -o $A/obj/port_vloc.o
  $VASM $ASMFLAGS -o $A/obj/a_chipimage.o $SRC/Program/chipimage.asm
  $VASM $ASMFLAGS -o $A/obj/a_assembly.o  $SRC/Program/assembly.asm
  $CC $CFLAGS $INC -c $SRC/port/pila.c -o $A/obj/port_pila.o
  $VASM $ASMFLAGS -o $A/obj/a_pila.o $SRC/port/pila_asm.asm
  $VASM -Fhunk -m68080 -o $A/obj/a_ammx080.o $SRC/port/ammx080.asm
  $CC -m68020 -o $A/DirectoryOpus $A/obj/p_*.o $A/obj/port_*.o \
      $A/obj/a_chipimage.o $A/obj/a_assembly.o $A/obj/a_pila.o $A/obj/a_ammx080.o -lamiga
  echo "OK: $A/DirectoryOpus (diagnostica)"
  exit 0
fi
# -DDOpus_DIAG riattiva i marcatori di passo nel titolo della finestra
# (port/diagmark.c): servono a diagnosticare i blocchi di sistema, perche' il
# titolo resta leggibile a macchina ferma mentre le ultime scritture su disco
# si perdono. In una build normale non fanno nulla.
CFLAGS="-m68020 -O2 -fno-strict-aliasing -Wno-pointer-sign"

echo "== Program"
for f in $SRC/Program/*.c; do
  # PORT (13/11/26): archive.c di nuovo compilato (header XAD 12.1 in
  # include/, presi da xadmasterdev.lha di Aminet)
  case "$f" in *assembly.c|*/ahiaudio.c) continue;; esac
  $CC $CFLAGS $INC -I$SRC/Program -c "$f" -o $OUT/obj/p_$(basename $f .c).o
done
$CC $CFLAGS $INC -I$SRC/Program -c $SRC/port/stubs.c     -o $OUT/obj/port_stubs.o
# PORT (13/11/26): archive_stub.c non piu' usato (archivi riattivati)
$CC $CFLAGS $INC -I$SRC/Program $TREMOR -c $SRC/Program/ahiaudio.c -o $OUT/obj/p_ahiaudio.o
$CC $CFLAGS $INC -I$SRC/Program -c $SRC/port/dopustrace.c  -o $OUT/obj/port_dopustrace.o
$CC $CFLAGS $INC -I$SRC/Program -c $SRC/port/trace.c       -o $OUT/obj/port_trace.o
$CC $CFLAGS $INC -I$SRC/Program -c $SRC/port/diagmark.c     -o $OUT/obj/port_diagmark.o
$CC $CFLAGS $INC -I$SRC/Program -c $SRC/port/faststr.c      -o $OUT/obj/port_faststr.o
$CC $CFLAGS $INC -I$SRC/Program -c $SRC/port/sortdir.c      -o $OUT/obj/port_sortdir.o
$CC $CFLAGS $INC -I$SRC/Program -c $SRC/port/chunky.c       -o $OUT/obj/port_chunky.o
$CC $CFLAGS $INC -I$SRC/Program -c $SRC/port/pip.c          -o $OUT/obj/port_pip.o
# PORT 1.1 (25/11/26): AMMX usato da DOpus (audio WAV, visore IFF)
$CC $CFLAGS $INC -I$SRC/Program -c $SRC/port/ammx_uso.c     -o $OUT/obj/port_ammx_uso.o
# PORT 1.1 (26/11/26): copia/incolla nei campi di testo (DirectoryOpus + ConfigOpus)
$CC $CFLAGS $INC -I$SRC/Program -c $SRC/port/appunti.c      -o $OUT/obj/port_appunti.o
# PORT 1.1.1 (29/11/26): registro comune dei canali Arne (con The Arniex)
$CC $CFLAGS $INC -I$SRC/Program -c $SRC/port/arnecanali.c   -o $OUT/obj/port_arnecanali.o
$VASM -Fhunk -m68080 -o $OUT/obj/a_ammx080.o $SRC/port/ammx080.asm
# PORT (11/11/26): testi localizzati dei moduli nuovi (catalogo dopus4_vamp)
$CC $CFLAGS $INC -I$SRC/port -c $SRC/port/vloc.c -o $OUT/obj/port_vloc.o
$VASM $ASMFLAGS -o $OUT/obj/a_chipimage.o $SRC/Program/chipimage.asm
$VASM $ASMFLAGS -o $OUT/obj/a_assembly.o  $SRC/Program/assembly.asm
# PORT (14/11/26): stack minimo garantito al programma (port/pila.c)
$CC $CFLAGS $INC -c $SRC/port/pila.c -o $OUT/obj/port_pila.o
$VASM $ASMFLAGS -o $OUT/obj/a_pila.o $SRC/port/pila_asm.asm
# Config/lsprintf.asm non serve nel programma: Program/assembly.asm definisce gia'
# _lsprintf (e nel programma creava un "multiple definition").
# $VASM $ASMFLAGS -o $OUT/obj/a_lsprintf.o  $SRC/Config/lsprintf.asm

echo "== Library"
for f in $SRC/Library/*.c; do
  $CC $CFLAGS $INC -I$SRC/Library -c "$f" -o $OUT/obj/l_$(basename $f .c).o
done
# traccia anche dentro la libreria (debug)
$CC $CFLAGS $INC -I$SRC/Library -c $SRC/port/dopustrace.c -o $OUT/obj/l_dopustrace.o
$CC $CFLAGS $INC -I$SRC/Library -c $SRC/port/trace.c      -o $OUT/obj/l_trace.o
$VASM $ASMFLAGS -o $OUT/obj/a_data.o       $SRC/Library/data.a
$VASM $ASMFLAGS -o $OUT/obj/a_functions.o  $SRC/Library/functions.a
$VASM $ASMFLAGS -o $OUT/obj/a_functions2.o $SRC/Library/functions2.a
$VASM $ASMFLAGS -o $OUT/obj/a_graphics.o   $SRC/Library/graphics.a
# glue della libreria: romtag, LibBases, init/Open/Close/Expunge, functable
$VASM $ASMFLAGS -I$SRC/Library -o $OUT/obj/a_dopuslib.o   $SRC/Library/dopuslib.a
$VASM $ASMFLAGS -o $OUT/obj/a_libsupport.o $SRC/port/libsupport.a

echo "== link libreria"
# a_dopuslib.o va PRIMA: contiene il romtag (RTC_MATCHWORD), che exec cerca
# all'inizio del primo hunk del file.
$CC -m68020 -nostartfiles -o $OUT/dopus4vamp.library \
    $OUT/obj/a_dopuslib.o $OUT/obj/l_*.o \
    $OUT/obj/a_data.o $OUT/obj/a_functions.o $OUT/obj/a_functions2.o $OUT/obj/a_graphics.o \
    $OUT/obj/a_libsupport.o \
    $TC/m68k-amigaos/lib/libc.a -lamiga

echo "== ConfigOpus"
for f in $SRC/Config/*.c; do
  $CC $CFLAGS $INC -I$SRC/Config -I$SRC/Program -c "$f" -o $OUT/obj/c_$(basename $f .c).o
done
$VASM $ASMFLAGS -I$SRC/Config -o $OUT/obj/c_chipdata.o $SRC/Config/chipdata.asm
$VASM $ASMFLAGS -o $OUT/obj/c_lsprintf.o $SRC/Config/lsprintf.asm
$CC $CFLAGS $INC -c $SRC/port/pp_stub.c -o $OUT/obj/c_ppstub.o
$CC -m68020 -o $OUT/ConfigOpus $OUT/obj/c_*.o $OUT/obj/port_trace.o $OUT/obj/port_appunti.o -lamiga

echo "== DOpusRT"
$CC $CFLAGS $INC -I$SRC/Program -I$SRC/DOpusRT -c $SRC/DOpusRT/DOpusRT.c -o $OUT/obj/rt_main.o
$VASM $ASMFLAGS -I$SRC/DOpusRT -o $OUT/obj/rt_asm.o $SRC/DOpusRT/DOpusRTAsm.asm
$CC -m68020 -o $OUT/DOpusRT $OUT/obj/rt_main.o $OUT/obj/rt_asm.o -lamiga

# ConfigOpus v2: MESSO DA PARTE (sorgenti in DOpus/attic/ConfigV2/, fuori da src/).
# Era diventato troppo costoso; la base di lavoro e' il ConfigOpus originale.
# Per riprenderlo: rimettere la cartella in src/ e ripristinare questo blocco.

echo "== DOpus_Disk (format / install / diskcopy / diskop)"
for f in $SRC/DOpus_Disk/*.c; do
  $CC $CFLAGS $INC -I$SRC/DOpus_Disk -I$SRC/Program -c "$f" -o $OUT/obj/dk_$(basename $f .c).o
done
$VASM $ASMFLAGS -I$SRC/DOpus_Disk -o $OUT/obj/dk_lsprintf.o $SRC/DOpus_Disk/lsprintf.asm
$CC -m68020 -o $OUT/DOpus_Disk $OUT/obj/dk_*.o $OUT/obj/port_trace.o $OUT/obj/port_appunti.o -lamiga

echo "== DOpus_Icon"
for f in $SRC/DOpus_Icon/*.c; do
  $CC $CFLAGS $INC -I$SRC/DOpus_Icon -I$SRC/Program -c "$f" -o $OUT/obj/ic_$(basename $f .c).o
done
$VASM $ASMFLAGS -I$SRC/DOpus_Icon -o $OUT/obj/ic_lsprintf.o $SRC/DOpus_Icon/lsprintf.asm
$CC -m68020 -o $OUT/DOpus_Icon $OUT/obj/ic_*.o $OUT/obj/port_trace.o $OUT/obj/port_appunti.o -lamiga

echo "== DOpus_Print"
for f in $SRC/DOpus_Print/*.c; do
  $CC $CFLAGS $INC -I$SRC/DOpus_Print -I$SRC/Program -c "$f" -o $OUT/obj/pr_$(basename $f .c).o
done
$VASM $ASMFLAGS -I$SRC/DOpus_Print -o $OUT/obj/pr_lsprintf.o $SRC/DOpus_Print/lsprintf.asm
$CC -m68020 -o $OUT/DOpus_Print $OUT/obj/pr_*.o $OUT/obj/port_trace.o $OUT/obj/port_appunti.o -lamiga

# PORT 1.1: port/amigent.c = collegamento facoltativo con amigentd 1.5.0
# (AgenteIA, DOpusCmd, Vampire Center)
$CC $CFLAGS $INC -c $SRC/port/amigent.c -o $OUT/obj/port_amigent.o
echo "== DOpus_AgenteIA (modulo AgenteIA, stile 1992)"
# PORT (11/11/26): il modulo AgenteIA non e' piu' MUI: e' un requester in
# stile 1992 sulla finestra di DOpus (agent_req.c). Niente -lmui, niente ibrido.
$CC $CFLAGS $INC -I$SRC/Program -I$SRC/DOpus_Agent -I$SRC/port -c $SRC/DOpus_Agent/agent_req.c -o $OUT/obj/ag_main.o
# strato GUI comune a tutti i moduli (requester in stile 1992): port/gui1992.c
$CC $CFLAGS $INC -I$SRC/Program -I$SRC/port -c $SRC/port/gui1992.c -o $OUT/obj/gui1992.o
$CC -m68020 -o $OUT/DOpus_AgenteIA $OUT/obj/ag_main.o $OUT/obj/gui1992.o $OUT/obj/port_trace.o $OUT/obj/port_vloc.o $OUT/obj/port_amigent.o -lamiga

echo "== DOpusCmd (bus di sola lettura per l'agente)"
$CC $CFLAGS $INC -I$SRC/Program -c $SRC/../../tools/DOpusCmd.c -o $OUT/obj/cmd_main.o
$CC -m68020 -o $OUT/DOpusCmd $OUT/obj/cmd_main.o $OUT/obj/port_amigent.o -lamiga
# PORT (13/11/26): MakeDefCfg, scrive la .CFG di default (drive standard)
$CC $CFLAGS $INC -c $SRC/../../tools/makedefcfg.c -o $OUT/obj/mkdefcfg.o
$CC -m68020 -o $OUT/MakeDefCfg $OUT/obj/mkdefcfg.o -lamiga

echo "== DOpus_Vamp (Vampire Center, stile 1992)"
$CC $CFLAGS $INC -I$SRC/DOpus_Vamp -I$SRC/Program -I$SRC/port -c $SRC/DOpus_Vamp/DOpus_Vamp.c -o $OUT/obj/vm_main.o
$CC $CFLAGS $INC -I$SRC/DOpus_Vamp -I$SRC/Program -c $SRC/DOpus_Vamp/misura.c    -o $OUT/obj/vm_mis.o
$CC $CFLAGS $INC -I$SRC/DOpus_Vamp -I$SRC/Program -c $SRC/DOpus_Vamp/do_vamp_audio.c -o $OUT/obj/vm_aud.o
$CC $CFLAGS $INC -I$SRC/DOpus_Vamp -I$SRC/Program -c $SRC/DOpus_Vamp/do_vamp_img.c -o $OUT/obj/vm_img.o
$CC $CFLAGS $INC -I$SRC/DOpus_Vamp -I$SRC/Program -I$SRC/port -c $SRC/DOpus_Vamp/ammx.c -o $OUT/obj/vm_ammx.o   # PORT 1.1: pagina AMMX
$CC $CFLAGS $INC -I$SRC/DOpus_Vamp -I$SRC/Program -c $SRC/port/chunky.c      -o $OUT/obj/vm_chunky.o
$CC $CFLAGS $INC -I$SRC/Program -DAHIMODULE $TREMOR -c $SRC/Program/ahiaudio.c -o $OUT/obj/ag_ahiaudio.o
$VASM $ASMFLAGS -o $OUT/obj/vm_asm.o $SRC/DOpus_Vamp/vampaudio.asm
# PORT (11/11/26): v0.4 senza MUI, requester in stile 1992 su port/gui1992.c
$CC -m68020 -o $OUT/DOpus_Vamp $OUT/obj/vm_main.o $OUT/obj/gui1992.o $OUT/obj/port_vloc.o $OUT/obj/vm_mis.o $OUT/obj/vm_aud.o $OUT/obj/vm_img.o $OUT/obj/vm_asm.o $OUT/obj/vm_chunky.o $OUT/obj/vm_ammx.o $OUT/obj/a_ammx080.o $OUT/obj/port_ammx_uso.o $OUT/obj/ag_ahiaudio.o $OUT/obj/port_arnecanali.o $OUT/obj/port_trace.o $OUT/obj/port_dopustrace.o $OUT/obj/port_amigent.o -lamiga

echo "== DOpus_Play (mini player in sottofondo, 1.1.2)"
$CC $CFLAGS $INC -c $SRC/DOpus_Play/DOpus_Play.c -o $OUT/obj/pl_main.o
$CC -m68020 -o $OUT/DOpus_Play $OUT/obj/pl_main.o $OUT/obj/ag_ahiaudio.o $OUT/obj/port_arnecanali.o $OUT/obj/port_ammx_uso.o $OUT/obj/a_ammx080.o $OUT/obj/port_trace.o $OUT/obj/port_dopustrace.o $OUT/obj/port_vloc.o -lamiga

echo "== link eseguibile"
$CC -m68020 -o $OUT/DirectoryOpus $OUT/obj/p_*.o $OUT/obj/port_*.o \
    $OUT/obj/a_chipimage.o $OUT/obj/a_assembly.o $OUT/obj/a_pila.o $OUT/obj/a_ammx080.o -lamiga
echo "OK: $OUT/DirectoryOpus + $OUT/dopus4vamp.library"

echo "== TestAhiUnit (sonda ahi.device/audio.device) e WavPlay (player WAV)"
$CC $CFLAGS $INC -I$SRC/Program -c $SRC/../../tools/TestAhiUnit.c -o $OUT/obj/tu_main.o
$CC -m68020 -o $OUT/TestAhiUnit $OUT/obj/tu_main.o -lamiga
$CC $CFLAGS $INC -I$SRC/Program -c $SRC/../../tools/wavplay.c -o $OUT/obj/wp_main.o
$CC -m68020 -o $OUT/WavPlay $OUT/obj/wp_main.o $OUT/obj/ag_ahiaudio.o $OUT/obj/port_arnecanali.o $OUT/obj/port_ammx_uso.o $OUT/obj/a_ammx080.o $OUT/obj/port_trace.o $OUT/obj/port_dopustrace.o $OUT/obj/port_vloc.o -lamiga
$CC $CFLAGS $INC -I$SRC/Program -c $SRC/../../tools/wavinfo.c -o $OUT/obj/wi_main.o
$CC -m68020 -o $OUT/WavInfo $OUT/obj/wi_main.o -lamiga

echo "== ChunkBench (piani -> RGB565: tempi e verifica) e PiPTest"
$CC $CFLAGS $INC -I$SRC -I$SRC/Program -c $SRC/../../tools/chunkbench.c -o $OUT/obj/cb_main.o
$CC -m68020 -o $OUT/ChunkBench $OUT/obj/cb_main.o $OUT/obj/port_chunky.o -lamiga

$CC $CFLAGS $INC -I$SRC -I$SRC/Program -c $SRC/../../tools/piptest.c -o $OUT/obj/pt_main.o
$CC -m68020 -o $OUT/PiPTest $OUT/obj/pt_main.o $OUT/obj/port_pip.o -lamiga

echo "== Strumenti presi da DOpus 4.20: Split, Combine, Checksum, Hilite (PORT 1.1.1)"
mkdir -p $OUT/strumenti
for t in Split/split Combine/combine Checksum/checksum Hilite/hilite; do
  n=$(basename $t)
  N=$(echo ${n:0:1} | tr a-z A-Z)${n:1}
  $CC -m68020 -O2 -noixemul -Wno-pointer-sign -o $OUT/strumenti/$N $SRC/Strumenti/$t.c -lamiga
done
