#!/bin/bash
# The checks of the file manager on a PC (WSL): run.sh [ops|history|net|draw]...   (all without a name)
# They need the bench engine of dev/bench: TREE names its tree (bench2.sh sync ng <tree>, build ng <tree>).
HERE=$(cd "$(dirname "$0")" && pwd); R=$(cd "$HERE/../../.." && pwd); S=$R/cr3gui/src
BENCH=~/PBDEV/bench; TREE=${TREE:-feat}; B=$BENCH/build-ng-$TREE; W=$BENCH/filemgr; mkdir -p "$W"
flags() { sed -n "s/^$1 = //p" "$B/CMakeFiles/cr3bench.dir/flags.make"; }
engine() { ( cd "$B" && sed 's/.*-o cr3bench *//' CMakeFiles/cr3bench.dir/link.txt | tr ' ' '\n' | sed "s#^\([a-z].*\.a\)#$B/\1#" | tr '\n' ' ' ); }
CXX="g++ -std=gnu++11 -w -g -O1 -fno-delete-null-pointer-checks -fno-strict-aliasing -fwrapv"
check_ops() {
    rm -rf "$W/ops"; mkdir -p "$W/ops"
    g++ -std=c++11 -w -g -fsanitize=address,undefined -I"$S" "$HERE/fileops_test.cpp" "$S/pb_fileops.cpp" "$S/pb_fileutil.cpp" -o "$W/ops_test" &&
        "$W/ops_test" "$W/ops"
}
# books in archives, as they are mostly read: one book, an EPUB in a ZIP, several books
zips() {
    mkdir -p "$1"; python3 -I - "$1" "$BENCH/books" <<'PY'
import sys, zipfile
out, books = sys.argv[1:3]
def make(name, files):
    with zipfile.ZipFile(out + '/' + name, 'w', zipfile.ZIP_DEFLATED) as z:
        for inner, f in files: z.write(books + '/' + f, inner)
make('one.fb2.zip', [('lab.fb2', 'lab.fb2')])
make('epub in.zip', [('solovki.epub', 'solovki.epub')])
make('several.zip', [('первая.fb2', 'f-star-id-on-p.fb2'), ('вторая/lab.fb2', 'lab.fb2')])
PY
}
check_history() {
    rm -rf "$W/hist"; mkdir -p "$W/hist"
    $CXX $(flags CXX_DEFINES) $(flags CXX_INCLUDES) "$HERE/history_test.cpp" -o "$W/history_test" $(engine) &&
        zips "$W/zips" &&
        "$W/history_test" "$BENCH/fonts" "$R/cr3gui/data/hyph" "$W/hist" "$BENCH/books/solovki.epub" "$BENCH/books/pg1342.epub" "$BENCH/books/lab.fb2" \
            "$W/zips/one.fb2.zip" "$W/zips/epub in.zip" "$W/zips/several.zip@/вторая/lab.fb2"
}
check_net() {
    rm -rf "$W/net"; mkdir -p "$W/net/server" "$W/net/work" "$W/inc"
    # the headers of curl are not installed here: those of MuPDF's copy; SMB is not checked, its library is left out
    [ -d "$W/inc/curl" ] || cp -r ~/PBDEV/pdfdjvu/mupdf-*-source/thirdparty/curl/include/curl "$W/inc/"
    SMB=$BENCH/src-ng-$TREE/thirdparty/libsmb2
    if [ ! -f "$W/libsmb2.a" ]; then
        ( cd "$W" && mkdir -p smb && cd smb && ls "$SMB"/lib/*.c | grep -v "krb5\|dreamcast\|esp\|ps2\|xbox" | xargs -P 4 -n 6 gcc -c -w -O1 -DHAVE_CONFIG_H \
            -D_FILE_OFFSET_BITS=64 "-D_U_=__attribute__((unused))" -I"$SMB/../libsmb2-config" -I"$SMB/include" -I"$SMB/include/smb2" -I"$SMB/lib"; ar rcs ../libsmb2.a *.o )
    fi
    $CXX $(flags CXX_DEFINES) -I"$S" -I"$W/inc" -I"$SMB/include" $(flags CXX_INCLUDES) "$HERE/net_test.cpp" "$S/pb_netsrc.cpp" "$S/web.cpp" \
        "$S/pb_fileops.cpp" "$S/pb_fileutil.cpp" -o "$W/net_test" "$W/libsmb2.a" $(engine) /usr/lib/x86_64-linux-gnu/libcurl.so.4 -lpthread || return 1
    python3 "$HERE/servers.py" "$W/net/server" 21210 21280 & local pid=$!
    sleep 1
    timeout 60 "$W/net_test" 21210 21280 "$W/net/server" "$W/net/work"; local rc=$?
    kill $pid; return $rc
}
check_draw() {
    $CXX $(flags CXX_DEFINES) -I"$S" $(flags CXX_INCLUDES) "$HERE/draw_test.cpp" -o "$W/draw_test" $(engine) &&
        for v in 0 1 2; do "$W/draw_test" "$BENCH/fonts" "$W/view$v.pgm" $v || return 1; done
}
[ $# -gt 0 ] || set -- ops history net draw
rc=0
for name in "$@"; do ( "check_$name" ) > "$W/$name.log" 2>&1 & done
for job in $(jobs -p); do wait "$job" || rc=1; done
for name in "$@"; do echo "== $name: $(grep -c '^ok' "$W/$name.log") passed"; grep -v '^ok' "$W/$name.log" | cut -c1-250 | tail -${TAIL:-15}; done
exit $rc
