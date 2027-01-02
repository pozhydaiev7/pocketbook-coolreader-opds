"""The next page of a PDF or a DjVu is drawn by a thread (pb_pageview.cpp, Work): the program is asked for other things at twelve moments of its
work, and ended at twelve more. python3 -I pagework.py <folder>: the scripts and the list of runs for suite.sh"""
import os, sys
out = sys.argv[1]; os.makedirs(out, exist_ok=True); runs = []
checks = ['#after ! grep -q "exit 139\\|exit 134\\|CRASH" ui.log program.log', '#after grep -q "prepared ahead in .* by a thread" after/cr3log.log']
TURN, BACK, MENU = 'tap 1300 900', 'tap 100 900', 'tap 702 900'
S = 'cr3.pocketbook.pages.newfile=0\\ncr3.pocketbook.pages.text=0\\n'
for i, ms in enumerate([0, 60, 120, 180, 240, 300, 400, 500, 650, 800, 1000, 1300]):
    book, leaf = [('mc.pdf', 0), ('diag-scan-photo.djvu', 0), ('mc.pdf', 2), ('diag-scan-photo.pdf', 1)][i % 4]
    # the menu, the page before, Home, the night and a turn of the screen while the thread works
    t = ['wait 4000', TURN, 'wait %d' % ms, MENU, 'wait 700', 'tap 702 1000', 'wait 700', BACK, 'wait %d' % ms, TURN, 'wait %d' % ms, 'home 1500', 'wait %d' % (1500 + ms),
         TURN, 'wait %d' % ms, TURN, 'wait %d' % ms, BACK, 'wait 3000', 'shot 01end', 'quit'] + checks
    open('%s/work-%d.txt' % (out, ms), 'w').write('\n'.join(t) + '\n')
    runs.append('work-%d|%s/work-%d.txt|%s|%scr3.pocketbook.pages.leafing=%d\\n|CRLOG=INFO' % (ms, out, ms, book, S, leaf))
    t = ['wait 4000', TURN, 'wait 2500', TURN, 'wait %d' % ms, 'quit'] + checks
    open('%s/workend-%d.txt' % (out, ms), 'w').write('\n'.join(t) + '\n')
    runs.append('workend-%d|%s/workend-%d.txt|%s|%scr3.pocketbook.pages.leafing=%d\\n|CRLOG=INFO' % (ms, out, ms, book, S, leaf))
open(out + '/list', 'w').write('\n'.join(runs) + '\n')
