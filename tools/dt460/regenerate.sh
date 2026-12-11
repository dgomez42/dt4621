#!/bin/bash
# regenerate.sh : rebuilds the translated 4.62.1 tables and transition code in dapi/src/PH from the original Fonix
# 4.62.1 sources (git tag fonix-4.62.1-original), so the conversion can be checked or redone.
#   PH/p_xx_rom.c   <- original PH/p_xx_rom.c (first N phonemes of each row, 4.60 layout)   [mkrom_src.py]
#   PH/ph_setar_xx.c <- original PH/ph_setar.c + ph_sttr1/2.c + p_xx_st1.c, preprocessed per language  [mkport4621L.py]
# Needs: git, python3, a host C compiler (cc), and the llvm-mingw clang that build_dt460.sh downloads (for -E).
set -e; cd "$(dirname "$0")"; T=$(pwd); R=$(git rev-parse --show-toplevel)
CC_W=${CC:-$R/dapi/src/toolchain/llvm-mingw-20241119-msvcrt-ubuntu-20.04-x86_64/bin/i686-w64-mingw32-clang}
W=$(mktemp -d); trap 'rm -rf $W' EXIT
git -C $R archive fonix-4.62.1-original dapi/src dectalkf.h | tar x -C $W
cd $W/dapi/src; find . -depth -mindepth 1 | while read p; do b=$(basename "$p"); l=$(echo "$b" | tr A-Z a-z); if [ "$b" != "$l" ]; then mv "$p" "$(dirname "$p")/$l"; fi; done
find . -type f \( -name '*.c' -o -name '*.h' \) -print0 | xargs -0 perl -pi -e 's{^(\s*#\s*include\s*")([^"]+)(")}{$1.lc($2).$3}e; s{\\}{/}g if /^\s*#\s*include/;'
cd ph
for L in "us:-DENGLISH_US -DENGLISH -DACNA" "uk:-DENGLISH_UK -DENGLISH" "sp:-DSPANISH -DSPANISH_SP" "la:-DSPANISH -DSPANISH_LA" "gr:-DGERMAN"; do l=${L%%:*}
  $CC_W -E -P -x c -DNDEBUG -DWIN32 -D_WINDOWS -Di386 -DBLD_DECTALK_DLL ${L#*:} -I. -I../include -I../api -I../cmd -I../lts -I../kernel -I../nt -I../vtm -I../protos -I$W ph_setar.c > $W/S_$l.c
  python3 $T/mkport4621L.py $l $W/S_$l.c $R/dapi/src/PH/ph_setar_$l.c
  cc -o $W/dump_$l -I. -I$T -DHDR="\"p_${l}_rom.c\"" -DLP=$l $T/dumprom.c && $W/dump_$l > $W/rom_$l.txt
  NM=$(case $l in us) echo "US English";; uk) echo "UK English";; sp) echo "Castilian Spanish";; la) echo "Latin American Spanish";; gr) echo "German";; esac)
  python3 $T/mkrom_src.py $W/rom_$l.txt $T/rom460_$l.txt $R/dapi/src/PH/p_${l}_rom.c "DECtalk 4.62.1 $NM ROM tables (PH/p_${l}_rom.c of the original tree, kept in PH/original_4.62.1)" $( [ $l = us ] && echo dx )
done
echo "regenerated; git diff dapi/src/PH shows any difference from the committed files"
