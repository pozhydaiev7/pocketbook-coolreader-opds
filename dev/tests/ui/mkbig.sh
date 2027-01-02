# big.djvu among the books of the tests: the sample with a text layer a hundred times over, half a minute of work in the emulator
B=~/PBDEV/bench/books; DJ=~/PBDEV/pdfdjvu/djvulibre-3.5.29/build-host/tools; S=$(dirname "$0")/../../pdfdjvu/samples/diag-elements.djvu
[ -s $B/big.djvu ] && exit 0
[ -x $DJ/djvm ] && [ -x $DJ/djvused ] || make -j8 -C $DJ djvm djvused > /dev/null 2>&1
T=$(mktemp -d); N=$($DJ/djvused "$S" -e n); for p in $(seq 1 $N); do $DJ/djvused "$S" -e "select $p; save-page-with $T/p$p.djvu"; done
L=; for i in $(seq 1 100); do for p in $(seq 1 $N); do ln $T/p$p.djvu $T/$(printf %03d $i)-$p.djvu; L="$L $T/$(printf %03d $i)-$p.djvu"; done; done
$DJ/djvm -c $B/big.djvu $L; rm -r $T; ls -la $B/big.djvu
