# Test books for right-to-left reading: Arabic, Hebrew, Persian; texts are public (UDHR article 1, Genesis 1, proverbs)
import sys, zipfile, os
out = sys.argv[1]
AR = 'يولد جميع الناس أحرارًا متساوين في الكرامة والحقوق. وقد وهبوا عقلاً وضميرًا وعليهم أن يعامل بعضهم بعضًا بروح الإخاء.'
HE = 'כל בני האדם נולדו בני חורין ושווים בערכם ובזכויותיהם. כולם חוננו בתבונה ובמצפון, לפיכך חובה עליהם לנהוג איש ברעהו ברוח של אחווה.'
FA = 'تمام افراد بشر آزاد به دنیا می‌آیند و از لحاظ حیثیت و حقوق با هم برابرند. همه دارای عقل و وجدان می‌باشند و باید نسبت به یکدیگر با روح برادری رفتار کنند.'
AR_V = 'اَلْعِلْمُ نُورٌ. اُطْلُبُوا الْعِلْمَ مِنَ الْمَهْدِ إِلَى اللَّحْدِ.'
HE_V = 'בְּרֵאשִׁית בָּרָא אֱלֹהִים אֵת הַשָּׁמַיִם וְאֵת הָאָרֶץ׃ וְהָאָרֶץ הָיְתָה תֹהוּ וָבֹהוּ וְחֹשֶׁךְ עַל־פְּנֵי תְהוֹם׃'
def body(lang, title, text, vow, word_ch, word_note, extra):
    p = lambda s: '<p>%s</p>' % s
    b = ['<h1>%s</h1>' % title]
    b.append(p(text))                                           # plain paragraph
    b.append(p(vow))                                            # vowel marks over and under letters
    b.append(p(text + ' <b>%s</b> <i>%s</i> ' % (text.split('.')[0], text.split('.')[0]) + text))  # bold, italic, a long justified paragraph
    b.append(p(text.split('.')[0] + ' CoolReader 3 (PocketBook InkPad 4, 2026) ' + text.split('.')[1] + '.'))  # Latin words and numbers inside
    b.append(p('The English sentence has %s inside it, then goes on.' % text.split('.')[0]))  # RTL inside LTR
    b.append(p(text.split('.')[0] + '<a href="#n1">[1]</a>. ' + text))      # a note
    b.append('<ul>' + ''.join('<li>%s</li>' % s for s in extra) + '</ul>')   # list: marks on the right
    b.append('<ol>' + ''.join('<li>%s</li>' % s for s in extra) + '</ol>')
    b.append('<table border="1"><tr><th>%s</th><th>2026</th></tr><tr><td>%s</td><td>100%%</td></tr></table>' % (extra[0], extra[1]))
    b.append(p('«%s» (%s) — %s? %s!' % (extra[0], extra[1], extra[2], extra[0])))          # quotes, brackets, punctuation
    for i in range(12): b.append(p(text + ' ' + text))                                     # pages to leaf
    b.append('<h2>%s</h2>' % word_ch + '<p id="n1">1. %s %s</p>' % (word_note, text.split('.')[0]))
    return ''.join(b)
BOOKS = {
 'ar': ('كتاب تجريبي', AR, AR_V, 'الهوامش', 'هامش:', ['السلام عليكم', 'لا بأس', 'شكرًا جزيلاً', 'الإسكندرية ٢٠٢٦']),
 'he': ('ספר לבדיקה', HE, HE_V, 'הערות', 'הערה:', ['שלום עולם', 'תודה רבה', 'בוקר טוב', 'ירושלים 2026']),
 'fa': ('کتاب آزمایشی', FA, AR_V, 'پانویس‌ها', 'پانویس:', ['سلام دنیا', 'خیلی ممنون', 'صبح بخیر', 'تهران ۱۴۰۵']),
}
for lang, (title, text, vow, ch, note, extra) in BOOKS.items():
    z = zipfile.ZipFile(os.path.join(out, 'rtl-%s.epub' % lang), 'w', zipfile.ZIP_DEFLATED)
    z.writestr('mimetype', 'application/epub+zip', zipfile.ZIP_STORED)
    z.writestr('META-INF/container.xml', '<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles><rootfile full-path="c.opf" media-type="application/oebps-package+xml"/></rootfiles></container>')
    z.writestr('c.opf', '<package version="3.0" unique-identifier="id" xmlns="http://www.idpf.org/2007/opf"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:title>%s</dc:title><dc:language>%s</dc:language><dc:identifier id="id">rtl-%s</dc:identifier></metadata><manifest><item id="t" href="t.xhtml" media-type="application/xhtml+xml"/></manifest><spine page-progression-direction="rtl"><itemref idref="t"/></spine></package>' % (title, lang, lang))
    z.writestr('t.xhtml', '<html xmlns="http://www.w3.org/1999/xhtml" lang="%s" dir="rtl"><head><title>%s</title></head><body>%s</body></html>' % (lang, title, body(lang, title, text, vow, ch, note, extra)))
    z.close()
# FB2: three languages in one book, no direction marks at all (the engine must tell by the letters)
sec = ''.join('<section><title><p>%s</p></title>%s</section>' % (t, ''.join('<p>%s</p>' % s for s in [x, v, x + ' CoolReader 3, 2026. ' + x] + [x + ' ' + x] * 8)) for (t, x, v, c, n, e) in BOOKS.values())
open(os.path.join(out, 'rtl-mixed.fb2'), 'w', encoding='utf-8').write('<?xml version="1.0" encoding="utf-8"?>\n<FictionBook xmlns="http://www.gribuser.ru/xml/fictionbook/2.0"><description><title-info><book-title>RTL: Arabic, Hebrew, Persian</book-title><lang>ar</lang></title-info></description><body>%s<section><title><p>Русский и English</p></title><p>Русский текст, в котором есть %s и %s, а потом снова русский.</p></section></body></FictionBook>' % (sec, 'שלום עולם', 'السلام عليكم'))
