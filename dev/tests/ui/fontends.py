"""The font of the menus at both ends of its range, on every skin: the part "fontends" of suite.sh.
The windows are photographed, and from each end the reader has to get back: the row of the size is found in the settings and
another size is set. fontends.py FOLDER writes the scripts and FOLDER/list."""
import os, sys
out = sys.argv[1]
os.makedirs(out, exist_ok=True)
# skin, screen, dots in an inch: 5, 6, 6, 6, 7, 7.8, 10.3 inches, and the two old skins on theirs
SCREENS = [('pb62x', 600, 800, 200), ('default', 600, 800, 200), ('pb626fw5', 758, 1024, 212), ('pb618fw5', 1072, 1448, 300),
           ('pb631fw5', 1072, 1448, 300), ('pb700fw5', 1264, 1680, 300), ('pb740fw5', 1404, 1872, 300), ('pbXfw5', 1404, 1872, 227)]
rows = []
for skin, w, h, dpi in SCREENS:
    mid = '%d %d' % (w // 2, h // 2)
    quick = w == 600        # the menu of nine of the firmware there
    settings = ('tap %s\nwait 900\n' % mid) + ('menu Настройки\nwait 1500\n' if quick else 'shot 2panel\ntap %d %d\nwait 1300\n' % (w * 93 // 100, h * 27 // 1000))
    for end, size in (('small', 1), ('large', 999)):
        other = 'tap #1' if end == 'large' else 'tap @next\nwait 800\ntap #1'
        text = ('wait 3000\nlong %s\nwait 1500\nshot 1main\ntap @close\nwait 1300\n' % mid + settings + 'shot 3settings\n'
                'find Настройки отображения\ntap Настройки отображения\nwait 900\nshot 4display\ntap @back\nwait 900\n'
                'tap Настройки шрифта\nwait 900\nfind Размер шрифта меню\nshot 5fonts\ntap Размер шрифта меню\nwait 900\nshot 6sizes\n'
                + ('tap @prev\nwait 800\n' if end == 'large' else '') + other + '\nwait 1500\nshot 7other\ntap @close\nwait 1500\nquit\n'
                '#after grep "menu.font.size=" after/system/config/cr3/cr3.ini | grep -qv "=%d$"\n' % size)
        name = 'fe-%s-%s' % (skin, end)
        open(os.path.join(out, name + '.txt'), 'w', encoding='utf-8').write(text)
        env = 'SKIN=%s UI_SIZE=%dx%d UI_DPI=%d' % (skin, w, h, dpi)
        extra = 'cr3.pocketbook.menu.font.size=%d\\ncr3.pocketbook.menu.font.style=%d\\n' % (size, 0 if end == 'small' else 3)
        rows.append('%s|%s|lab.fb2|%s|%s' % (name, os.path.join(out, name + '.txt'), extra, env))
        # the panel of a PDF, and the menu of a long tap of a file
        text = 'wait 5000\n' + ('' if quick else 'tap %s\nwait 1200\nshot 1zoom\ntap %d %d\nwait 1500\n' % (mid, w * 159 // 1000, h * 27 // 1000))
        text += ('find lab.fb2\nlong lab.fb2\nwait 1300\nshot 2menu\ntap @close\nwait 900\n' if not quick else 'shot 1page\n') + 'quit\n'
        open(os.path.join(out, name + '-pdf.txt'), 'w', encoding='utf-8').write(text)
        rows.append('%s-pdf|%s|mc.pdf|%scr3.pocketbook.pages.newfile=0\\n|%s' % (name, os.path.join(out, name + '-pdf.txt'), extra, env))
open(os.path.join(out, 'list'), 'w', encoding='utf-8').write('\n'.join(rows) + '\n')
