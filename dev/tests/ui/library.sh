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
# TEXTURES=1: pictures of the reader among the backgrounds of a page: a good one, one that is no picture, one too large
[ -n "$TEXTURES" ] && mkdir -p system/share/cr3/textures && python3 -I - system/share/cr3/textures <<'PY'
import struct, sys, zlib
def png(path, w, h, pixel):
    raw = b''.join(b'\0' + b''.join(bytes(pixel(x, y)) for x in range(w)) for y in range(h))
    part = lambda k, d: struct.pack('>I', len(d)) + k + d + struct.pack('>I', zlib.crc32(k + d))
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + part(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + part(b'IDAT', zlib.compress(raw)) + part(b'IEND', b''))
d = sys.argv[1]
png(d + '/Моя клетка.png', 64, 64, lambda x, y: (255, 200, 150) if (x < 32) != (y < 32) else (235, 235, 255))
open(d + '/broken.jpg', 'wb').write(b'\xff\xd8\xff\xe0 no picture')
png(d + '/long.png', 5000, 4, lambda x, y: (200, 200, 200))
# a photograph of a phone, 12 megapixels
rows = [b'\0' + bytes(v for x in range(4000) for v in (150 + (x // 250 + k) % 2 * 80, 190, 170)) for k in range(2)]
part = lambda k, b: struct.pack('>I', len(b)) + k + b + struct.pack('>I', zlib.crc32(k + b))
open(d + '/Фото с телефона.png', 'wb').write(b'\x89PNG\r\n\x1a\n' + part(b'IHDR', struct.pack('>IIBBBBB', 4000, 3000, 8, 2, 0, 0, 0)) + part(b'IDAT', zlib.compress(b''.join(rows[y // 250 % 2] for y in range(3000)), 1)) + part(b'IEND', b''))
PY
# TEXTURES=big: large pictures too (~/PBDEV/bench/textures; of your own: a JPG of 12 and one of 108 megapixels, a progressive one...)
[ "$TEXTURES" = big ] && cp ~/PBDEV/bench/textures/* system/share/cr3/textures/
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
# DICT=1: a StarDict dictionary with a long name; its words stand close to each other, for the list of the words
# DICT=2: the same words in a second one too
[ -n "$DICT" ] && mkdir -p system/dictionaries/long && python3 -I - system/dictionaries/long/test $DICT <<'PY'
import shutil, struct, sys
base = sys.argv[1]
words = ['чита%s' % e for e in ('бельный', 'емый', 'лка', 'льный', 'льня', 'нный', 'тель', 'тельница', 'тельский', 'ть', 'ться', 'ющий')]
words += ['слов%s' % e for e in ('арик', 'арный', 'арь', 'енский', 'есный', 'ечко', 'ник', 'но', 'о', 'облудие', 'оформа')] + ['маяк', 'маятник', 'маячить', 'маячный']
words += ['чу%s' % e for e in ('б', 'баться', 'вство', 'гун', 'дак', 'дачество', 'десный', 'дить', 'до', 'довище', 'жак', 'ждый', 'жой', 'лан', 'лок', 'ма', 'мичка', 'ткий', 'чело', 'шь')]
words.sort(key=lambda w: w.encode('utf-8'))
idx, text = b'', b''
for w in words:
    article = ('%s: статья словаря. ' % w + 'Толкование слова, примеры и пометы. ' * (30 if w == 'слово' else 3)).encode('utf-8')
    idx += w.encode('utf-8') + b'\0' + struct.pack('>II', len(text), len(article)); text += article
open(base + '.idx', 'wb').write(idx); open(base + '.dict', 'wb').write(text)
open(base + '.ifo', 'w', encoding='utf-8').write("StarDict's dict ifo file\nversion=2.4.2\nwordcount=%d\nidxfilesize=%d\n"
    'bookname=Большой толковый словарь русского языка (пробное издание)\nsametypesequence=m\n' % (len(words), len(idx)))
if sys.argv[2] == '2':
    for e in ('.idx', '.dict'): shutil.copy(base + e, base + '2' + e)
    open(base + '2.ifo', 'w', encoding='utf-8').write(open(base + '.ifo', encoding='utf-8').read().replace('bookname=', 'bookname=Второй: '))
PY
# NOTES=1: two books with notes. In the FB2 the book says what a note is; in the EPUB nothing does: a mark is known by its look.
# Every paragraph begins with its link: 1 a short note, 2 a long one, 3 a chapter (no note), 4 a word that leads to a note's text
[ -n "$NOTES" ] && python3 -I - Books <<'PY'
import sys, zipfile
text = 'обычный текст абзаца после ссылки, он занимает на экране читалки немногим больше одной строки.'
long = 'Длинная сноска не помещается внизу страницы: здесь рассказано, откуда взята цитата и кто её перевёл. ' * 25
fb = '<?xml version="1.0" encoding="utf-8"?><FictionBook xmlns="http://www.gribuser.ru/xml/fictionbook/2.0" xmlns:l="http://www.w3.org/1999/xlink">'
fb += '<description><title-info><book-title>Сноски</book-title><lang>ru</lang></title-info></description><body><section><title><p>Глава</p></title>'
for link, kind, mark in (('n1', ' type="note"', '[1]'), ('n2', ' type="note"', '[2]'), ('c2', '', '3'), ('n1', '', 'Примечание')):
    fb += '<p><a l:href="#%s"%s>%s</a> %s</p>' % (link, kind, mark, text)
fb += '</section><section id="c2"><title><p>Вторая глава</p></title>' + '<p>%s</p>' % text * 40 + '</section></body><body name="notes">'
fb += '<section id="n1"><title><p>1</p></title><p>Короткая <emphasis>сноска</emphasis> &amp; всё.</p></section><section id="n2"><title><p>2</p></title><p>%s</p><p>Второй абзац.</p></section></body></FictionBook>' % long
open(sys.argv[1] + '/notes.fb2', 'w', encoding='utf-8').write(fb)
head = '<html xmlns="http://www.w3.org/1999/xhtml" xmlns:epub="http://www.idpf.org/2007/ops"><head><title>c</title></head><body>%s</body></html>'
one = '<h1>Глава</h1>'
for link, mark in (('n.xhtml#n1', '<sup>1</sup>'), ('n.xhtml#n2', '[2]'), ('b.xhtml#c2', '3'), ('#here', '7')):
    one += '<p><a href="%s">%s</a> %s</p>' % (link, mark, text)
one += '<p id="here">%s</p>' % text
one += '<p><a epub:type="noteref" href="n.xhtml#n3">прим.</a> %s</p><p><a href="n.xhtml#all">Примечания</a> %s</p>' % (text, text)
with zipfile.ZipFile(sys.argv[1] + '/notes.epub', 'w', zipfile.ZIP_DEFLATED) as z:
    z.writestr('mimetype', 'application/epub+zip', zipfile.ZIP_STORED)
    z.writestr('META-INF/container.xml', '<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles><rootfile full-path="c.opf" media-type="application/oebps-package+xml"/></rootfiles></container>')
    z.writestr('c.opf', '<package xmlns="http://www.idpf.org/2007/opf" version="2.0" unique-identifier="i"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:title>Notes</dc:title><dc:identifier id="i">n</dc:identifier><dc:language>ru</dc:language></metadata><manifest>'
        + ''.join('<item id="%s" href="%s.xhtml" media-type="application/xhtml+xml"/>' % (c, c) for c in 'abn') + '</manifest><spine>' + ''.join('<itemref idref="%s"/>' % c for c in 'abn') + '</spine></package>')
    z.writestr('a.xhtml', head % one); z.writestr('b.xhtml', head % ('<h1 id="c2">Вторая глава</h1>' + '<p>%s</p>' % text * 40))
    z.writestr('n.xhtml', head % ('<p><a id="n1" href="a.xhtml">1</a> Короткая сноска из EPUB.</p><p id="n2">[2]</p><p>%s</p>' % long
        + '<section epub:type="endnotes" id="all"><h2 id="h">Примечания</h2><aside epub:type="footnote" id="n3"><p>Сноска EPUB 3.</p></aside></section>'))
PY
# KINDS=1: FB2 books that mark their notes in nineteen ways (mknotes.py), each alone and in a ZIP
[ -n "$KINDS" ] && mkdir -p Books/kinds && python3 -I "$(dirname "$0")/mknotes.py" Books/kinds
# PDF2=1: a folder with two PDF files and a book alone
[ -n "$PDF2" ] && mkdir -p Books/Pdf && cp $B/mc.pdf Books/Pdf/ && cp $B/mc.pdf Books/Pdf/mc2.pdf && cp $B/lab.fb2 Books/Pdf/book.fb2 && { [ -z "$BIG" ] || cp $B/big.djvu Books/Pdf/; }
true
# OLDLOG=cut: the log of a run that did not end by itself; OLDLOG=large: one of more than two megabytes, ended well
[ "$OLDLOG" = cut ] && printf 'the first line of an old log\nthe last thing it did\n' > cr3log.log
[ "$OLDLOG" = large ] && { echo "the first line of an old log"; head -c 2200000 /dev/zero | tr '\0' 'x' | fold -w 100; echo; echo "Stopped logging"; } > cr3log.log
true
[ "$FAILS" = zipgone ] && python3 -I -c "import zipfile,sys; z=zipfile.ZipFile('Books/diag-elements.djvu.zip','w',zipfile.ZIP_DEFLATED); z.write(sys.argv[1],'diag-elements.djvu')" "$R/dev/pdfdjvu/samples/diag-elements.djvu"
true
