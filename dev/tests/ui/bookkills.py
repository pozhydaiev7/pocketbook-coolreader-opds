# The book of a large DjVu (pb_bookmaker.h) stopped at many moments of its work, by Home, by the cross, by the end of the program.
# Nothing of it may be left behind. Writes the scripts and the list for suite.sh.
import os, sys
out = sys.argv[1]; os.makedirs(out, exist_ok=True)
rows = []
for i in range(48):
    how = ('home 1500', 'tap @close', 'quit')[i % 3]
    at = 3600 + i * 211     # (the window is there after three seconds)
    t = ['wait %d' % at, how, 'wait 1500']
    if i % 3 == 0: t += ['quit']
    t += ['#after ! ls after/system/state/cr3/pages | grep -q "\\.new\\|\\.tmp\\|\\.bin"', '#after ! grep -q "exit 139\\|CRASH" ui.log program.log',
          '#after grep -q "is not made to its end\\|leaves the file\\|stopped in" after/cr3log.log']
    f = '%s/bk-%02d.txt' % (out, i); open(f, 'w').write('\n'.join(t) + '\n')
    rows.append('bk-%02d|%s|big.djvu||BIG=1 CRLOG=INFO LIMIT=90' % (i, f))
# Home about the moment the book is ready: it is kept, or begun anew, and is open in the end
for i in range(16):
    f = '%s/bh-%02d.txt' % (out, i)
    open(f, 'w').write('\n'.join(['wait %d' % (4600 + i * 220), 'home 2500', 'wait 1500', 'gone @close', 'wait 3500', 'shot 1', 'tap 1300 900', 'wait 1500', 'shot 2', 'quit', '#after ! same 1 2',
        '#after ls after/system/state/cr3/pages | grep -q "fb2$"', '#after ! ls after/system/state/cr3/pages | grep -q "\\.new\\|\\.tmp\\|\\.bin"', '#after ! grep -q "exit 139\\|CRASH" ui.log program.log']) + '\n')
    rows.append('bh-%02d|%s|diag-elements.djvu||FAILS=late CRLOG=INFO LIMIT=90' % (i, f))
open(out + '/list', 'w').write('\n'.join(rows) + '\n')
