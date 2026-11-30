#!/usr/bin/env bash
# package.sh - makes a release package (used by the GitHub Actions workflow)
#
#   tools/package.sh <windows|linux> <program> <recompiler> <emu2 source tree, built> <output .zip|.tar.gz>
#
# The package holds the program, the docs, the static recompiler with its SDK and scripts,
# and the tools that build data/ from the source repositories (with a static emu2 and its
# complete source, GPL-2). Never any game data.
set -e
ROOT=$(dirname "$(dirname "$(realpath "$0")")")
OS=$1; APP=$(realpath "$2"); RC=$(realpath "$3"); EMU2=$(realpath "$4"); OUT=$(realpath -m "$5")
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
P=$T/NBAJamRecomp
D=$ROOT/dist/NBAJamRecomp
mkdir -p "$P/roms" "$P/saves" "$P/recomp" "$P/tools/recomp/sdk" "$P/tools/gspasm" "$P/tools/emu2"
cp "$D/LEEME.txt" "$D/README.txt" "$P/"
cp "$D/roms/LEEME_README.txt" "$P/roms/"
cp "$D/recomp/LEEME_README.txt" "$P/recomp/"
# static recompilation (from the user's ROMs)
cp "$ROOT/src/recomp/rc_abi.h" "$ROOT/src/recomp/rc_module.h" "$ROOT/src/mame/cpu/tms34010/34010macros.h" "$P/tools/recomp/sdk/"
if [ "$OS" = windows ]; then
  cp "$APP" "$P/NBAJamRecomp.exe"
  cp "$RC" "$P/tools/recomp/nbarecomp.exe"
  cp "$D/build_recomp.ps1" "$D/RECOMPILAR_RECOMPILE.bat" "$P/"
else
  cp "$APP" "$P/NBAJamRecomp"
  cp "$RC" "$P/tools/recomp/nbarecomp"
  cp "$D/build_recomp.sh" "$D/Recompilar - Recompile.desktop" "$P/"
  chmod 755 "$P/NBAJamRecomp" "$P/tools/recomp/nbarecomp" "$P/build_recomp.sh"
fi
# building data/ from the source code (Linux / SteamOS / WSL)
cp "$ROOT"/tools/{build_data.sh,build_roms.sh,lod_palbpp.py,fix_narrow.py,fix_pwrd.py,imgfile.py,irw2gfx.py,irw2gfx_wolf.py,emu2-ems.patch} "$P/tools/"
cp "$ROOT/tools/gspasm/gspasm.py" "$P/tools/gspasm/"
# WWF WrestleMania from historicalsource/wwf-wrestlemania (uses the bundled emu2)
mkdir -p "$P/tools/wwf"
cp "$ROOT"/tools/wwf/{build_wwf.sh,make_seq.py,widescreen.py,split_roms.py,verify_roms.py} "$P/tools/wwf/"
chmod 755 "$P/tools/wwf/build_wwf.sh"
cp "$ROOT/tools/emu2/README.txt" "$ROOT/tools/emu2/LICENSE" "$P/tools/emu2/"
cp "$EMU2/emu2" "$P/tools/emu2/emu2"
E2=$(basename "$EMU2")
tar -C "$(dirname "$EMU2")" --exclude=.git --exclude="$E2/obj" --exclude="$E2/emu2" -czf "$P/tools/emu2/emu2-src.tar.gz" "$E2"
chmod 755 "$P"/tools/*.sh "$P/tools/emu2/emu2"
rm -f "$OUT"
case "$OUT" in
  *.zip) ( cd "$T" && zip -q -r "$OUT" NBAJamRecomp ) ;;
  *) tar -C "$T" -czf "$OUT" NBAJamRecomp ;;
esac
echo "$OUT"
