#!/bin/bash
# build_dt460.sh [LANG ...] [--rate 11|10] [--timing 40|30]
#   Builds dectalk.dll (32-bit Windows) from this tree: this version's API/NT/KERNEL wrapper, ROM tables and
#   transition rules, on the DECtalk 4.60 engine (4.60 text parser, 4.0 intonation, user-guide voices,
#   Digital phoneme entry, A440 singing with smooth glides, classic Klatt vocal tract, smooth head size,
#   speaking rate 20 to 960). No licence check.
#   LANG = us uk sp la gr (default: all). Output: out_dt460/<lang>/<rate> kHz/dectalk.dll (+ dictionary).
# Needs Linux x86_64 (or WSL/Docker), curl or wget, tar with xz, sha256sum, perl. Downloads llvm-mingw 20241119
# once into ./toolchain unless CC is set to an i686-w64-mingw32-clang.
set -e -o pipefail
cd "$(dirname "$0")"; HERE=$(pwd)
LANGS=""; RATE=11; TIMING=40
while [ $# -gt 0 ]; do case $1 in --rate) RATE=$2; shift;; --timing) TIMING=$2; shift;; us|uk|sp|la|gr) LANGS="$LANGS $1";; all) ;; *) echo "unknown argument $1"; exit 1;; esac; shift; done
[ -z "$LANGS" ] && LANGS="us uk sp la gr"
PKG=llvm-mingw-20241119-msvcrt-ubuntu-20.04-x86_64
SUM=2f95b908ea8a34710b1432b2d948c188018805348c0cc03904d535ee1b6e768a
if [ -z "$CC" ]; then
  [ "$(uname -s)-$(uname -m)" = Linux-x86_64 ] || { echo "Set CC to llvm-mingw's i686-w64-mingw32-clang, or build on Linux x86_64 / WSL / Docker."; exit 1; }
  if [ ! -x toolchain/$PKG/bin/i686-w64-mingw32-clang ]; then
    mkdir -p toolchain; URL=https://github.com/mstorsjo/llvm-mingw/releases/download/20241119/$PKG.tar.xz
    echo "Downloading $URL"
    if command -v curl >/dev/null; then curl -fL --retry 3 -o toolchain/$PKG.tar.xz "$URL"; else wget -O toolchain/$PKG.tar.xz "$URL"; fi
    echo "$SUM  toolchain/$PKG.tar.xz" | sha256sum -c - || { echo "toolchain checksum mismatch"; exit 1; }
    (cd toolchain && tar xJf $PKG.tar.xz && rm -f $PKG.tar.xz)
  fi
  CC=$HERE/toolchain/$PKG/bin/i686-w64-mingw32-clang
fi
# work on a lower-case copy (the tree comes from Windows and includes headers in any letter case)
W=$(mktemp -d); trap 'rm -rf $W' EXIT
for d in API NT KERNEL CMD LTS PH VTM INCLUDE PROTOS; do s=$(ls -d */ | tr -d / | grep -ix $d); mkdir -p $W/src/$(echo $d | tr A-Z a-z); cp -r $s/. $W/src/$(echo $d | tr A-Z a-z)/; done
cp ../../dectalkf.h $W/src/dectalkf.h; grep -v '^;' dectalk_dt460.def > $W/src/dectalk.def
( cd $W/src; find . -depth -mindepth 1 | while read p; do b=$(basename "$p"); l=$(echo "$b" | tr A-Z a-z); if [ "$b" != "$l" ]; then mv "$p" "$(dirname "$p")/$l"; fi; done
  find . -type f \( -name '*.c' -o -name '*.h' -o -name '*.tab' \) -print0 | xargs -0 perl -pi -e 's{^(\s*#\s*include\s*")([^"]+)(")}{$1.lc($2).$3}e; s{\\}{/}g if /^\s*#\s*include/;' )
CFLAGS="-ffile-prefix-map=$W/src=. -x c -O2 -w -fcommon -fgnu89-inline -fno-strict-aliasing -fwrapv -D__USE_MINGW_ANSI_STDIO=0 -D_int64=__int64 -Wno-error=int-conversion -Wno-error=implicit-function-declaration -Wno-error=incompatible-pointer-types -Wno-error=incompatible-function-pointer-types -Wno-error=implicit-int -Wno-error=return-type"
INC="-I. -Iapi -Icmd -Ilts -Iph -Ivtm -Ikernel -Int -Iinclude -Iprotos"
COMMON="-DNDEBUG -DWIN32 -D_WINDOWS -Di386 -DBLD_DECTALK_DLL -DSTATIC_BUILD -DDT499 -DWRAP46 -DDTUSB_LIBGAIN -DHSFIX_WIDE -DSING_STYLE=12 -DGLIDEFIX -DA440CAL=cal_gfix_hc2_$RATE"
[ $RATE = 10 ] && COMMON="$COMMON -DRATE10K"
[ $TIMING = 30 ] && COMMON="$COMMON -DTIM30"
for L in $LANGS; do
  case $L in us) LD="-DACNA -DENGLISH -DENGLISH_US -DUSNORM"; DIC=dtalk_us.dic;; uk) LD="-DENGLISH -DENGLISH_UK"; DIC=dtalk_uk.dic;;
    sp) LD="-DSPANISH -DSPANISH_SP -DLANG_US_VTM"; DIC=dtalk_sp.dic;; la) LD="-DSPANISH -DSPANISH_LA -DLANG_US_VTM"; DIC=dtalk_la.dic;;
    gr) LD="-DGERMAN -DLANG_US_VTM"; DIC=dtalk_gr.dic;; esac
  O=$W/obj_$L; mkdir -p $O; n=0
  grep -v '^#' sources_dt460.txt | while read f; do [ -z "$f" ] && continue; lf=$(echo $f | tr A-Z a-z)
    (cd $W/src && $CC -c $CFLAGS $COMMON $LD $INC $lf -o $O/$(echo $lf | tr '/.' '__').o) || { echo "compile error in $f"; exit 1; }; done
  OUT="out_dt460/$L/$RATE kHz"; mkdir -p "$OUT"
  $CC -shared -o "$OUT/dectalk.dll" $(ls $O/*.o | LC_ALL=C sort) $W/src/dectalk.def -lwinmm -lole32 -luser32 -lgdi32 -ladvapi32 -Wl,--enable-stdcall-fixup -Wl,--no-insert-timestamp
  cp ../../dic_dt460/$DIC "$OUT/$DIC"
  echo "built $OUT/dectalk.dll $(sha256sum "$OUT/dectalk.dll" | cut -c1-16)"
done
