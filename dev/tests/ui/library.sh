# books and other files for the scripts of the file manager (PREPARE="bash library.sh", in the folder of ext1)
B=~/PBDEV/bench/books; mkdir -p "Books/Фантастика/Лем/рисунки" "Books/Пустая" "Books/Разное"
cp $B/cr3-test-pictures.epub $B/solovki.epub $B/pg1342.epub $B/lab.fb2 Books/; cp $B/lab.epub "Books/Фантастика/Солярис.epub"
cp $B/note-star.epub "Books/Фантастика/Лем/Непобедимый.epub"; echo x > "Books/Фантастика/Лем/рисунки/обложка.jpg"; echo t > "Books/Фантастика/опись.txt"; echo h > "Books/Фантастика/.скрытый"
for i in $(seq 1 30); do sed "s/<book-title>[^<]*/<book-title>Книга номер $i/" $B/f-star-id-on-p.fb2 > "Books/Разное/kniga$i.fb2"; done
echo notes > Books/заметки.txt
# books in archives (the folder Zip): one book, an EPUB in a ZIP, several books
mkdir -p Zip; python3 -I - Zip $B <<'PY'
import sys, zipfile
out, books = sys.argv[1:3]
def make(name, files):
    with zipfile.ZipFile(out + '/' + name, 'w', zipfile.ZIP_DEFLATED) as z:
        for inner, f in files: z.write(books + '/' + f, inner)
make('a one.fb2.zip', [('lab.fb2', 'lab.fb2')])
make('b epub.zip', [('solovki.epub', 'solovki.epub')])
make('c several.zip', [('first.fb2', 'f-star-id-on-p.fb2'), ('second/lab.fb2', 'lab.fb2')])
PY
# PAPER=1: an EPUB with the pages of a paper book: i, ii, then 1 to 62, a page in every second paragraph
[ -n "$PAPER" ] && python3 -I - Books/paper.epub <<'PY'
import sys, zipfile
text = 'The keeper of the lighthouse wrote down the weather every evening before he lit the lamp. ' * 6
chapters, pages, n = [], [], 0
for c in range(4):
    body = '<h1>Chapter %d</h1>' % (c + 1)
    for p in range(31):
        if p % 2 == 0:
            n += 1; label = ('i', 'ii')[n - 1] if n < 3 else str(n - 2)
            pages.append((label, 'c%d.xhtml#p%d' % (c, n)))
            body += '<p><a id="p%d"></a>[%s] %s</p>' % (n, label, text)
        else:
            body += '<p>%s</p>' % text
    chapters.append('<html xmlns="http://www.w3.org/1999/xhtml"><head><title>c</title></head><body>%s</body></html>' % body)
with zipfile.ZipFile(sys.argv[1], 'w', zipfile.ZIP_DEFLATED) as z:
    z.writestr('mimetype', 'application/epub+zip', zipfile.ZIP_STORED)
    z.writestr('META-INF/container.xml', '<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles><rootfile full-path="c.opf" media-type="application/oebps-package+xml"/></rootfiles></container>')
    z.writestr('c.opf', '<package xmlns="http://www.idpf.org/2007/opf" version="2.0" unique-identifier="i"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:title>Paper pages</dc:title><dc:creator>Test Keeper</dc:creator><dc:identifier id="i">paper</dc:identifier><dc:language>en</dc:language></metadata><manifest><item id="ncx" href="toc.ncx" media-type="application/x-dtbncx+xml"/>'
        + ''.join('<item id="c%d" href="c%d.xhtml" media-type="application/xhtml+xml"/>' % (c, c) for c in range(4)) + '</manifest><spine toc="ncx">' + ''.join('<itemref idref="c%d"/>' % c for c in range(4)) + '</spine></package>')
    z.writestr('toc.ncx', '<ncx xmlns="http://www.daisy.org/z3986/2005/ncx/" version="2005-1"><navMap>' + ''.join('<navPoint id="n%d"><navLabel><text>Chapter %d</text></navLabel><content src="c%d.xhtml"/></navPoint>' % (c, c + 1, c) for c in range(4))
        + '</navMap><pageList>' + ''.join('<pageTarget id="t%d" type="normal"><navLabel><text>%s</text></navLabel><content src="%s"/></pageTarget>' % (i, l, h) for i, (l, h) in enumerate(pages)) + '</pageList></ncx>')
    for c in range(4): z.writestr('c%d.xhtml' % c, chapters[c])
PY
# QUOTES=1: a history with citations: 34 books read later without any, then three with them, one of which is gone
[ -n "$QUOTES" ] && mkdir -p system/state/cr3 cr3_notes && echo "lost before" > cr3_notes/cr3-test-pictures.epub.bmk.txt && python3 -I - <<'PY'
import os
def mark(kind, percent, start, head='', text='', comment='', stamp=0):
    return ('<bookmark type="%s" percent="%s%%" timestamp="%d" shortcut="0" page="0"><start-point>%s</start-point><end-point>%s</end-point>'
            '<header-text>%s</header-text><selection-text>%s</selection-text><comment-text>%s</comment-text></bookmark>'
            % (kind, percent, stamp, start, start, head, text, comment))
def book(name, title, author, marks, stamp, size=None):
    if size is None: size = os.path.getsize('Books/' + name)
    return ('<file><file-info><doc-title>%s</doc-title><doc-author>%s</doc-author><doc-series></doc-series><doc-filename>%s</doc-filename>'
            '<doc-filepath>/mnt/ext1/Books/</doc-filepath><doc-filesize>%d</doc-filesize><doc-dom-version>20240114</doc-dom-version></file-info>'
            '<bookmark-list>%s%s</bookmark-list></file>' % (title, author, name, size, mark('lastpos', '1.00', '/FictionBook/body', stamp=stamp), marks))
out = [book('b%d.fb2' % i, 'Без цитат %d' % i, 'Никто', '', 1790000000 - i, 1000 + i) for i in range(34)]
long = 'Конец цитаты виден только на втором экране. ' * 90
out.append(book('lab.fb2', 'Лабораторная книга', 'Анна Маячная', mark('comment', '1.20', '/FictionBook/body/section[1]/section[1]/p[2]/text()[1].0', 'Глава 1', 'На по имя же образ я вид город.')
    + mark('comment', '55.00', '/FictionBook/body/none[7]', 'Глава 5', long, 'моя заметка'), 1780000003))
out.append(book('solovki.epub', 'Соловки', 'Юрий Бродский', mark('comment', '30.00', '/body/none[9]', 'Часть вторая', 'Место этой цитаты берётся по проценту.'), 1780000002))
out.append(book('gone.fb2', 'Стёртая книга', 'Виктор Ремизов', mark('comment', '12.34', '/FictionBook/body/section[1]', 'Глава 2', 'Книги уже нет, а цитата осталась.')
    + mark('comment', '50.00', '/FictionBook/body/section[2]', 'Глава 3', 'Вторая цитата стёртой книги.'), 1780000001, 777))
open('system/state/cr3/.cr3hist', 'w', encoding='utf-8-sig').write('<?xml version="1.0" encoding="utf-8"?>\n<FictionBookMarks>\n' + '\n'.join(out) + '\n</FictionBookMarks>\n')
PY
# SCAN=1: a "scanned" PDF of 6 pages: the wide margin at the left on odd pages, at the right on even ones
[ -n "$SCAN" ] && python3 -I - Books/scan.pdf <<'PY'
import sys
objs, kids = [], []
def add(s): objs.append(s); return len(objs)
add('<< /Type /Catalog /Pages 2 0 R >>'); add(None); font = add('<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>')
for n in range(1, 7):
    left = 150 if n % 2 else 40
    text = 'BT /F1 22 Tf %d 790 Td (PAGE %d) Tj ET\n' % (left + 150, n)
    text += ''.join('BT /F1 13 Tf %d %d Td (%02d the keeper of the lighthouse wrote down the weather every) Tj ET\n' % (left, 750 - 18 * i, i + 1) for i in range(39))
    c = add('<< /Length %d >>\nstream\n%s\nendstream' % (len(text), text))
    kids.append(add('<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595 842] /Contents %d 0 R /Resources << /Font << /F1 %d 0 R >> >> >>' % (c, font)))
objs[1] = '<< /Type /Pages /Count %d /Kids [%s] >>' % (len(kids), ' '.join('%d 0 R' % k for k in kids))
out, at = b'%PDF-1.4\n', []
for i, o in enumerate(objs): at.append(len(out)); out += ('%d 0 obj\n%s\nendobj\n' % (i + 1, o)).encode()
x = len(out); out += ('xref\n0 %d\n0000000000 65535 f \n' % (len(objs) + 1)).encode() + b''.join(b'%010d 00000 n \n' % a for a in at)
open(sys.argv[1], 'wb').write(out + ('trailer << /Size %d /Root 1 0 R >>\nstartxref\n%d\n%%%%EOF\n' % (len(objs) + 1, x)).encode())
PY
# FWLIB=1: the library of the firmware with the title of a PDF, which the manager does not read from the file
[ -n "$FWLIB" ] && mkdir -p system/explorer-3 && printf '%%PDF-1.4\n' > Zip/scan0001.pdf && python3 -I - system/explorer-3/explorer-3.db <<'PY'
import sqlite3, sys
c = sqlite3.connect(sys.argv[1])
c.executescript("""CREATE TABLE folders(id INTEGER PRIMARY KEY, storageid INTEGER, name TEXT);
CREATE TABLE books_impl(id INTEGER PRIMARY KEY, title TEXT, author TEXT);
CREATE TABLE files(id INTEGER PRIMARY KEY, storageid INTEGER, folder_id INTEGER, book_id INTEGER, filename TEXT);
CREATE TABLE profiles(id INTEGER PRIMARY KEY, name TEXT); INSERT INTO profiles VALUES (1, 'default');
CREATE TABLE books_settings(bookid INTEGER, profileid INTEGER, position TEXT, position_ts INTEGER, cpage INTEGER, npage INTEGER, opentime INTEGER,
 completed INTEGER, completed_ts INTEGER, favorite INTEGER, favorite_ts INTEGER, custom TEXT, PRIMARY KEY(bookid, profileid));
INSERT INTO folders VALUES (1, 1, '/mnt/ext1/Zip'); INSERT INTO books_impl VALUES (1, 'Левиафан', 'Томас Гоббс'); INSERT INTO files VALUES (1, 1, 1, 1, 'scan0001.pdf');""")
c.commit()
PY
true
