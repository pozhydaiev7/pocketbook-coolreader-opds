#!/bin/bash
# PC bench of the page documents: cr3gui/src/pb_pagedoc.cpp with the libraries built for the PC
# (build_mupdf.sh host, build_djvu.sh host). Run inside WSL:  build_pagebench.sh
set -u
HERE=$(dirname "$(readlink -f "$0")")
CLONE=$(cd "$HERE/../.." && pwd)
MU=$HOME/PBDEV/pdfdjvu/mupdf-1.28.6-source
DJ=$HOME/PBDEV/pdfdjvu/djvulibre-3.5.29
OUT=$HOME/PBDEV/pdfdjvu/bin
mkdir -p "$OUT"
# the sources are copied with LF line ends: the clone has CRLF
T=/tmp/pagebench-src; rm -rf "$T"; mkdir -p "$T"
for f in "$CLONE/cr3gui/src/pb_pagedoc.cpp" "$CLONE/cr3gui/src/pb_pagedoc.h" "$CLONE/cr3gui/src/pb_color.cpp" \
        "$CLONE/cr3gui/src/pb_color.h" "$CLONE/cr3gui/src/pb_photos.h" "$CLONE/cr3gui/src/pb_mupdflocks.h" "$HERE/pagebench.cpp"; do
    tr -d '\r' < "$f" > "$T/$(basename "$f")"
done
# (the messages to a file, the old tool removed first: see build_pdf2book.sh)
rm -f "$OUT/pagebench"
g++ -std=gnu++11 -O2 -Wall -I"$T" -I"$MU/include" -I"$DJ" "$T/pagebench.cpp" "$T/pb_pagedoc.cpp" "$T/pb_color.cpp" \
    -L"$MU/build/host" -lmupdf -lmupdf-third "$HOME/PBDEV/pdfdjvu/jpeg-host/libjpeg.a" "$DJ/build-host/libdjvu/.libs/libdjvulibre.a" \
    -lpthread -lm -o "$OUT/pagebench" > "$T/build.log" 2>&1
head -40 "$T/build.log"
ls -la "$OUT/pagebench"
