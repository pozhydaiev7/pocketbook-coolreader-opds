#!/bin/bash
# The engineering build: the program of the last build_package.sh with the recorder of probe.cpp between it and the
# firmware library. The object files of the program are not touched, only the last step, the linking, is made once more.
#   build.sh [line]       -> <CR3_OUT>/cr3-v<version>-engineer.zip, the package with this program in place of the usual one
# For the owner's reader alone, never published. How the records are taken and read: dev/README.md, "The recorder".
set -eu
LINE=${1:-master}
HERE=$(dirname "$(readlink -f "$0")")
PBDEV=${PBDEV:-$HOME/PBDEV}
TREE=$PBDEV/sources/cr3-line-$LINE
OUT=${CR3_OUT:-/mnt/c/Temp/cr3-opds-build/beta}
BIN=$PBDEV/SDK_481/bin/arm-obreey-linux-gnueabi
W=$PBDEV/probe; mkdir -p "$W"
VER=$(grep CR_PB_VERSION "$TREE/cr3gui/src/cr3pocketbook.h" | awk '{print $3}' | tr -d '"')
H=$(find "$PBDEV/SDK_481/arm-obreey-linux-gnueabi" -name inkview.h | head -1)
# every function of the header, for the list of those this firmware does not have
grep -oE '^[a-zA-Z_][a-zA-Z_0-9 \*]*[ \*][a-zA-Z_0-9]+ *\(' "$H" | grep -v typedef | sed -E 's/ *\($//; s/.*[ \*]//' | sort -u | sed 's/.*/"&",/' > "$W/names.h"
tr -d '\r' < "$HERE/probe.cpp" > "$W/probe.cpp"
"$BIN-g++" -std=gnu++11 -O2 -Wall -I"$W" -c "$W/probe.cpp" -o "$W/probe.o"
WRAP=$("$BIN-nm" "$W/probe.o" | awk '$2 == "T" && $3 ~ /^__wrap_/ { sub("__wrap_", "", $3); printf " -Wl,--wrap=%s", $3 }')
cd "$TREE/pbpro5/cr3gui"
LINK=$(sed "s|-o cr3-pb.app|$W/probe.o $WRAP -o $W/cr3-pb.full|" CMakeFiles/cr3-pb.app.dir/link.txt)
eval "$LINK"
"$BIN-strip" -o "$W/cr3-pb.app" "$W/cr3-pb.full"
echo "wrapped: $(echo "$WRAP" | wc -w) functions; names of the header: $(wc -l < "$W/names.h"); $(ls -la "$W/cr3-pb.app" | awk '{print $5}') bytes"
# what the program asks of the libraries of the reader must be what the usual one asks: a name more may not be there
need() { "$BIN-nm" -D --undefined-only "$1" | awk '{print $2}' | sort -u; }
need cr3-pb.app > "$W/usual.txt"; need "$W/cr3-pb.app" > "$W/now.txt"
MORE=$(comm -13 "$W/usual.txt" "$W/now.txt" | tr '\n' ' '); [ -z "$MORE" ] || { echo "asks for more than the usual program: $MORE"; exit 1; }
P=$OUT/cr3-v$VER-pro5.zip
[ -f "$P" ] || { echo "no usual package $P"; exit 1; }
E=$OUT/cr3-v$VER-engineer.zip
mkdir -p "$W/z/system/share/cr3/bin"; cp "$W/cr3-pb.app" "$W/z/system/share/cr3/bin/"; cp "$P" "$E"
(cd "$W/z" && zip -q "$E" system/share/cr3/bin/cr3-pb.app)
ls -la "$E"
# for the emulator: APP=~/PBDEV/probe/app/cr3-pb.app UI_PROBE=1 run.sh ...
mkdir -p "$W/app"; cp "$W/cr3-pb.app" "$TREE"/pbpro5/cr3gui/*.cr3skin "$W/app/"
