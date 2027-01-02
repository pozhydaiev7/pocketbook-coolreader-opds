#!/bin/bash
# The program of the reader on a PC (WSL, as root): the ARM binary of the last build under qemu-arm, with the
# firmware library of fakeink.cpp. Nothing of the machine is changed: the folders of the reader are mounted in a
# namespace of this run alone.
#   run.sh <script> [folder with files for /mnt/ext1]     pictures and the log: ~/PBDEV/bench/ui/last-<script name>
# A script, one command a line: tap X Y | tap NAME (a row by the beginning of its
# text, #3 the third row, @back, @next, @prev; use it where there is a name: it outlives a change of the look) | long X Y | long NAME | swipe X Y X2 Y2 | drag X Y X2 Y2 (the finger stays down), lift X Y | find NAME (the screens of a list are turned until the row is there) | home MS (the home screen, then back) | palm X Y (or NAME: a finger that stands beside a palm) | pinch X Y FROM TO (two
# fingers so many pixels apart) | key N | menu TEXT (a row of a menu of the
# firmware, "-" closes it) | answer N (the button of a question) | type TEXT (the keyboard) | leave (the keyboard closed without a text) | hand PATH (a book tapped in the library; then home) | absent NAME (the program has no such row or button), gone NAME (waited for, two minutes at most) | expect TEXT (the open
# window of the firmware has it; without one: the window of the program has a row or a button of this NAME) | wait MS (of the clock of
# the program, which jumps over the time with nothing to do: fakeink.cpp) | shot NAME | quit.
# "#after COMMAND": checked when the program has ended. "#light NAME...": pictures that are light at night too (a cover, a photograph). X and Y are pixels of the screen: UI_SIZE, 1404x1872.
HERE=$(cd "$(dirname "$0")" && pwd); R=$(cd "$HERE/../../.." && pwd); P=~/PBDEV
NAME=$(basename "$1" .txt); U=$P/bench/ui; S=$P/SDK_481/arm-obreey-linux-gnueabi/sysroot
APP=${APP:-$P/sources/cr3-line-master/pbpro5/cr3gui/cr3-pb.app}
# every run has a folder of its own, "last-<script name>" points to the newest one; the one before it is deleted
OLD=$(readlink "$U/last-$NAME"); case "$OLD" in "$U/$NAME"-[0-9]*-[0-9]*) rm -rf "$OLD";; esac
O=$U/$NAME-$(date +%m%d-%H%M%S); mkdir -p "$O/ext1" "$O/shots" "$O/ext2" "$O/after"; ln -sfn "$O" "$U/last-$NAME"
mkdir -p "$U"
# (one run at a time looks at the library: several are started together by suite.sh)
exec 9> "$U/library.lock"; flock 9
if [ "$HERE/fakeink.cpp" -nt "$U/libinkview.so" ]; then
    $P/SDK_481/bin/arm-obreey-linux-gnueabi-g++ -O1 -w -shared -fPIC -Wl,-soname,libinkview.so -I$S/usr/local/include -I$S/usr/include/freetype2 -I$S/usr/include \
        "$HERE/fakeink.cpp" -o "$U/libinkview.so" -L$S/usr/lib -lfreetype -lrt -ldl -lpthread || exit 1
fi
exec 9>&-
# the storage as the package makes it, the skins and translations of the last build
PKG=${PKG:-$(ls -t /mnt/c/Temp/cr3-opds-build/beta/cr3-v*-pro5.zip | head -1)}
python3 -I - "$PKG" "$O/ext1" <<'PY'
import sys, zipfile
z = zipfile.ZipFile(sys.argv[1])
for n in z.namelist():
    z.extract(n, sys.argv[2])
PY
[ -d "$O/ext1/system" ] || mv "$O/ext1/System" "$O/ext1/system" 2>/dev/null
cp "$(dirname "$APP")"/*.cr3skin "$O/ext1/system/share/cr3/skins/"
for l in ru uk; do msgfmt -o "$O/ext1/system/share/cr3/i18n/$l.mo" "$R/cr3gui/po/cr3_$l.po" || exit 1; done
cp "$R"/data/firmware-specific/pro5/system/share/cr3/keymaps/*.ini "$O/ext1/system/share/cr3/keymaps/"    # (those of the sources, not of the package)
mkdir -p "$O/ext1/system/config/cr3"; printf 'language=%s\n' "${UI_LANG:-ru}" > "$O/ext1/system/config/global.cfg"
# UI_KEEP_TURN=1: the program keeps an orientation of its own (cr3.pocketbook.orientation=1: turned to the side)
[ -n "$UI_KEEP_TURN" ] && echo keeporient=1 >> "$O/ext1/system/config/global.cfg"
printf "${SETTINGS:-}" > "$O/ext1/system/config/cr3/cr3.ini"
# CRLOG=TRACE (INFO...): the log of the program, after/cr3log.log
[ -n "$CRLOG" ] && printf 'crengine.log.filename=/mnt/ext1/cr3log.log\ncrengine.log.level=%s\ncrengine.log.autoflush=1\n' "$CRLOG" > "$O/ext1/system/share/cr3/crlog.ini"
mkdir -p "$O/ext1/system/fonts"; cp $P/bench/fonts/*.ttf "$O/ext1/system/fonts/"
# (the font of the lists; without it the engine took another one, not always the same)
cp $P/system/fonts/LiberationSans*.ttf "$O/ext1/system/fonts/" 2>/dev/null
[ -n "$2" ] && cp -r "$2"/. "$O/ext1/"
# UI_PROBE=1 with APP=<the program of dev/probe/build.sh>: its records, after/system/cr3probe
[ -n "$UI_PROBE" ] && mkdir -p "$O/ext1/system/cr3probe"
[ -n "$PREPARE" ] && ( cd "$O/ext1" && eval "$PREPARE" )
tr -d '\r' < "$1" > "$O/script"
# the program starts itself once more to make a book (pb_bookmaker.h): an ARM program, by the same qemu
printf '#!/bin/bash\nexec %s -L %s -E LC_ALL=C -E LD_LIBRARY_PATH=%s:%s/usr/lib:%s/lib %s "$@"\n' $P/pdfcheck/qemu-arm-static $S $U $S $S "$APP" > "$O/starter.sh"; chmod +x "$O/starter.sh"
# FAILS=dies: that process is ended in the middle of its work (no memory); FAILS=word: it tells that it cannot
[ "$FAILS" = dies ] && printf '#!/bin/bash\necho "P 100 1000"; sleep 6; kill -9 $$\n' > "$O/starter.sh"
M=$(tail -1 "$O/starter.sh")
[ "$FAILS" = late ] && printf '#!/bin/bash\nsleep 4\n%s\n' "$M" > "$O/starter.sh"                     # ready some seconds later than it would be
[ "$FAILS" = nosrc ] && printf '#!/bin/bash\nmkdir "${5%%.new}.src"; sleep 4\n%s\n' "$M" > "$O/starter.sh"    # the book is made and cannot be kept
[ "$FAILS" = gone ] && printf '#!/bin/bash\nsleep 5; rm "$4"; echo "E the file is gone"\n' > "$O/starter.sh"      # the file itself goes
[ "$FAILS" = lost ] && printf '#!/bin/bash\necho "P 1 1000"; rm /mnt/ext1/Books/lab.fb2; sleep 40\n' > "$O/starter.sh"   # the book that was open before goes
[ "$FAILS" = handed ] && printf '#!/bin/bash\necho "P 1 1000"; echo no pdf > /mnt/ext1/Books/bad.pdf; sleep 4; echo /mnt/ext1/Books/bad.pdf > /tmp/cr3-pb.open; sleep 40\n' > "$O/starter.sh"   # a damaged book is tapped in the library
[ "$FAILS" = zipgone ] && printf '#!/bin/bash\necho "P 1 1000"; sleep 4; rm /mnt/ext1/Books/diag-elements.djvu.zip; rm -r /mnt/ext1/system/state/cr3/pages/*; sleep 40\n' > "$O/starter.sh"   # the archive goes
[ "$FAILS" = slow ] && printf '#!/bin/bash\nfor i in $(seq 1 75); do echo "P $((i*10)) 1000"; sleep 1; done\n%s\n' "$M" > "$O/starter.sh"
[ "$FAILS" = word ] && printf '#!/bin/bash\necho "E no room on the disk"; exit 1\n' > "$O/starter.sh"
unshare -m bash -c "
    mount --make-rprivate /; mount -t tmpfs tmpfs /tmp; mkdir -p /tmp/uimnt; mount -t tmpfs tmpfs /tmp/uimnt; mkdir /tmp/uimnt/ext1 /tmp/uimnt/ext2    # (a /tmp of its own: the program keeps files of fixed names there)
    python3 -I '$HERE/mkfat32.py' '$O/ext1.img' 400; mount -o loop,utf8,shortname=mixed '$O/ext1.img' /tmp/uimnt/ext1; cp -r '$O/ext1/.' /tmp/uimnt/ext1/; [ -n '$SD' ] && python3 -I '$HERE/mkfat32.py' '$O/ext2.img' 64 && mount -o loop,utf8,shortname=mixed '$O/ext2.img' /tmp/uimnt/ext2; mount --rbind /tmp/uimnt /mnt
    # (LC_ALL: the C library of the reader cannot read the locales of this machine)
    export PATH=/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin    # (DjVuLibre looks along it at every file opened: 60 ms with the folders of Windows in it)
    export PB_MAKE_BOOK_STARTER='$O/starter.sh' UI_SCRIPT='$O/script' UI_SHOTS='$O/shots' UI_LOG='$O/ui.log' UI_FONTS='$P/bench/fonts'
    cd /mnt/ext1/system/bin 2>/dev/null || cd /mnt/ext1
    timeout ${LIMIT:-90} $P/pdfcheck/qemu-arm-static -L $S -E LC_ALL=C -E LIBC_FATAL_STDERR_=1 ${UI_PERTURB:+-E MALLOC_PERTURB_=$UI_PERTURB} -E LD_LIBRARY_PATH=$U:$S/usr/lib:$S/lib '$APP' \$UI_BOOK > '$O/program.log' 2>&1
    echo \"exit \$?\" >> '$O/ui.log'
    # the storages are FAT32, two disks, as in the reader; what is on them after the run is copied out
    cp -r /mnt/ext1/. '$O/after/'
    [ -n '$SD' ] && cp -r /mnt/ext2/. '$O/ext2/'"
# (400 MB each: some hundreds of runs took 120 GB of the disk, and the memory of WSL for their cache)
rm -f "$O/ext1.img" "$O/ext2.img"
# what must be true after the run: the lines "#after COMMAND" of the script, run in the folder of the run
# (after/ is /mnt/ext1, ext2/ the card, shots/ the pictures)
# part A B X0 Y0 X1 Y1: two pictures alike within a rectangle
part() { python3 -I - "$@" <<'PY'
import sys
a, b = (open('shots/%s.pgm' % f, 'rb').read()[-1404 * 1872:] for f in sys.argv[1:3]); x0, y0, x1, y1 = map(int, sys.argv[3:7])
sys.exit(any(a[y * 1404 + x0:y * 1404 + x1] != b[y * 1404 + x0:y * 1404 + x1] for y in range(y0, y1)))
PY
}
# near A B N: the page between the panels of the touch menu is the same, up to N rows higher or lower (a ribbon scaled and back)
near() { python3 -I - "$@" <<'PY'
import sys
a, b = [open('shots/%s.pgm' % n, 'rb').read()[-1404 * 1872:] for n in sys.argv[1:3]]; n = int(sys.argv[3])
def off(d): return sum(abs(a[y * 1404 + x] - b[(y + d) * 1404 + x]) for y in range(200, 1260, 3) for x in range(60, 1344, 7)) / (354 * 184)
least = min(off(d) for d in range(-n, n + 1)); print(least); sys.exit(least > 4)
PY
}
# roundsign A: the dark ring in the middle of the picture (paperbig.txt) is as wide as high, whatever the shape of the screen
roundsign() { python3 -I - "$1" <<'PY'
import sys
f = open('shots/' + sys.argv[1] + '.pgm', 'rb'); w, h = map(int, f.readline().split()[1:3]); d = f.read(); cx, cy = w // 2, h // 2
base = sorted(d[(cy + 60) * w + cx - 200:(cy + 60) * w + cx + 200])[200]
def edge(dx, dy):
    # (half way between the paper and the darkest of the ray, which is the ring: the paper has dark places of its own)
    ray = [sum(d[(cy + dy * r + j * abs(dx)) * w + cx + dx * r + j * abs(dy)] for j in range(-3, 4)) / 7 for r in range(60, min(cx, cy) - 4)]
    return 60 + max(i for i, v in enumerate(ray) if v <= (base + min(ray)) / 2)
e = [edge(-1, 0), edge(1, 0), edge(0, 1)]; print(e, base); sys.exit(min(e) < 100 or max(e) - min(e) > 6)
PY
}
# force A FROM TO: how far the dark of the letter Q (paperforce.txt) stands from the paper on the empty lower half of the page, of 255
force() { python3 -I - "$@" <<'PY'
import sys
d = sorted(open('shots/' + sys.argv[1] + '.pgm', 'rb').read()[-1404 * 800:]); n = len(d); v = d[n * 95 // 100] - d[n * 5 // 100]; print(v)
sys.exit(not int(sys.argv[2]) <= v <= int(sys.argv[3]))
PY
}
# coloured A B: on a colour screen the text of A is blue, the page under it the same as in B (white, black at night)
coloured() { python3 -I - "$@" <<'PY'
import sys
a, b = [open('shots/%s.ppm' % n, 'rb').read()[-1404 * 1872 * 3:] for n in sys.argv[1:3]]; p = [a[i:i + 3] for i in range(0, len(a), 3 * 7)]
blue = sum(v[2] > v[0] + 40 for v in p); other = sum(max(v) - min(v) > 12 and v[2] <= v[0] for v in p); ground = max(set(p), key=p.count)
print(blue, other, tuple(ground)); sys.exit(not (blue > 200 and other < blue / 20 and ground in (b'\xff\xff\xff', b'\0\0\0') and a[:0] == b[:0]))
PY
}
# plainpage A: the page has no background: most of it is white, at night black
plainpage() { python3 -I - "$1" <<'PY'
import sys
d = open('shots/' + sys.argv[1] + '.pgm', 'rb').read()[-1404 * 1872:]; n = sum(v in (0, 255) for v in d[::61]) / len(d[::61])
print(n); sys.exit(n < 0.6)
PY
}
# alike A B X: two pictures alike from the column X on (the mark of the row the keys start from stands before it)
alike() { python3 -I - "$@" <<'PY'
import sys
a, b = (open(f, 'rb').read()[-1404 * 1872:] for f in sys.argv[1:3]); x = int(sys.argv[3])
sys.exit(any(a[y * 1404 + x:(y + 1) * 1404] != b[y * 1404 + x:(y + 1) * 1404] for y in range(1872)))
PY
}
# night: every picture of a run in the night mode is dark, but for the frames of a picture in a book
dark() { python3 -I - "$@" <<'PY'
import glob, sys
bad = []
for f in sorted(glob.glob('shots/*.pgm')):
    d = open(f, 'rb').read()[-1404 * 1872:]
    if sum(d[::997]) / len(d[::997]) > 110 and not any(w in f for w in sys.argv[1:]):
        bad.append(f)
print(bad); sys.exit(bool(bad))
PY
}
# dotted: the picture has the dotted line of a PDF, 4 black pixels of every 12 from edge to edge
dotted() { python3 -I - "$1" <<'PY'
import sys
d = open('shots/' + sys.argv[1] + '.pgm', 'rb').read()[-1404 * 1872:]
if sum(d[::997]) / len(d[::997]) < 110: d = bytes(255 - v for v in d)     # the night mode
rows = [y for y in range(60, 1871) if max(d[y * 1404 + x + k] for x in range(0, 1400, 12) for k in range(4)) < 60 and d[y * 1404 + 6] > 200]
print(rows); sys.exit(not rows)
PY
}
# paler A B: the top of the page (above a window over it) has fewer dark pixels in A than in B, at night fewer light ones
paler() { python3 -I - "$1" "$2" <<'PY'
import sys
a, b = [open('shots/%s.pgm' % n, 'rb').read()[-1404 * 1872:][:1404 * 180] for n in sys.argv[1:3]]
if sum(b) / len(b) < 110: a, b = [bytes(255 - v for v in d) for d in (a, b)]
a, b = [sum(v < 60 for v in d) for d in (a, b)]
print(a, b); sys.exit(not (b > 500 and a * 10 < b * 7))
PY
}
# rounded A X0 Y0 X1 Y1: the corners of the window in that rectangle are round (2.7 mm: 32 pixels of this screen): the
# page outside of the arc, never black beside the pale text of a page, and the line on it
rounded() { python3 -I - "$@" <<'PY'
import sys
d = open('shots/%s.pgm' % sys.argv[1], 'rb').read()[-1404 * 1872:]; x0, y0, x1, y1 = map(int, sys.argv[2:6]); bad = []
night = sum(d[::997]) / len(d[::997]) < 110
at = lambda x, y: 255 - d[y * 1404 + x] if night else d[y * 1404 + x]
for top in (True, False):
    for left in (True, False):
        p = lambda i, j: at(x0 + i if left else x1 - 1 - i, y0 + j if top else y1 - 1 - j)
        if min(p(1, 1), p(4, 4), p(1, 8), p(8, 1)) < 0x60 or min(p(10, 10), p(11, 11)) > 0x60: bad.append((top, left, p(1, 1), p(4, 4), p(10, 10), p(11, 11)))
print(bad); sys.exit(bool(bad))
PY
}
# differ: no two of the pictures named (a pattern) are alike
differ() { [ "$(md5sum shots/$1 | cut -c1-32 | sort -u | wc -l)" = "$(ls shots/$1 | wc -l)" ]; }
same() { python3 -I - "$1" "$2" <<'PY'
import sys   # two pictures of one page: the status line with its clock is left out
a, b = [open('shots/%s.pgm' % n, 'rb').read() for n in sys.argv[1:3]]
w = int(a.split()[1]); sys.exit(a[-(len(a) - 40 - w * 40):] != b[-(len(b) - 40 - w * 40):] or len(a) != len(b))
PY
}
# UI_NIGHT=1: a run in the night mode; "#light NAME..." in the script: its pictures that are light all the same
[ -n "$UI_NIGHT" ] && ( cd "$O"; L=$(dark $(grep '^#light ' script | cut -c8-)) || echo "FAIL: light at night: $L" ) >> "$O/ui.log"
( cd "$O"; grep '^#after ' script | cut -c8- | while read -r line; do if eval "$line" > /dev/null 2>&1; then echo "ok: $line"; else echo "FAIL: $line"; fi; done ) >> "$O/ui.log"
# the program must be the one of the sources (suite.sh looks once for all its runs: it takes seconds)
if [ -z "$UI_SUITE" ]; then
diff -rq --strip-trailing-cr "$R/cr3gui/src" "$P/sources/cr3-line-master/cr3gui/src" | sed 's/^/WARNING: newer than the program: /' | head -5 | tee -a "$O/ui.log"
for d in include src; do diff -rq --strip-trailing-cr "$R/crengine/$d" "$P/sources/cr3-line-master/crengine/$d"; done | sed 's/^/WARNING: newer than the program: /' | head -5 | tee -a "$O/ui.log"
fi
grep "FAIL\|WARNING\|^exit" "$O/ui.log"; [ -z "$(grep FAIL "$O/ui.log")" ] && grep -q "^exit 0" "$O/ui.log"
