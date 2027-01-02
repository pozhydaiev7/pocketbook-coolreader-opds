#!/bin/bash
# PC tool of the translator "a PDF with text as a book": cr3gui/src/pb_pdftext.cpp with the MuPDF
# built for the PC (build_mupdf.sh host). Run inside WSL:  build_pdf2book.sh
set -u
HERE=$(dirname "$(readlink -f "$0")")
CLONE=$(cd "$HERE/../.." && pwd)
MU=$HOME/PBDEV/pdfdjvu/mupdf-1.28.6-source
OUT=$HOME/PBDEV/pdfdjvu/bin
mkdir -p "$OUT"
# the sources are copied with LF line ends: the clone may have CRLF
T=$HOME/PBDEV/pdfdjvu/pdf2book-src; rm -rf "$T"; mkdir -p "$T"
for f in "$CLONE/cr3gui/src/pb_pdftext.cpp" "$CLONE/cr3gui/src/pb_pdftext.h" "$CLONE/cr3gui/src/pb_jpegpack.h" "$CLONE/cr3gui/src/pb_mupdflocks.h" "$CLONE/cr3gui/src/pb_color.cpp" \
        "$CLONE/cr3gui/src/pb_color.h" "$HERE/pdf2book.cpp"; do
    tr -d '\r' < "$f" > "$T/$(basename "$f")"
done
# The messages go to a file and the old tool is removed first. Piped into "head", the compiler
# was killed when its warnings took more than the 40 lines shown, before it linked: the old tool
# stayed, and the books that were compared after it were those of the old code (2026-11-21).
rm -f "$OUT/pdf2book"
J=$HOME/PBDEV/pdfdjvu/jpeg-host; JS=$HOME/PBDEV/sources/cr3-line-master/thirdparty/libjpeg      # (build_jpeg_host.sh)
g++ -std=gnu++98 -O2 -Wall -Wextra -I"$T" -I"$J" -I"$JS" -I"$JS/src" -I"$MU/include" "$T/pdf2book.cpp" "$T/pb_pdftext.cpp" "$T/pb_color.cpp" \
    -L"$MU/build/host" -lmupdf -lmupdf-third "$J/libjpeg.a" -lpthread -lm -o "$OUT/pdf2book" > "$T/build.log" 2>&1
head -40 "$T/build.log"
ls -la "$OUT/pdf2book"
