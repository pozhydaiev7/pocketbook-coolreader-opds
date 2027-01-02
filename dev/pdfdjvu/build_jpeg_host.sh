#!/bin/bash
# libjpeg-turbo of the program (thirdparty/libjpeg of the unpacked sources) built for the PC: ~/PBDEV/pdfdjvu/jpeg-host/libjpeg.a and its
# headers. The translators pack pictures by it (pb_jpegpack.h), and with the slow library inside MuPDF their times say nothing of the reader.
S=$HOME/PBDEV/sources/cr3-line-master/thirdparty/libjpeg; O=$HOME/PBDEV/pdfdjvu/jpeg-host
[ -s "$O/libjpeg.a" ] && exit 0
[ -d "$S" ] || { echo "no sources of libjpeg-turbo: build the package once (dev/build)"; exit 1; }
mkdir -p "$O" && cd "$O" && cmake -DENABLE_SHARED=0 -DWITH_TURBOJPEG=0 -DCMAKE_BUILD_TYPE=Release "$S" > build.log 2>&1 && make -j8 jpeg-static >> build.log 2>&1
ls -la "$O/libjpeg.a"
