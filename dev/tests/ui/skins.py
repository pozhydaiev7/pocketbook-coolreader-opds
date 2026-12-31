"""python3 -I skins.py FOLDER [skin...] (suite.sh day skins): the same windows on every skin at the screen it is made for, upright and turned to the
side. The taps are computed from the size of the screen; the lines for suite.sh go to FOLDER/list. Four scripts for every skin:
w the settings, a group, a list of values, the font list, the main menu, the recent books, the citations, the manual
v the page, the menu of a tap in the middle, the contents, the bookmarks, the dictionary
m the file manager   p a PDF: its menu, the list of its view, "Set the frame".
How many rows a menu has comes from the skin and its fonts: MENUS is what is seen on the pictures of w and v, the
taps on later rows need it. A tap that misses shows itself: two pictures of a script are alike then."""
import os, sys

# name, the sides of the screen, the rows of a screen: settings upright and turned, main menu upright and turned (the
# places of a whole screen: a window over the page of fewer rows is lower)
SKINS = [('default', 600, 800, 8, 5, 8, 5), ('pb62x', 600, 800, 9, 6, 11, 5), ('pb626fw5', 758, 1024, 12, 8, 12, 9),
         ('pb618fw5', 758, 1024, 12, 8, 12, 9), ('pb631fw5', 1072, 1448, 12, 9, 12, 9), ('pb700fw5', 1264, 1680, 11, 8, 11, 8),
         ('pb740fw5', 1404, 1872, 10, 7, 9, 6), ('pbXfw5', 1404, 1872, 13, 9, 12, 8)]
MAIN = 8        # the rows of the main menu over a book
ICONS = {'files': 1, 'contents': 2, 'bookmarks': 3, 'dictionary': 4, 'search': 5, 'settings': 9}
WORDS = {'contents': '@Contents', 'bookmarks': 'Перейти к закладке', 'dictionary': '@Dictionary', 'search': 'Поиск', 'settings': 'Настройки'}


class Screen:
    def __init__(self, a, b, turned):
        self.W, self.H = (b, a) if turned else (a, b)
        dpi = 200 if b <= 800 else 212 if b <= 1024 else 300        # as get_screen_dpi of fakeink.cpp
        inches = (a * a + b * b) ** 0.5 / dpi
        self.bar = int(dpi * (7.5 if inches < 5.6 else 9) / 25.4 + 0.5)      # the title and the bar that turns the screens
        self.small = b <= 800       # the menu of a tap in the middle is that of the firmware
        self.panel = inches > 6.5   # the settings, the main menu and the view of a PDF are windows over the page
        self.icon = a // 14
        self.big = b >= 1400        # (pbScaledSize)
        self.lines = []

    def do(self, *commands): self.lines += commands
    def wait(self, ms): self.do('wait %d' % ms)
    def shot(self, name): self.do('shot ' + name)
    def tap(self, x, y, ms=1200): self.do('tap %d %d' % (x, y)); self.wait(ms)
    def next(self, ms=1200): self.tap(self.W * 95 // 100, self.H // 2, ms)
    def long(self, ms=1500): self.do('long %d %d' % (self.W // 2, self.H // 2)); self.wait(ms)

    # a window: the whole screen, or a window over the page
    def rect(self, panel):
        if not (panel and self.panel): return 0, 0, self.W, self.H
        dx, dy = self.W // 10 & ~3, self.H // 10
        return dx, dy, self.W - dx, self.H - dy
    # (cut: what is taken off above and below, a window of few rows is lower)
    def back(self, panel=True, cut=0, ms=1500):
        x0, y0, x1, y1 = self.rect(panel)
        self.tap(x0 + (x1 - x0) * 30 // 100, y0 + cut + self.bar // 2, ms)
    def turn(self, forward, panel=True, ms=1200):
        x0, y0, x1, y1 = self.rect(panel)
        self.tap(x1 - (x1 - x0) * 15 // 100 if forward else x0 + (x1 - x0) * 15 // 100, y1 - self.bar // 2, ms)
    def row(self, n, rows, bar, panel=True, count=0, ms=1500):
        """the row n (from 1) of a menu with so many rows a screen; count: a window as low as so many rows need"""
        x0, y0, x1, y1 = self.rect(panel)
        top, height = y0 + self.bar, y1 - y0 - self.bar - (self.bar if bar else 0)
        cut = height // rows * (rows - count) // 2 if self.panel and panel and 0 < count < rows else 0
        self.tap((x0 + x1) // 2, top + cut + height * (2 * n - 1) // (2 * rows), ms)
        return cut
    def listrow(self, n, panel=False, count=0, bar=False, ms=1500):
        """the row n of a list of the program itself: the contents, the catalogs, the view of a PDF"""
        x0, y0, x1, y1 = self.rect(panel)
        height = y1 - y0 - self.bar - (self.bar if bar else 0)
        rows = max(4, height // (113 if self.big else 75))
        return self.row(n, rows, bar, panel, count, ms)

    def frame(self, n):
        """the row n of the four of the buttons of "Set the frame" at the bottom"""
        height = self.H // 14
        return self.H - height * (4 - n) - height // 2

    def menu(self, name, ms=1500):
        self.tap(self.W // 2, self.H // 2, 1200)
        if self.small:
            self.do('menu ' + WORDS[name]); self.wait(ms)
        else:
            gap = (self.W - self.icon * 10) // 11; i = ICONS[name]
            self.tap(gap * (i + 1) + self.icon * i + self.icon // 2, self.icon // 2, ms)


def windows(s, setrows, mainrows):
    s.wait(6000); s.next(); s.next(); s.shot('01page')
    s.menu('settings'); s.shot('03settings')
    s.turn(True); s.shot('04settings2'); s.turn(False)
    s.row(1, setrows, True); s.shot('05font')
    s.row(1, setrows, True, ms=2500); s.shot('06fontlist')
    s.back(); s.back()
    s.row(2, setrows, True); s.shot('07format')
    s.row(1, setrows, True); s.shot('08values')
    s.turn(True); s.shot('09values2')
    s.back(); s.back(); s.back(ms=2500); s.shot('10page')
    bar = mainrows < MAIN
    s.long(); s.shot('11main')
    s.row(3, mainrows, bar, count=MAIN); s.shot('12recent'); s.turn(True, False); s.shot('13recent2'); s.back(False)
    s.long()
    s.row(4, mainrows, bar, count=MAIN); s.shot('14cites'); s.row(2, setrows if setrows in (5, 8) and s.small else 12 if s.H > s.W else 16 if (setrows, mainrows) == (9, 8) else 8, False, False); s.shot('15citesall'); s.back(False)
    s.back(False); s.long()
    if bar: s.turn(True)
    s.row(7 - (mainrows if bar else 0), mainrows, bar, count=MAIN, ms=4000); s.shot('16manual')
    s.turn(True, False, 2000); s.shot('17manual2')
    s.do('quit', "#after same 01page 10page", "#after differ '0[1-9]*.pgm'", "#after differ '1[1-7]*.pgm'")


def views(s, setrows, mainrows):
    s.wait(6000); s.next(); s.next()
    s.tap(s.W // 2, s.H // 2); s.shot('01menu')
    s.do('menu -', 'pause 900') if s.small else s.tap(s.W // 2, s.H * 45 // 100)
    s.menu('contents'); s.shot('02contents'); s.turn(True, False); s.shot('03contents2'); s.back(False)
    s.menu('bookmarks'); s.shot('04nomarks'); s.back(False)
    s.menu('dictionary'); s.shot('05dictionary')
    s.do('key 27'); s.wait(1500); s.shot('06page')
    s.do('quit', "#after differ '0[1-6]*.pgm'")


def manager(s, setrows, mainrows):
    """the first screen, the storage, the folder Books, its folder of thirty books, a book marked, the next screen"""
    s.wait(3500); s.shot('01root')
    s.row(2, (s.H - s.bar) // (148 if s.big else 99), False, False, ms=2000); s.shot('02storage')
    height = 243 if s.big else 162      # a row with the picture of a folder or the cover of a book
    def third(all, ms):                 # the third row of a folder of so many rows; two rows a screen: the first one of the second
        rows = max(2, (s.H - s.bar) // height); bar = rows < all
        if bar: rows = max(2, (s.H - 2 * s.bar) // height)
        if rows < 3: s.turn(True, False)
        s.row(3 if rows > 2 else 1, rows, bar, False, ms=ms)
        return rows
    third(5, 2500); s.shot('03books')
    rows = third(9, 2500); s.shot('04thirty')
    s.tap(s.W * 8 // 100, s.bar + (s.H - 2 * s.bar) * 3 // (2 * rows)); s.shot('05marked')
    s.turn(True, False); s.shot('06next')
    s.do('quit', "#after differ '0[1-6]*.pgm'")


def pdf(s, setrows, mainrows):
    s.wait(5000); s.next(2500); s.shot('01page')
    s.tap(s.W // 2, s.H // 2); s.shot('02menu')
    s.do('menu -', 'pause 900') if s.small else s.tap(s.W // 2, s.H * 45 // 100)
    if s.small:     # the menu of the firmware has no row for the list of the view
        s.long(); s.shot('03main')
        s.do('quit', "#after differ '0[1-3]*.pgm'")
        return
    s.menu('search'); s.shot('03view')
    s.listrow(2, True, 8); s.shot('04scale'); s.do('key 27'); s.wait(1500)
    s.menu('search'); s.listrow(4, True, 8, ms=2500); s.shot('05frame')
    s.tap(s.W * 83 // 100, s.frame(1)); s.shot('06split')
    s.tap(s.W * 37 // 100, s.frame(3)); s.tap(s.W * 37 // 100, s.frame(3)); s.shot('07larger')
    s.tap(s.W * 89 // 100, s.frame(4), 2500); s.shot('08set')
    s.tap(s.W // 2, s.H // 2); s.tap(s.W * 36 // 100, s.H - s.icon * 7 // 2, 2500); s.shot('09plus')
    s.do('quit', "#after differ '0[1-9]*.pgm'")


def main(out, only):
    os.makedirs(out, exist_ok=True)
    runs = open(os.path.join(out, 'list'), 'w', newline='\n', encoding='utf-8')
    for name, a, b, set0, set1, main0, main1 in SKINS:
        for turned in (0, 1):
            for letter, make, book, more, keep in (('w', windows, 'cr3-test-pictures.epub', '', 'QUOTES=1'), ('v', views, 'cr3-test-pictures.epub', '', ''),
                    ('m', manager, '', 'cr3.pocketbook.files.start=2\\n', ''), ('p', pdf, 'scan.pdf', 'cr3.pocketbook.pages.newfile=0\\ncr3.pocketbook.pages.text=0\\n', 'SCAN=1')):
                if only and name not in only: continue
                s = Screen(a, b, turned)
                make(s, (set0, set1)[turned], (main0, main1)[turned])
                run = 'sk-%s%s-%s' % (name, '-t' if turned else '', letter); path = os.path.join(out, run + '.txt')
                with open(path, 'w', newline='\n', encoding='utf-8') as f:
                    f.write('# %s, %d x %d (skins.py)\n' % (run, s.W, s.H) + '\n'.join(s.lines) + '\n#after ! grep -q "exit 139" ui.log\n')
                runs.write('%s|%s|%s|%s%s|SKIN=%s UI_SIZE=%dx%d %s%s\n' % (run, path, book, 'cr3.pocketbook.orientation=1\\n' if turned else '', more,
                                                                                    name, a, b, 'UI_KEEP_TURN=1 ' if turned else '', keep))


main(sys.argv[1], sys.argv[2:])
