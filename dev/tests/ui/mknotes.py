"""FB2 books that mark their notes in different ways (a tester: in some books a tap on the number jumped to the end).
   mknotes.py FOLDER     every kind as NAME.fb2 and as NAME.fb2.zip; the first paragraph begins with the link to the note.
   mknotes.py --names    the names: those of "no-..." are links that are no notes."""
import sys, zipfile
TEXT = 'обычный текст абзаца после ссылки, он занимает на экране читалки немногим больше одной строки.'
NOTE = 'Короткая сноска о том, откуда взята эта цитата.'
def body(name, *notes): return '<body%s>%s</body>' % (name and ' name="%s"' % name, ''.join(notes))
def sec(n, text=NOTE, title=True): return '<section id="n%d">%s<p>%s</p></section>' % (n, '<title><p>%d</p></title>' % n if title else '', text)
T = ' type="note"'
# name: (the attributes of the link, its mark, what follows the text, what stands in the last chapter)
KINDS = {
    'usual': (T, '[1]', body('notes', sec(1), sec(2)), ''),
    'id-in-title': (T, '[1]', body('notes', *['<section><title><p id="n%d">%d</p></title><p>%s</p></section>' % (n, n, NOTE) for n in (1, 2)]), ''),
    'id-in-title-plain': ('', '1', body('', *['<section><title><p id="n%d">%d</p></title><p>%s</p></section>' % (n, n, NOTE) for n in (1, 2)]), ''),
    'id-on-title': (T, '[1]', body('notes', *['<section><title id="n%d"><p>%d</p></title><p>%s</p></section>' % (n, n, NOTE) for n in (1, 2)]), ''),
    'body-no-name': ('', '[1]', body('', sec(1), sec(2)), ''),
    'body-russian': (T, '[1]', body('Примечания', sec(1), sec(2)), ''),
    'body-capital': ('', 'прим.', body('Notes', sec(1), sec(2)), ''),
    'chapter-sections': (T, '[1]', '', '<section><title><p>Примечания</p></title>%s%s</section>' % (sec(1), sec(2))),
    'chapter-paragraphs': ('', '[1]', '', '<section><title><p>Примечания</p></title><p id="n1">[1] %s</p><p id="n2">[2] %s</p></section>' % (NOTE, NOTE)),
    'raised-sign': ('', '\u00b9', body('', sec(1), sec(2)), ''),
    'raised-no-number': ('', '<sup>1</sup>', body('', sec(1, title=False), sec(2, title=False)), ''),
    'plain-number': ('', '1', body('', sec(1), sec(2)), ''),
    'year-first': ('', '1', body('', sec(1, '1941 год, первое издание книги.'), sec(2)), ''),
    'word-type': (T, 'прим.', body('', sec(1), sec(2)), ''),
    'letter': (T, '[a]', body('', sec(1, title=False), sec(2)), ''),
    'number-paragraph': ('', '[1]', body('', *['<section><p id="n%d">%d</p><p>%s</p></section>' % (n, n, NOTE) for n in (1, 2)]), ''),
    'star': ('', '*', body('', sec(1, title=False), sec(2)), ''),
    'no-chapter': ('', '3', '', '<section id="n1"><title><p>Глава третья</p></title>%s</section>' % ('<p>%s</p>' % TEXT * 60)),
    'no-word': ('', 'Заключение', '', '<section id="n1"><title><p>Заключение</p></title><p>%s</p></section>' % TEXT),
}
if sys.argv[1] == '--names':
    print('\n'.join(KINDS)); sys.exit()
for name, (kind, mark, after, last) in KINDS.items():
    fb = ('<?xml version="1.0" encoding="utf-8"?><FictionBook xmlns="http://www.gribuser.ru/xml/fictionbook/2.0" xmlns:l="http://www.w3.org/1999/xlink">'
          '<description><title-info><book-title>%s</book-title><lang>ru</lang></title-info></description><body><section><title><p>Глава</p></title>' % name)
    fb += '<p><a l:href="#n1"%s>%s</a> %s</p>' % (kind, mark, TEXT) + ('<p>%s</p>' % TEXT) * 40
    fb += '<p>Ещё одна ссылка<a l:href="#n2"%s>%s</a> %s</p>' % (kind, mark.replace('1', '2').replace('\u00b9', '\u00b2'), TEXT) if after or 'n2' in last else ''
    fb += '</section>' + last + '</body>' + after + '</FictionBook>'
    open('%s/%s.fb2' % (sys.argv[1], name), 'w', encoding='utf-8').write(fb)
    with zipfile.ZipFile('%s/%s.fb2.zip' % (sys.argv[1], name), 'w', zipfile.ZIP_DEFLATED) as z:
        z.writestr(name + '.fb2', fb)
