#!/bin/bash
# suite.sh day|night|both [part...]: the scripts of this folder on the program of the last build, twelve at a time
# (AT_ONCE=n; a run waits for the pauses of its script most of the time: twelve take two or three cores).
# parts: windows, features, files, formats, screens (all of them without a part), crawl (every row of the groups of the
# settings, crawl.py; about six minutes for day or night). A line for every run; the pictures: ~/PBDEV/bench/ui/last-<name>/shots.
# Books: ~/PBDEV/bench/books. For the formats also books of your own there: alice.mobi, alice-kf8.mobi, alice.html
# (gutenberg.org, book 11), mc.pdf (any PDF with a text and pictures); a book that is not there is left out.
D=$(cd "$(dirname "$0")" && pwd); R=$(cd "$D/../../.." && pwd); B=~/PBDEV/bench/books; W=/tmp/ui-suite; mkdir -p $W
mode=${1:-day}; shift
# ONLY=name: the runs whose name begins so
parts=${*:-windows features files formats screens}
export D B W R
NIGHT='background.color.default=0x000000\nfont.color.default=0xFFFFFF\n'; export NIGHT
library() {
    bash $D/library.sh
    [ -z "$UI_BOOK" ] && return    # the scripts of the manager count the rows of the folder: no other books in it
    for f in alice.mobi alice-kf8.mobi alice.html mc.pdf long.fb2; do [ -f $B/$f ] && cp $B/$f Books/; done
    cp $R/dev/pdfdjvu/samples/diag-* Books/
}
# name|script|book|settings|variables of run.sh
one() {
    IFS='|' read -r n script book extra vars <<< "$1"
    [ -n "$book" ] && [ -n "${book##diag-*}" ] && [ "$book" != paper.epub ] && [ "$book" != scan.pdf ] && [ ! -f "$B/$book" ] && { echo "$n: no book $book"; return; }
    [ -n "$vars" ] && export $vars
    if [ "$script" = nocontents ]; then     # book.txt for a book without contents: that step is left out
        sed '/^tap 358 50/,/^shot 08chapter/c tap 1300 700\nwait 1200' $D/book.txt | grep -v "07contents 08chapter" > $W/$n.txt; script=$W/$n.txt
    fi
    [ -f "$script" ] || script=$D/$script.txt
    [ "$script" = $W/$n.txt ] || cp "$script" $W/$n.txt
    export PREPARE="$(declare -f library); library" LIMIT=${LIMIT:-100} UI_BOOK=${book:+/mnt/ext1/Books/$book}
    SETTINGS="app.skin.file=${SKIN:-pb740fw5}\n$extra" bash $D/run.sh $W/$n.txt > $W/$n.out 2>&1
    L=~/PBDEV/bench/ui/last-$n/ui.log
    echo "$n: $(grep -c '^ *[0-9]* *ok' $L) ok, $(grep '^exit' $L)"; grep "FAIL" $L
}
export -f library one
{ for part in $parts; do case $part in
windows) for s in tour1 tour2 tour3 tour4 set1 set2 set3 main1 pic1 exit1 battery win1 win2 dict1; do echo "$s|$s|cr3-test-pictures.epub||"; done;;
features)
    echo "marks|marks|solovki.epub||"; echo 'quote|quote|paper.epub||PAPER=1'; echo 'paper|paper|paper.epub|window.status.pos.page.publisher=1\n|CRLOG=INFO PAPER=1'
    echo "links|links|solovki.epub||"
    echo "quotes|quotes|cr3-test-pictures.epub||QUOTES=1 CRLOG=INFO"; echo "quotes2|quotes2|cr3-test-pictures.epub||QUOTES=1 CRLOG=INFO"
    echo "quotes4|quotes4|diag-elements.pdf||QUOTES=1 CRLOG=INFO"; echo "quotes5|quotes5|cr3-test-pictures.epub||QUOTES=1"
    P='cr3.pocketbook.pages.newfile=0\ncr3.pocketbook.pages.text=0\n'; L="${P}cr3.pocketbook.pages.scale=3\ncr3.pocketbook.pages.last.line=1\n"
    echo "quotes3|quotes3|scan.pdf|$P|SCAN=1 QUOTES=1"; echo "frame|frame|scan.pdf|$P|SCAN=1"
    echo "overlap|overlap|scan.pdf|${L}cr3.pocketbook.pages.leafing=1\n|SCAN=1"; echo "ribbon|overlap|scan.pdf|${L}cr3.pocketbook.pages.leafing=2\n|SCAN=1"
    echo 'opds|opds|cr3-test-pictures.epub|cr3.pocketbook.opds.default=0\ncr3.pocketbook.opds.catalog.0.url=http://127.0.0.1:8766/opds\n|'
    echo 'sync|sync|solovki.epub|cr3.pocketbook.kosync.server=http://127.0.0.1:8767\ncr3.pocketbook.kosync.user=tester\ncr3.pocketbook.kosync.key=0123456789abcdef0123456789abcdef\ncr3.pocketbook.kosync.enabled=1\n|';;
files)
    F='cr3.pocketbook.files.start=2\ncr3.pocketbook.files.simple=2\n'
    for s in place remove manager review1; do echo "$s|$s||${F}cr3.pocketbook.files.all=1\n|SD=1"; done
    echo "search|search||${F}|CRLOG=INFO"
    echo "search2|search2||${F}|CRLOG=INFO FWLIB=1"
    echo "zip|zip||${F}cr3.pocketbook.files.scan=0\ncr3.pocketbook.files.sort=0\n|SD=1";;
formats)
    echo "f-fb2|book|lab.fb2||"; echo "f-epub|book|pg1342.epub||"; echo "f-mobi|nocontents|alice.mobi||"; echo "f-kf8|book|alice-kf8.mobi||"
    echo "f-html|book|alice.html||"; echo "f-pdfbook|book|diag-elements.pdf||"; echo "f-djvubook|book|diag-elements.djvu||"
    echo "f-djvu|pages|diag-scan-photo.djvu||"; echo "f-scan|pages|diag-scan-bw.djvu||"
    echo 'f-pdf|pages|mc.pdf|cr3.pocketbook.pages.newfile=0\n|'; echo 'pdf1|pdf1|mc.pdf|cr3.pocketbook.pages.newfile=0\n|';;
screens)
    C='cr3.pocketbook.opds.default=0\ncr3.pocketbook.opds.catalog.0.url=http://127.0.0.1:8766/opds\n'
    for d in 2 4 8 32; do echo "wait$d|wait|long.fb2|$C|UI_DEPTH=$d UI_FRAMES=1"; done; echo "layout|layout|long.fb2||UI_FRAMES=1";;
crawl) python3 -I $D/crawl.py $W/crawl > /dev/null; for f in $W/crawl/c-*.txt; do echo "$(basename $f .txt)|$f|cr3-test-pictures.epub||"; done;;
esac; done; } | grep "^${ONLY:-}" > $W/list
[ -f $B/long.fb2 ] || python3 -I - $B/lab.fb2 $B/long.fb2 <<'PY'
import re, sys     # a book of seven thousand pages: the text of lab.fb2 seventy times
t = open(sys.argv[1], 'rb').read(); i = t.index(b'>', t.index(b'<body')) + 1; j = t.index(b'</body>')
b = re.sub(rb' id="[^"]*"', b'', t[i:j]); open(sys.argv[2], 'wb').write(t[:j] + b[b.find(b'<section'):] * 70 + t[j:])
PY
python3 -I $D/opds_server.py 8766 $B/lab.fb2 & S1=$!; python3 -I $D/kosync_server.py 8767 > $W/kosync.log & S2=$!
trap 'kill $S1 $S2 2> /dev/null' EXIT
[ $mode != night ] && cat $W/list > $W/runs || : > $W/runs
[ $mode != day ] && while IFS='|' read -r n s b e v; do echo "$n-n|$s|$b|$NIGHT${e/user=tester/user=tester-n}|$v"; done < $W/list >> $W/runs
xargs -d '\n' -P ${AT_ONCE:-12} -I{} bash -c 'one "$1"' _ {} < $W/runs | tee $W/result
echo "$(wc -l < $W/runs) runs, $(grep -c ': .*exit 0' $W/result) ended well, $(grep -c FAIL $W/result) failed checks"
