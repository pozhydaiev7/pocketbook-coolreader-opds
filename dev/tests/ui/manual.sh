#!/bin/bash
# The windows of the program for the user manuals, in Russian and Ukrainian: manual.sh FOLDER [1 2 3 4: some of the scripts], the pictures go to
# FOLDER/ru and FOLDER/uk; then, where Pillow is: python -I dev/tests/ui/manual.py put FOLDER
D=$(cd "$(dirname "$0")" && pwd); OUT=$1; shift; W=/tmp/ui-manual; mkdir -p $W
one() {
    n=manual$1-$2; cp $D/manual$1.txt $W/$n.txt
    # (the fourth one closes the bar of the links, which takes its time)
    [ $1 != 4 ] && export UI_FAST=1
    SETTINGS='app.skin.file=pb740fw5\nwindow.status.pos.percent=1\nwindow.status.pos.chapter.page.remains=1\nfont.size=52\ncrengine.footnotes=1\ncr3.pocketbook.files.simple=2\n' \
    UI_LANG=$2 UI_TEXTS=$W/$2/firmware.txt UI_BOOK=/mnt/ext1/Books/notes.fb2 LIMIT=80 bash $D/run.sh $W/$n.txt $W/$2 > $W/$n.out 2>&1
    mkdir -p "$OUT/$2"; cp ~/PBDEV/bench/ui/last-$n/shots/*.pgm "$OUT/$2/"; echo "$n: $(grep "FAIL\|^exit" ~/PBDEV/bench/ui/last-$n/ui.log | tr '\n' ' ')"
}
for l in ru uk; do
    python3 -I $D/manual.py samples $l $W/$l
    # the manuals as they are now: one of them is on a picture
    mkdir -p $W/$l/system/share/cr3; cp -r $D/../../../data/common/system/share/cr3/manual $W/$l/system/share/cr3/
done
for k in ${*:-1 2 3 4}; do for l in ru uk; do one $k $l & done; done; wait
