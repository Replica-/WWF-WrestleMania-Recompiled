#!/usr/bin/env bash
# =============================================================================
#  tools/wwf/build_wwf.sh - build WWF WrestleMania rev 1.30 from Midway's source code
#
#  Usage (Linux, SteamOS or WSL):
#      tools/wwf/build_wwf.sh <wwf source> [output dir] [--widescreen] [--data <app>/data]
#
#    <wwf source>   https://github.com/historicalsource/wwf-wrestlemania, as a checkout
#                   or as the ZIP from "Code -> Download ZIP"
#    [output dir]   default: build/wwf (build/wwf-wide with --widescreen)
#    --widescreen   the widescreen variant (tools/wwf/widescreen.py): the game draws a 640 x 302
#                   screen into a bigger video RAM that the app emulates; 95 program bytes change
#    --data DIR     also write DIR/wwfmania/ (DIR/wwfmaniaw/ with --widescreen) with
#                   program.bin + gfx.bin, which the app uses when the ROMs are not in roms/
#
#  Needs bash, python3 and, the first time, git + gcc + make + curl: it builds emu2 (with
#  tools/emu2-ems.patch; a release package's tools/emu2/emu2 is used if present) and fetches
#  Midway's LOAD2.EXE from historicalsource/nba-hangtime, cached in tools/wwf/cache/.
#
#  Output: <out>/roms/ - the 18 program and image ROMs with MAME wwfmania names. The normal
#  build is byte-identical to the MAME set (check: tools/wwf/verify_roms.py wwfmania.zip
#  <out>/roms). The music and speech ROMs (wwf_music-spch_l1.u2-u5) are not in the source.
#
#  How (details in README.md, "WWF WrestleMania"): LOAD2 packs the art (IMG/*.LOD, LD.BAT
#  order); make_seq.py recreates the animation tables of Midway's lost WWFLD tool; gspasm
#  --wwf assembles and links WRESTLE.CMD; irw2gfx_wolf.py --fill ff lays out the graphics.
# =============================================================================
set -euo pipefail
TOOLS=$(cd "$(dirname "$0")/.." && pwd)
WWF=$TOOLS/wwf
ROOT=$(dirname "$TOOLS")
SRCIN=""; OUT=""; WIDE=0; DATA=""
while [ $# -gt 0 ]; do
  case "$1" in
    --widescreen) WIDE=1 ;;
    --data) DATA=$(realpath -m "$2"); shift ;;
    *) if [ -z "$SRCIN" ]; then SRCIN=$1; elif [ -z "$OUT" ]; then OUT=$1; else echo "unexpected: $1"; exit 1; fi ;;
  esac
  shift
done
[ -n "$SRCIN" ] || { sed -n '4,13p' "$0"; exit 1; }
[ -n "$OUT" ] || { [ $WIDE = 1 ] && OUT=$ROOT/build/wwf-wide || OUT=$ROOT/build/wwf; }
OUT=$(realpath -m "$OUT")
WORK=$OUT/work; CACHE=$WWF/cache
rm -rf "$WORK"; mkdir -p "$WORK" "$CACHE"

# --- the source: a folder (checkout) or the repository ZIP ----------------------
if [ -d "$SRCIN" ]; then
  SRC0=$(realpath "$SRCIN")
else
  echo "== unpacking $SRCIN"
  python3 - "$SRCIN" "$WORK/zip" <<'EOF'
import sys, zipfile
z = zipfile.ZipFile(sys.argv[1]); z.extractall(sys.argv[2])
EOF
  # the top folder's WRESTLE.CMD (the repository also has an older one in BACKUP/)
  SRC0=$(dirname "$(find "$WORK/zip" -mindepth 2 -maxdepth 2 -name WRESTLE.CMD | head -1)")
fi
[ -f "$SRC0/WRESTLE.CMD" ] && [ -d "$SRC0/IMG" ] || { echo "not the wwf-wrestlemania source: $SRCIN"; exit 1; }

# --- tools ------------------------------------------------------------------------
EMU2=${EMU2:-}
[ -n "$EMU2" ] || { [ -x "$TOOLS/emu2/emu2" ] && EMU2=$TOOLS/emu2/emu2; } || true
if [ -z "$EMU2" ]; then
  EMU2=$CACHE/emu2
  if [ ! -x "$EMU2" ]; then
    echo "== building emu2"
    T=$(mktemp -d)
    git clone -q https://github.com/dmsc/emu2 "$T/emu2"
    ( cd "$T/emu2" && git checkout -q 9d8698d && git apply "$TOOLS/emu2-ems.patch" && make -s -j"$(nproc)" )
    cp "$T/emu2/emu2" "$EMU2"; rm -rf "$T"
  fi
fi
LOAD2=$CACHE/LOAD2.EXE
if [ ! -f "$LOAD2" ]; then
  echo "== fetching LOAD2.EXE (historicalsource/nba-hangtime)"
  curl -fsSL -o "$LOAD2" https://raw.githubusercontent.com/historicalsource/nba-hangtime/main/NEWLOAD2/LOAD2.EXE
fi

# --- 1. art: LOAD2 over the .LOD files, in LD.BAT "build everything" order ----------
echo "== LOAD2 (image tables + raw art)"
IMGW=$WORK/img
mkdir -p "$IMGW/OUT"
cp "$SRC0"/IMG/* "$IMGW"/ 2>/dev/null || true
rm -f "$IMGW"/*.IRW "$IMGW"/*.irw          # stale dumps in the repository: regenerate them all
cp "$LOAD2" "$IMGW/LOAD2.EXE"
for l in MAIN BAM BRET DOINK LEX RAZOR SHAWN TAKER YOKO MISC; do
  A="/A"; [ "$l" = "MAIN" ] && A=""
  ( cd "$IMGW" && EMU2_DRIVE_C="$IMGW" EMU2_DEFAULT_DRIVE=C timeout 900 \
      "$EMU2" LOAD2.EXE "$l" /DC /FC '/T=C:\OUT' /E /X $A < /dev/null > "log_$l.txt" 2>&1 ) \
    || { echo "LOAD2 $l failed, see $IMGW/log_$l.txt"; exit 1; }
  echo "   $l ok"
done

# --- 2. assembly tree: sources + generated tables + rebuilt .SEQ files ----------------
echo "== assembly tree"
SRC=$WORK/src; mkdir -p "$SRC"
( cd "$SRC0" && cp *.ASM *.H *.EQU *.HDR WRESTLE.CMD "$SRC"/ )
for f in "$IMGW"/OUT/*; do cp "$f" "$SRC/$(basename "$f" | tr a-z A-Z)"; done
# Release fixup: the art was edited after rev 1.30 shipped. The (cut) Doink ball image
# BALLD05A in IMG/DNKBALL.IMG has anchor Y 68 there but 33 in the released ROM.
# RELEASE_FIXUPS=0 keeps the art as published.
if [ "${RELEASE_FIXUPS:-1}" = "1" ]; then
  python3 - "$SRC/MISCIMG.TBL" <<'EOF'
import sys
p = sys.argv[1]; t = open(p, encoding='latin-1').read().replace('\r\n', '\n')
old, new = 'BALLD05A:\n\t.word   76,66,38,68\n', 'BALLD05A:\n\t.word   76,66,38,33\n'
assert t.count(old) == 1, 'BALLD05A header not found as expected'
open(p, 'w', encoding='latin-1', newline='\r\n').write(t.replace(old, new))
print('   release fixup: BALLD05A anchor Y 68 -> 33')
EOF
fi
for p in BAM:BAMIMG:BAM BRET:BRETIMG:BRET DOINK:DOINKIMG:DOINK LEX:LEXIMG:LEX \
         RAZOR:RAZORIMG:RAZOR SHAWN:SHAWNIMG:SHAWN TAKER:TAKERIMG:TAKER YOKO:YOKOIMG:YOKO; do
  IFS=: read -r seq hdr lod <<< "$p"
  python3 "$WWF/make_seq.py" "$SRC0/$hdr.H" "$SRC0/IMG/$lod.LOD" "$SRC/$seq.SEQ" | sed 's|^.*/||; s/^/   /'
done
[ $WIDE = 1 ] && python3 "$WWF/widescreen.py" "$SRC"

# --- 3. assemble + link ---------------------------------------------------------------
echo "== gspasm --wwf (assemble + link WRESTLE.CMD)"
( cd "$SRC" && python3 "$TOOLS/gspasm/gspasm.py" . WRESTLE.CMD "$OUT/wwf" --wwf )

# --- 4. graphics ---------------------------------------------------------------------
echo "== graphics"
IRWS=()
for n in main misc bam bret doink lex razor shawn taker yoko; do
  f=$(ls "$IMGW" | grep -i "^$n\.irw$" | head -1)
  [ -n "$f" ] || { echo "missing $n.irw"; exit 1; }
  IRWS+=("$IMGW/$f")
done
python3 "$TOOLS/irw2gfx_wolf.py" --fill ff "$OUT/wwf_gfx.bin" "${IRWS[@]}"
head -c 16777216 "$OUT/wwf_gfx.bin" > "$OUT/wwf_gfx.tmp" && mv "$OUT/wwf_gfx.tmp" "$OUT/wwf_gfx.bin"

# --- 5. ROM files, and data/ for the app -----------------------------------------------
python3 "$WWF/split_roms.py" "$OUT/wwf.lo" "$OUT/wwf.hi" "$OUT/wwf_gfx.bin" "$OUT/roms" | sed 's/^/   /'
python3 - "$OUT" <<'EOF'
import sys, re
o = sys.argv[1]
a = open(o + '/wwf.lo', 'rb').read(); b = open(o + '/wwf.hi', 'rb').read()
d = bytearray(len(a) * 2); d[0::2] = a; d[1::2] = b
open(o + '/program.bin', 'wb').write(d)
m = re.search(rb'WRESTLEMANIA REV [ -~]+', bytes(d))
print('   version:', m.group().decode() if m else '?')
EOF
if [ -n "$DATA" ]; then
  ID=wwfmania; [ $WIDE = 1 ] && ID=wwfmaniaw
  mkdir -p "$DATA/$ID"
  cp "$OUT/program.bin" "$DATA/$ID/program.bin"; cp "$OUT/wwf_gfx.bin" "$DATA/$ID/gfx.bin"
  echo "   -> $DATA/$ID/ (the app still needs wwf_music-spch_l1.u2-u5 in roms/ for music and speech)"
fi
echo "Done: $OUT/roms"
