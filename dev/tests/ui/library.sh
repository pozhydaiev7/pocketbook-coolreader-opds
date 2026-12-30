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
