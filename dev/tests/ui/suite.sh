#!/bin/bash
# suite.sh day|night|both [part...]: the scripts of this folder on the program of the last build, 16 at a time
# (AT_ONCE=n; a run works all the time, the clock jumps over its waits: more at once is not faster on 16 cores).
# parts: windows, features, files, formats, screens, keys (a reader without a touch screen); all of them without a
# part. Besides: crawl (every row of the groups of the settings, crawl.py), skins (the windows on every skin, upright and turned, skins.py), exits (a book opened and closed sixty times). A line for every run; the pictures: ~/PBDEV/bench/ui/last-<name>/shots.
# Books: ~/PBDEV/bench/books. For the formats also books of your own there: alice.mobi, alice-kf8.mobi, alice.html
# (gutenberg.org, book 11), mc.pdf (any PDF with a text and pictures); a book that is not there is left out.
D=$(cd "$(dirname "$0")" && pwd); R=$(cd "$D/../../.." && pwd); B=~/PBDEV/bench/books; W=${UI_WORK:-/tmp/ui-suite}; mkdir -p $W
PORT=${UI_PORT:-8766}    # that of the catalog, the next one that of the positions; UI_WORK, UI_PORT: for two suites at a time
mode=${1:-day}; shift
# ONLY=name: the runs whose name begins so. UI_EXTRA='window.status.line=1\n': a setting for every run (the line at the bottom)
parts=${*:-windows features files formats screens keys}
export D B W R UI_SUITE=1
P0=~/PBDEV/sources/cr3-line-master
for d in cr3gui/src crengine/include crengine/src; do diff -rq --strip-trailing-cr "$R/$d" "$P0/$d"; done | sed 's/^/WARNING: newer than the program: /' | head -5
NIGHT='background.color.default=0x000000\nfont.color.default=0xFFFFFF\n'; export NIGHT
library() {
    bash $D/library.sh
    [ -z "$UI_BOOK" ] && return    # the scripts of the manager count the rows of the folder: no other books in it
    for f in alice.mobi alice-kf8.mobi alice.html mc.pdf long.fb2 ${BIG:+big.djvu}; do [ -f $B/$f ] && cp $B/$f Books/; done
    cp $R/dev/pdfdjvu/samples/diag-* Books/
}
# name|script|book|settings|variables of run.sh
one() {
    IFS='|' read -r n script book extra vars <<< "$1"
    extra=$UI_EXTRA${extra//@/|}    # (the sign parts the columns here)
    [ -n "$book" ] && [ -n "${book##diag-*}" ] && [ "$book" != paper.epub ] && [ "${book#Pdf/}" = "$book" ] && [ "${book#kinds/}" = "$book" ] && [ "${book#notes.}" = "$book" ] && [ "$book" != scan.pdf ] && [ ! -f "$B/$book" ] && { echo "$n: no book $book"; return; }
    [ -n "$vars" ] && export $vars
    if [ "$script" = nocontents ]; then     # book.txt for a book without contents: that step is left out
        sed '/^tap 358 50/,/^shot 08chapter/c tap 1300 700\nwait 1200' $D/book.txt | sed 's/^type a$/type DRINK/' | grep -v "07contents 08chapter" > $W/$n.txt; script=$W/$n.txt
    fi
    if [ "$script" = topbook ]; then        # book.txt for a book whose place found is low on the page: the panel of the search is at the top
        sed 's/ 1820$/ 50/' $D/book.txt > $W/$n.txt; script=$W/$n.txt
    fi
    if [ "$script" = scanpages ]; then      # pages.txt for a file that cannot be read as a book: its list has one row less, that step is left out
        sed '/^tap 500 1045/,/^shot 11book2/c tap 195 500\nwait 1200' $D/pages.txt | sed 's/^tap 500 694$/tap 500 751/; s/^tap 500 811$/tap 500 868/' > $W/$n.txt; script=$W/$n.txt
    fi
    [ -f "$script" ] || script=$D/$script.txt
    [ "$script" = $W/$n.txt ] || cp "$script" $W/$n.txt
    [ "${n%-n}" != "$n" ] && export UI_NIGHT=1
    export PREPARE="$(declare -f library); library" LIMIT=${LIMIT:-100} UI_BOOK=${book:+/mnt/ext1/Books/$book}
    SETTINGS="app.skin.file=${SKIN:-pb740fw5}\n$extra" bash $D/run.sh $W/$n.txt > $W/$n.out 2>&1
    L=~/PBDEV/bench/ui/last-$n/ui.log
    echo "$n: $(grep -c '^ *[0-9]* *ok' $L) ok, $(grep '^exit' $L)"; grep "FAIL" $L
    grep "NOTHING after" $L | sed "s/^/$n: /" >> $W/nothing
    # a run that ended well leaves its pictures and logs; the storages (270 MB a run) stay after a failure only
    grep -q "^exit 0" $L && ! grep -q "FAIL" $L && ( cd ~/PBDEV/bench/ui/last-$n/ && rm -rf ext1 ext2 after )
    true
}
export -f library one
{ for part in $parts; do case $part in
windows) for s in tour1 tour2 tour3 tour4 set1 set2 set3 main1 pic1 exit1 battery win1 win2 dict1; do echo "$s|$s|cr3-test-pictures.epub||"; done;;
features)
    echo "dictlist|dictlist|cr3-test-pictures.epub||DICT=1"; echo 'dictlist-all|dictlist|cr3-test-pictures.epub|cr3.pocketbook.dictionary=all:\ncr3.pocketbook.dict.multi=sd:/mnt/ext1/system/dictionaries/long/test.ifo@sd:/mnt/ext1/system/dictionaries/long/test2.ifo\n|DICT=2'; echo 'notes|notes|notes.fb2|crengine.footnotes=0\n|NOTES=1'; echo "notes2|notes2|notes.epub||NOTES=1"
    K='app.tapzone.action.tap.1=PB_SET_BOOKMARK\napp.tapzone.action.tap.3=PB_UNSET_BOOKMARK\n'; G='cr3.pocketbook.files.start=2\ncr3.pocketbook.files.simple=2\ncr3.pocketbook.pages.newfile=0\napp.tapzone.action.tap.1=PB_FILE_MANAGER\n'
    echo "marksign|marksign|lab.fb2|$K|"; echo "marksign-pdf|marksign|mc.pdf|${K}cr3.pocketbook.pages.newfile=0\n|"
    echo "orient|orient|Pdf/book.fb2|${G}cr3.pocketbook.pages.orientation=1\n|PDF2=1"; echo "handturn|handturn|Pdf/book.fb2|${G}cr3.pocketbook.pages.orientation=1\n|PDF2=1 LIMIT=150"
    echo "waitorient|waitorient|Pdf/book.fb2|cr3.pocketbook.files.start=2\ncr3.pocketbook.files.simple=2\napp.tapzone.action.tap.1=PB_FILE_MANAGER\napp.tapzone.action.tap.3=PB_PDF_PAGES\ncr3.pocketbook.pages.orientation=1\n|PDF2=1 BIG=1 LIMIT=220 CRLOG=INFO"; echo "recent|recent|Pdf/book.fb2|${G}app.tapzone.action.tap.long.3=RECENT_BOOKS\n|PDF2=1"
    M='app.tapzone.action.tap.1=PB_SET_BOOKMARK\napp.tapzone.action.tap.3=BOOKMARKS\n'
    echo "marktoggle|marktoggle|lab.fb2|$M|"; echo "marktoggle-pdf|marktoggle|mc.pdf|${M}cr3.pocketbook.pages.newfile=0\n|"
    echo "recentout|recentout|Pdf/book.fb2|${G}app.tapzone.action.tap.long.3=RECENT_BOOKS\n|PDF2=1"; echo 'comment|comment|paper.epub|app.tapzone.action.tap.3=CITES_LIST\n|PAPER=1'
    M='app.tapzone.action.tap.1=SEARCH\napp.tapzone.action.tap.long.4=DICT\napp.tapzone.action.tap.long.8=DICT\n'; echo "panels|panels|lab.fb2|$M|DICT=1"; echo "panels-low|panels|lab.fb2|${M}window.status.line=1\nwindow.status.clock=0\n|DICT=1"
    M='app.tapzone.action.tap.long.5=DICT\napp.tapzone.action.tap.long.7=DICT\napp.tapzone.action.tap.long.8=DICT\napp.tapzone.action.tap.long.9=DICT\n'; echo "dictword|dictword|lab.fb2|$M|DICT=1 CRLOG=TRACE"
    M='app.tapzone.action.tap.1=PB_STATUS_LINE\nwindow.status.line=1\nwindow.status.clock=0\n'; echo "statusline|statusline|lab.fb2|$M|"; echo "statusline-pdf|statusline|mc.pdf|${M}cr3.pocketbook.pages.newfile=0\n|"
    echo "commentpdf|commentpdf|Pdf/book.fb2|${G}app.tapzone.action.tap.3=ALL_CITES\n|PDF2=1"; echo 'smallcovers|smallcovers||cr3.pocketbook.files.start=2\ncr3.pocketbook.files.simple=0\ncr3.pocketbook.files.cover.size=0\n|'
    for k in $(python3 -I $D/mknotes.py --names); do echo "nk-$k|$([ "${k#no-}" = "$k" ] && echo notekind || echo nonote)|kinds/$k.fb2.zip||KINDS=1"; done
    echo "popup|popup||cr3.pocketbook.files.start=2\ncr3.pocketbook.files.simple=2\n|"; echo "popuphome|popuphome|lab.fb2|cr3.pocketbook.files.start=2\ncr3.pocketbook.files.simple=2\ncr3.pocketbook.net.server.0.kind=0\ncr3.pocketbook.net.server.0.name=Test\ncr3.pocketbook.net.server.0.url=127.0.0.1:1\n|"; echo "menufont|menufont|lab.fb2||"; echo "menustyle|menustyle|lab.fb2||"
    echo 'palm|palm|lab.fb2|app.tapzone.action.tap.long.5=DICT\napp.tapzone.action.tap.long.4=DICT\n|DICT=1 CRLOG=INFO'; echo "lies|lies|lab.fb2|cr3.pocketbook.rotate_mode=0\n|CRLOG=INFO UI_LIES=1"
    NC="window.status.clock=0\n"; B="background.image.filename=tx_green_wall.jpg\ncr3.pocketbook.paper.strength=10\n"; echo "paperbg|paperbg|cr3-test-pictures.epub|$NC|TEXTURES=1 CRLOG=INFO"
    echo "paperbig|paperbig|cr3-test-pictures.epub|${NC}cr3.pocketbook.paper.strength=10\n|TEXTURES=big CRLOG=INFO LIMIT=170"; BT="background.image.filename=a photo 12.jpg\\ncr3.pocketbook.paper.strength=10\\n"; echo "paperturn|paperturn|lab.fb2|$NC$BT|TEXTURES=big"; echo "paperside|paperturn|lab.fb2|$NC${BT}cr3.pocketbook.orientation=1\\n|TEXTURES=big UI_KEEP_TURN=1"; echo "paperscreen|paperturn|lab.fb2|$NC${BT/a photo 12/g screen}|TEXTURES=big"; Q="${NC}background.image.filename=cr_test.jpg\ncr3.pocketbook.paper.strength="; echo "paperforce0|paperforce|cr3-test-pictures.epub|${Q}0\n|FORCE=0@0"; echo "paperforce1|paperforce|cr3-test-pictures.epub|${Q}1\n|FORCE=4@20"; echo "paperforce5|paperforce|cr3-test-pictures.epub|${Q}5\n|FORCE=30@90"; echo "paperforce|paperforce|cr3-test-pictures.epub|${Q}10\n|FORCE=60@200"; echo "fontcolor|fontcolor|lab.fb2|window.status.clock=0\n|UI_COLOR=1"; echo "fontgray|fontgray|lab.fb2|window.status.clock=0\nfont.color.default=0x00666666\n|"; echo "papershow4|papershow|cr3-test-pictures.epub|$NC$B|UI_DEPTH=4"; echo "papercolour|papershow|cr3-test-pictures.epub|$NC$B|UI_COLOR=1"; echo "papershow|papershow|cr3-test-pictures.epub|$NC$B|"; echo "papergone|paperplain|lab.fb2|${NC}background.image.filename=gone.jpg\n|"; echo "paperpdf|paperpdf|mc.pdf|$NC${B}cr3.pocketbook.pages.newfile=0\n|CRLOG=INFO"; echo "paper2|paperplain|lab.fb2|$NC$B|UI_DEPTH=2"
    echo "marks|marks|solovki.epub||"; echo 'quote|quote|paper.epub||PAPER=1'; echo 'paper|paper|paper.epub|window.status.pos.page.publisher=1\n|CRLOG=INFO PAPER=1'
    echo "links|links|solovki.epub||"; echo "links-low|links|solovki.epub|window.status.line=1\nwindow.status.clock=0\n|"; echo "returnkinds|returnkinds|lab.fb2|app.tapzone.action.tap.1=GO_LAST\napp.tapzone.action.tap.3=GO_FIRST\napp.tapzone.action.tap.long.1=BOOKMARKS\n|"; echo "returnpages|returnpages|mc.pdf|app.tapzone.action.tap.1=GO_PAGE\ncr3.pocketbook.pages.newfile=0\n|"
    V="BIG=1 CRLOG=INFO LIMIT=220"; echo "bookwait|bookwait|big.djvu||$V"; echo "bookwaitpace|bookwaitpace|big.djvu||$V"; echo "bookfail|bookfail|big.djvu||$V FAILS=dies"; echo "bookfail-word|bookfail|big.djvu||$V FAILS=word"; echo "waitnosrc|waitnosrc|diag-elements.djvu||$V FAILS=nosrc"; echo "waitgone|waitgone|big.djvu||$V FAILS=gone"; echo "waithanded|waithanded|big.djvu||$V FAILS=handed"; echo "waitzipgone|waitzipgone|diag-elements.djvu.zip||$V FAILS=zipgone"; echo "waitzipgone-color|waitzipgone|diag-elements.djvu.zip||$V FAILS=zipgone UI_COLOR=1"
    for s in gone:waitgoneback lost:waitlost; do echo "${s#*:}|${s#*:}|lab.fb2|app.tapzone.action.tap.1=PB_FILE_MANAGER\ncr3.pocketbook.files.start=2\ncr3.pocketbook.files.simple=2\n|$V FAILS=${s%:*}"; done
    echo "waitstandby|waitstandby|diag-elements.djvu|crengine.display.standby=1\n|CRLOG=INFO LIMIT=150 FAILS=slow"; echo "returnfont|returnfont|lab.fb2|app.tapzone.action.tap.1=GO_LAST\napp.tapzone.action.tap.7=ZOOM_OUT\napp.tapzone.action.tap.9=ZOOM_IN\n|"; echo "keypower|keypower|lab.fb2||CRLOG=TRACE" echo "logcut|logcut|lab.fb2||CRLOG=INFO OLDLOG=cut"; echo "loglarge|loglarge|lab.fb2||CRLOG=INFO OLDLOG=large"; echo "bookwaitx|bookwaitx|big.djvu||$V UI_BACKGROUND=1"; echo "bookwaitx-screen|bookwaitx|big.djvu||$V"; echo "bookwaitx-color|bookwaitx|big.djvu||$V UI_COLOR=1 UI_BACKGROUND=1"
    echo "bookwaitback|bookwaitback|lab.fb2|app.tapzone.action.tap.1=PB_FILE_MANAGER\ncr3.pocketbook.files.start=2\ncr3.pocketbook.files.simple=2\n|$V"; echo "bookwaitpages|bookwaitpages|big.djvu|app.tapzone.action.tap.1=PB_PDF_PAGES\ncr3.pocketbook.pages.newfile=0\ncr3.pocketbook.pages.text=0\n|$V"
    echo "quotes|quotes|cr3-test-pictures.epub||QUOTES=1 CRLOG=INFO"; echo "quotes2|quotes2|cr3-test-pictures.epub||QUOTES=1 CRLOG=INFO"
    echo "quotes4|quotes4|diag-elements.pdf||QUOTES=1 CRLOG=INFO"; echo "quotes5|quotes5|cr3-test-pictures.epub||QUOTES=1"
    P='cr3.pocketbook.pages.newfile=0\ncr3.pocketbook.pages.text=0\n'; L="${P}cr3.pocketbook.pages.scale=3\ncr3.pocketbook.pages.last.line=1\n"
    echo "quotes3|quotes3|scan.pdf|$P|SCAN=1 QUOTES=1"; echo "frame|frame|scan.pdf|$P|SCAN=1"
    echo "overlap|overlap|scan.pdf|${L}cr3.pocketbook.pages.leafing=1\n|SCAN=1"; echo "ribbon|overlap|scan.pdf|${L}cr3.pocketbook.pages.leafing=2\n|SCAN=1"
    C="cr3.pocketbook.opds.default=0\ncr3.pocketbook.opds.catalog.0.url=http://127.0.0.1:$PORT/opds\n"; Z='app.tapzone.action.tap.1=GO_PAGE\napp.tapzone.action.tap.long.3=GO_PAGE\n'
    echo "opds|opds|cr3-test-pictures.epub|$C|"; echo "parts|parts|cr3-test-pictures.epub|$C|"
    echo "lists|lists|lab.fb2||"; echo "lists2|lists2|cr3-test-pictures.epub|cr3.pocketbook.files.simple=2\n|QUOTES=1"; echo "window|window|lab.fb2||"
    echo "gotopage|gotopage|lab.fb2|$Z|"; echo "gotopage-pdf|gotopage|mc.pdf|${Z}cr3.pocketbook.pages.newfile=0\n|"; echo "zoom|zoom|mc.pdf|cr3.pocketbook.pages.newfile=0\n|"
    Z2="cr3.pocketbook.pages.newfile=0\n"; echo "zoomsmall|zoomsmall|mc.pdf|$Z2|"; echo "zoomsmall-frames|zoomsmall|mc.pdf|${Z2}cr3.pocketbook.pages.leafing=1\n|"; echo "zoomsmall-ribbon|zoomsmall|mc.pdf|${Z2}cr3.pocketbook.pages.leafing=2\n|"
    # an enlarged photograph is a photograph at night too
    echo "zoomphoto|zoomphoto|mc.pdf|cr3.pocketbook.pages.newfile=0\n|"
    echo 'sync|sync|solovki.epub|cr3.pocketbook.kosync.server=http://127.0.0.1:'$((PORT + 1))'\ncr3.pocketbook.kosync.user=tester\ncr3.pocketbook.kosync.key=0123456789abcdef0123456789abcdef\ncr3.pocketbook.kosync.enabled=1\n|'
    KS='cr3.pocketbook.kosync.server=http://127.0.0.1:'$((PORT + 1))'\ncr3.pocketbook.kosync.key=0123456789abcdef0123456789abcdef\ncr3.pocketbook.kosync.enabled=1\n'
    for v in slow dead; do for b in "exit UI_TIMERS_AT_EXIT=1" "home UI_BACKGROUND=1"; do echo "syncclose-$v-${b%% *}|syncclose|solovki.epub|${KS}cr3.pocketbook.kosync.user=$v\napp.tapzone.action.tap.1=PB_QUIT\n|CRLOG=INFO SYNC=$v ${b#* }"; done; done
    echo "syncback|syncback|solovki.epub|${KS}cr3.pocketbook.kosync.user=slow\napp.tapzone.action.tap.1=PB_QUIT\n|CRLOG=INFO UI_BACKGROUND=1"
    echo "synctwo|synctwo|solovki.epub|${KS}cr3.pocketbook.kosync.user=slow\n|CRLOG=INFO";;
files)
    F='cr3.pocketbook.files.start=2\ncr3.pocketbook.files.simple=2\n'
    for s in place remove manager review1; do echo "$s|$s||${F}cr3.pocketbook.files.all=1\n|SD=1"; done
    echo "search|search||${F}|CRLOG=INFO"
    echo "search2|search2||${F}|CRLOG=INFO FWLIB=1"
    echo "fmcross|fmcross|lab.fb2|${F}|SD=1"
    echo "zip|zip||${F}cr3.pocketbook.files.scan=0\ncr3.pocketbook.files.sort=0\n|SD=1";;
formats)
    echo "f-fb2|book|lab.fb2||"; echo "f-epub|topbook|pg1342.epub||"; echo "f-mobi|nocontents|alice.mobi||"; echo "f-kf8|book|alice-kf8.mobi||"
    echo "f-html|book|alice.html||"; echo "f-pdfbook|book|diag-elements.pdf||"; echo "f-djvubook|book|diag-elements.djvu||"
    echo "f-djvu|scanpages|diag-scan-photo.djvu||"; echo "f-scan|scanpages|diag-scan-bw.djvu||"
    P='cr3.pocketbook.pages.newfile=0\ncr3.pocketbook.pages.text=0\n'; for b in mc.pdf diag-elements.pdf diag-elements.djvu diag-scan-photo.djvu diag-scan-bw.djvu; do echo "np-$b|nightpdf|$b|$P|"; done
    echo 'f-pdf|pages|mc.pdf|cr3.pocketbook.pages.newfile=0\n|'; echo 'pdf1|pdf1|mc.pdf|cr3.pocketbook.pages.newfile=0\n|';;
screens)
    C="cr3.pocketbook.opds.default=0\ncr3.pocketbook.opds.catalog.0.url=http://127.0.0.1:$PORT/opds\n"
    for d in 2 4 8 32; do echo "wait$d|wait|long.fb2|$C|UI_DEPTH=$d UI_FRAMES=1"; done; echo "layout|layout|long.fb2||UI_FRAMES=1"
    for z in "600x800 pb62x" "600x800 default" "758x1024 pb626fw5" "1072x1448 pb740fw5" "1264x1680 pb740fw5" "1872x1404 pb740fw5"; do for d in 8 4; do set -- $z; echo "sizewait-$1-$2-$d|sizewait|big.djvu||BIG=1 LIMIT=120 UI_DEPTH=$d UI_SIZE=$1 SKIN=$2"; echo "sizeplate-$1-$2-$d|sizeplate|lab.fb2|app.tapzone.action.tap.1=GO_LAST\n|UI_DEPTH=$d UI_SIZE=$1 SKIN=$2"; done; done;;
keys)
    K='UI_NO_TOUCH=1 UI_SIZE=758x1024 SKIN=pb626fw5'; KM='cr3.pocketbook.mainmenu.item.1=SEARCH\n'
    for s in set opds screens quote; do echo "keys_$s|keys_$s|lab.fb2||$K"; done; echo "keys_search|keys_search|lab.fb2|$KM|$K"; echo "keys_note|keys_note|notes.fb2|crengine.footnotes=0\ncr3.pocketbook.mainmenu.item.1=GO_LINK\n|$K NOTES=1"; echo "keys_bookwait|keys_bookwait|big.djvu||$K BIG=1 CRLOG=INFO LIMIT=120"; echo "keys_return|keys_return|notes.fb2|crengine.footnotes=0\ncr3.pocketbook.mainmenu.item.1=GO_LINK\n|$K NOTES=1"
    for s in book marks; do echo "keys_$s|keys_$s|pg1342.epub||$K"; done; echo "keys_picture|keys_picture|cr3-test-pictures.epub||$K"
    echo "keys_pdf|keys_pdf|mc.pdf|cr3.pocketbook.pages.newfile=0\n$KM|$K"; echo "keys_panels|keys_panels|mc.pdf|cr3.pocketbook.pages.newfile=0\n|$K"
    for s in files long; do echo "keys_$s|keys_$s||cr3.pocketbook.files.start=2\ncr3.pocketbook.files.simple=2\n|$K SD=1"; done;;
exits) for i in $(seq 10 69); do echo "exit-$i|notekind|kinds/usual.fb2.zip||KINDS=1"; done
    for v in "" " UI_COLOR=1" " UI_BACKGROUND=1" " UI_NO_TOUCH=1"; do n=$(echo $v | tr -dc a-zA-Z); echo "exitlate$n|exitlate|lab.fb2|app.tapzone.action.tap.1=PB_QUIT\n|UI_TIMERS_AT_EXIT=1$v"; echo "exitwait$n|bookwaitx|big.djvu||BIG=1 CRLOG=INFO LIMIT=90 UI_TIMERS_AT_EXIT=1$v"; done;;   # a fault of the last moment comes once in a hundred
skins) python3 -I $D/skins.py $W/skins; cat $W/skins/list;;
bookkills) python3 -I $D/bookkills.py $W/bookkills; cat $W/bookkills/list;;
pagework) python3 -I $D/pagework.py $W/pagework; cat $W/pagework/list;;     # the next page drawn by a thread: disturbed and ended at 24 moments
fontends) python3 -I $D/fontends.py $W/fontends; cat $W/fontends/list;;
crawl) python3 -I $D/crawl.py $W/crawl > /dev/null; for f in $W/crawl/c-*.txt; do echo "$(basename $f .txt)|$f|cr3-test-pictures.epub||"; done;;
esac; done; } | grep "^${ONLY:-}" > $W/list
bash $D/mkbig.sh
[ -f $B/long.fb2 ] || python3 -I - $B/lab.fb2 $B/long.fb2 <<'PY'
import re, sys     # a book of seven thousand pages: the text of lab.fb2 seventy times
t = open(sys.argv[1], 'rb').read(); i = t.index(b'>', t.index(b'<body')) + 1; j = t.index(b'</body>')
b = re.sub(rb' id="[^"]*"', b'', t[i:j]); open(sys.argv[2], 'wb').write(t[:j] + b[b.find(b'<section'):] * 70 + t[j:])
PY
python3 -I $D/opds_server.py $PORT $B/lab.fb2 & S1=$!; python3 -I $D/kosync_server.py $((PORT + 1)) > $W/kosync.log & S2=$!
trap 'kill $S1 $S2 2> /dev/null' EXIT
[ $mode != night ] && cat $W/list > $W/runs || : > $W/runs
[ $mode != day ] && while IFS='|' read -r n s b e v; do echo "$n-n|$s|$b|$NIGHT${e/user=tester/user=tester-n}|$v"; done < $W/list >> $W/runs
pass() { xargs -d '\n' -P $1 -I{} bash -c 'one "$1"' _ {} < $2 | tee $3; }
# the names of the runs ($2) that did not end well by their output ($1): no line with "exit 0", or lines "FAIL" under theirs
bad() { awk 'NR == FNR { split($0, a, "|"); all[a[1]]; next } !/^FAIL/ && /: .*exit |: no book/ { n = $1; sub(/:$/, "", n); if (/exit 0|no book/) delete all[n] }
    /FAIL/ { all[n] } END { for (n in all) print n }' $2 $1 | sort; }
: > $W/nothing
pass ${AT_ONCE:-16} $W/runs $W/result
# (what failed is repeated; a run that passes only then is named too: it hides a fault of the script or of the program)
bad $W/result $W/runs > $W/again; : > $W/result2; : > $W/runs2
if [ -s $W/again ]; then
    echo "--- $(wc -l < $W/again) failed, once more, 6 at a time: $(paste -sd' ' $W/again)"
    awk -F'|' 'NR == FNR { a[$1]; next } $1 in a' $W/again $W/runs > $W/runs2; pass 6 $W/runs2 $W/result2
fi
bad $W/result2 $W/runs2 > $W/failed
echo "$(wc -l < $W/runs) runs, $(wc -l < $W/again) failed the first time ($(paste -sd' ' $W/again)), $(wc -l < $W/failed) twice$([ -s $W/failed ] && echo ": $(paste -sd' ' $W/failed)")"
# (a list to look at after a change of the look, not a failure: "tap beside the window" is such a tap too)
[ -s $W/nothing ] && echo "taps that did nothing: $(wc -l < $W/nothing), $W/nothing"
[ ! -s $W/failed ]
