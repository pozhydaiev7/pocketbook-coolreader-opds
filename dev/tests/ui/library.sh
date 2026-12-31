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
