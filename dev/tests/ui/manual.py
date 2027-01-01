# The pictures of the user manuals (data/common/system/share/cr3/manual): the program itself is photographed in the
# emulator, in the language of the manual, and the pictures are put into the FB2 under their old names.
#   python3 -I manual.py samples ru|uk FOLDER     the book, the dictionary and the texts of the firmware for the emulator
#   python -I manual.py put SHOTS_FOLDER          (needs Pillow) SHOTS_FOLDER/ru, /uk: the pictures cut out and put in
# dev/tests/ui/manual.sh does the first part and the photographs.
import base64, io, os, re, struct, sys

TEXT = {
 'ru': dict(author=('Анна', 'Маячная'), title='Записки смотрителя', more=['Дневник паромщика', 'Лето на косе'], chapters=['Остров', 'Лампа', 'Туман', 'Гости', 'Зима', 'Письмо'],
  note='Примечание: сто двадцать восемь ступеней, если считать порог.', link='как устроена лампа', dict='Толковый словарь',
  p=['Маяк стоит на северном краю острова, и от крыльца до воды ровно сорок шагов. Каждое утро смотритель считает их заново, словно остров мог за ночь стать меньше.',
     'Лестница внутри башни узкая и крутая{note}. Наверху всегда ветрено, даже если внизу не шевелится ни одна травинка.',
     'Вечером он зажигает лампу и записывает в журнал погоду: ветер, волну, видимость. Почерк у него мелкий, и к весне журнал заполняется почти целиком.',
     'Осенью приходит туман. Тогда лампы мало, и смотритель каждые две минуты звонит в колокол, пока на той стороне пролива не ответит паром.',
     'Раз в месяц лодка привозит керосин, хлеб и письма. Письма он читает не сразу: сначала ставит чайник, потом протирает стёкла, и только потом садится к окну.',
     'О том, {link}, рассказано в следующей главе. Здесь довольно сказать, что она старше самой башни и ни разу не гасла.'],
  words=[('башня', 'высокое узкое сооружение. Башня маяка видна с моря за много миль.'), ('берег', 'край суши у воды.'), ('ветер', 'движение потока воздуха.'), ('волна', 'водяной вал, который поднимает ветер.'),
         ('журнал', 'книга для ежедневных записей.'), ('колокол', 'литой сосуд с языком внутри, который звучит при ударе.'), ('лампа', 'прибор для освещения. Лампа маяка собирает свет линзами.'), ('маяк', 'башня с сигнальным огнём на берегу или на острове.'),
         ('остров', 'часть суши, со всех сторон окружённая водой. Остров может быть и речным.'), ('пролив', 'узкая полоса воды между двумя берегами.'), ('смотритель', 'тот, кому поручено следить за чем-нибудь.'), ('туман', 'мелкие капли воды в воздухе, от которых не видно дали.')]),
 'uk': dict(author=('Ганна', 'Маякова'), title='Нотатки доглядача', more=['Літо на косі', 'Щоденник поромника'], chapters=['Острів', 'Лампа', 'Туман', 'Гості', 'Зима', 'Лист'],
  note='Примітка: сто двадцять вісім сходинок, якщо рахувати поріг.', link='як влаштована лампа', dict='Тлумачний словник',
  p=['Маяк стоїть на північному краю острова, і від ґанку до води рівно сорок кроків. Щоранку доглядач рахує їх наново, ніби острів міг за ніч стати меншим.',
     'Сходи всередині вежі вузькі й круті{note}. Нагорі завжди вітряно, навіть якщо внизу не ворухнеться жодна травинка.',
     'Увечері він запалює лампу й записує до журналу погоду: вітер, хвилю, видимість. Почерк у нього дрібний, і до весни журнал заповнюється майже весь.',
     'Восени приходить туман. Тоді лампи замало, і доглядач щодві хвилини дзвонить у дзвін, доки на тому боці протоки не відповість пором.',
     'Раз на місяць човен привозить гас, хліб і листи. Листи він читає не одразу: спершу ставить чайник, потім протирає скло і лише тоді сідає до вікна.',
     'Про те, {link}, розказано в наступному розділі. Тут досить сказати, що вона старша за саму вежу й жодного разу не згасала.'],
  words=[('берег', 'край суходолу біля води.'), ('вежа', 'висока вузька споруда. Вежу маяка видно з моря за багато миль.'), ('вітер', 'рух потоку повітря.'), ('дзвін', 'литий сигнальний інструмент, що звучить від удару.'),
         ('доглядач', 'той, кому доручено наглядати за чимось.'), ('журнал', 'книга для щоденних записів.'), ('лампа', 'прилад для освітлення. Лампа маяка збирає світло лінзами.'), ('маяк', 'вежа із сигнальним вогнем на березі або на острові.'),
         ('острів', 'частина суходолу, з усіх боків оточена водою. Острів може бути й річковим.'), ('протока', 'вузька смуга води між двома берегами.'), ('туман', 'дрібні краплі води в повітрі, крізь які не видно далечі.'), ('хвиля', 'водяний вал, який здіймає вітер.')]),
}
FIRMWARE = {
 'ru': '@Dictionary=Словарь|@Search=Поиск|@Settings=Настройки|@Contents=Содержание|@KA_none=(нет действия)|@KA_menu=Меню чтения|@KA_prev=Предыдущая страница|@KA_next=Следующая страница|@KA_srch=Поиск|@KA_dict=Словарь|@KA_cnts=Содержание|@KA_exit=Закрыть книгу|@KA_conf=Настройки|@KA_mmnu=Главное меню|@Key_back=Назад|@Key_left=Влево|@Key_right=Вправо|@Key_prev=Предыдущая|@Key_next=Следующая|@Key_ok=OK|@Key_up=Вверх|@Key_down=Вниз|@Key_menu=Меню|@Key_plus=Плюс|@Key_minus=Минус',
 'uk': '@Dictionary=Словник|@Search=Пошук|@Settings=Налаштування|@Contents=Зміст|@KA_none=(немає дії)|@KA_menu=Меню читання|@KA_prev=Попередня сторінка|@KA_next=Наступна сторінка|@KA_srch=Пошук|@KA_dict=Словник|@KA_cnts=Зміст|@KA_exit=Закрити книгу|@KA_conf=Налаштування|@KA_mmnu=Головне меню|@Key_back=Назад|@Key_left=Ліворуч|@Key_right=Праворуч|@Key_prev=Попередня|@Key_next=Наступна|@Key_ok=OK|@Key_up=Вгору|@Key_down=Вниз|@Key_menu=Меню|@Key_plus=Плюс|@Key_minus=Мінус',
}

def samples(lang, out):
    t = TEXT[lang]
    os.makedirs(out + '/Books', exist_ok=True); os.makedirs(out + '/system/dictionaries', exist_ok=True)
    body = ''
    for c, name in enumerate(t['chapters']):
        body += '<section id="c%d"><title><p>%s</p></title>' % (c, name)
        for k in range(18):
            p = t['p'][(k + c) % 6]
            p = p.replace('{note}', '<a l:href="#n1" type="note">[1]</a>').replace('{link}', '<a l:href="#c%d">%s</a>' % ((c + 1) % 6, t['link']))
            body += '<p>%s</p>' % p
        body += '</section>'
    fb = ('<?xml version="1.0" encoding="utf-8"?>\n<FictionBook xmlns="http://www.gribuser.ru/xml/fictionbook/2.0" xmlns:l="http://www.w3.org/1999/xlink"><description><title-info><genre>prose</genre><author><first-name>%s</first-name><last-name>%s</last-name></author><book-title>%s</book-title><lang>%s</lang></title-info></description><body>%s</body><body name="notes"><section id="n1"><title><p>1</p></title><p>%s</p></section></body></FictionBook>'
          % (t['author'][0], t['author'][1], t['title'], lang, body, t['note']))
    open(out + '/Books/notes.fb2', 'w', encoding='utf-8').write(fb)
    for k, title in enumerate(t['more']):     # for the list of the recent books
        open(out + '/Books/more%d.fb2' % k, 'w', encoding='utf-8').write(fb.replace(t['title'], title))
    data, idx = b'', b''
    for word, text in sorted(t['words'], key=lambda x: x[0].encode()):
        b = text.encode(); idx += word.encode() + b'\0' + struct.pack('>II', len(data), len(b)); data += b
    base = out + '/system/dictionaries/words'
    open(base + '.dict', 'wb').write(data); open(base + '.idx', 'wb').write(idx)
    open(base + '.ifo', 'w', encoding='utf-8').write("StarDict's dict ifo file\nversion=2.4.2\nwordcount=%d\nidxfilesize=%d\nbookname=%s\nsametypesequence=m\n" % (len(t['words']), len(idx), t['dict']))
    open(out + '/firmware.txt', 'w', encoding='utf-8').write(FIRMWARE[lang].replace('|', '\n') + '\n')

# ---- the pictures cut out: name in the FB2 (Russian, Ukrainian), the photograph, what to do with it
W = 1404
WINDOWS = [('i_013', 'i_018', 'contents'), ('i_015', 'i_020', 'bookmarks'), ('i_022', 'i_028', 'settings'), ('i_025', 'i_031', 'font'),
           ('i_027', 'i_032', 'format'), ('i_028', 'i_033', 'page_settings'), ('i_029', 'i_034', 'margins'), ('i_030', 'i_035', 'display'), ('i_030a', 'i_035a', 'paperlist'),
           ('i_031', 'i_036', 'control'), ('i_032', 'i_037', 'tapzones'), ('i_033', 'i_038', 'styles'), ('i_036', 'i_041', 'mainmenu'),
           ('i_037', 'i_042', 'recent'), ('i_039', 'i_044', 'cites'), ('i_047', 'i_057', 'info'), ('i_048', 'i_056', 'keys'), ('i_049', 'i_055', 'manual'),
           (None, 'i_024a', 'dictlist')]
PARTS = [('i_002', 'i_005', 'fontsize', (0, 0, W, 84)), ('i_004', 'i_008', 'page', (0, 0, W, 34)), ('i_008', 'i_012', 'menu', (0, 0, W, 102)),
         ('i_009', None, 'menu', (0, 1500, W, 1770)), ('i_018', 'i_023', 'dict', (0, 640, W, 1700)), ('i_019', 'i_024', 'dict', (0, 1062, W, 1196)),
         (None, 'i_023a', 'article', (0, 1062, W, 1600)), ('i_041', 'i_046', 'cite', 'page'), ('i_042', 'i_047', 'cite', (0, 1770, W, 1872)),
         ('i_007', 'i_011', 'links', None), (None, 'i_051', 'links', None)]
# the pictures of the buttons within the text: the places of the bar of the quote and of the reading menu
ICONS = [('i_043', 'i_050', 'cite', 1275, 1822), ('i_044', 'i_049', 'cite', 135, 1822), ('i_045', None, 'cite', 1275, 1822), ('i_046', None, 'cite', 135, 1822),
         (None, 'i_048', 'cite', 285, 1822), (None, 'i_048a', 'cite', 435, 1822), (None, 'i_048b', 'cite', 585, 1822), (None, 'i_048c', 'cite', 735, 1822),
         (None, 'i_048d', 'cite', 885, 1822), (None, 'i_053', 'menu', 494, 50)]

def put(shots):
    from PIL import Image
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
    folder = os.path.join(root, 'data', 'common', 'system', 'share', 'cr3', 'manual')
    def shot(lang, name):
        # (the grounds of the buttons of the skins are not quite white)
        return Image.open(os.path.join(shots, lang, name + '.pgm')).convert('L').point(lambda v: 255 if v > 240 else v)
    def bottom(im):
        box = im.point(lambda v: 255 if v < 200 else 0).getbbox()
        return min(im.height, box[3] + 14) if box else im.height
    def png(im):
        b = io.BytesIO(); im.convert('L').quantize(8).save(b, 'PNG', optimize=True)
        s = base64.b64encode(b.getvalue()).decode()
        return '\r\n'.join(s[i:i + 76] for i in range(0, len(s), 76))
    def replace(fb, name, im):
        body = png(im); m = re.search(r'(<binary[^>]*id="%s\.png"[^>]*>)(.*?)(</binary>)' % name, fb, re.S)
        if m:
            return fb[:m.start(2)] + body + fb[m.end(2):]
        at = fb.index('<binary')
        return fb[:at] + '<binary id="%s.png" content-type="image/png">%s</binary>\r\n ' % (name, body) + fb[at:]
    def fit(im, width=750):
        return im.resize((width, max(1, im.height * width // im.width)), Image.LANCZOS)
    for k, lang in enumerate(('ru', 'uk')):
        path = os.path.join(folder, 'cr3-manual-%s.fb2' % lang)
        fb = open(path, encoding='utf-8', newline='').read()
        for e in WINDOWS:
            if e[k]:
                im = shot(lang, e[2]); fb = replace(fb, e[k], fit(im.crop((0, 0, W, min(bottom(im), 1500)))))
        for e in PARTS:
            if not e[k]:
                continue
            im = shot(lang, e[2])
            if e[3] == 'page':      # the text chosen and the bar, without the rest of the page between them
                wide = Image.new('L', (W, 852), 255); wide.paste(im.crop((0, 34, W, 760)), (0, 0)); wide.paste(im.crop((0, 1760, W, 1872)), (0, 740)); fb = replace(fb, e[k], fit(wide))
            elif e[3]:
                fb = replace(fb, e[k], fit(im.crop(e[3])))
            else:       # the bar of the links: in the corner of the page, shown alone in the middle
                bar = im.crop((0, 0, 484, 84)); wide = Image.new('L', (750, 84), 255); wide.paste(bar, (133, 0)); fb = replace(fb, e[k], wide)
                if e[1] == 'i_051':     # the short bar of some skins: without the arrow that moves it
                    wide = Image.new('L', (750, 84), 255); wide.paste(im.crop((0, 0, 248, 84)), (190, 0)); wide.paste(im.crop((370, 0, 484, 84)), (438, 0))
                    fb = replace(fb, 'i_052', wide)
        for e in ICONS:
            if e[k]:
                r = 34; fb = replace(fb, e[k], shot(lang, e[2]).crop((e[3] - r, e[4] - r, e[3] + r, e[4] + r)).resize((40, 40), Image.LANCZOS))
        # the classic reading menu: with words and without them
        skin = os.path.join(root, 'cr3gui', 'data', 'devices', 'pb360', 'skins')
        both = []
        for name in ('default/cr3_pb_quickmenu_%s.png' % lang, 'default/cr3_pb_quickmenu.png'):
            q = Image.open(os.path.join(skin, name)).convert('RGBA'); g = Image.new('RGBA', q.size, (255, 255, 255, 255)); g.alpha_composite(q)
            both.append(g.convert('L').resize((300, 300 * q.height // q.width), Image.LANCZOS))
        wide = Image.new('L', (750, both[0].height), 255); wide.paste(both[0], (50, 0)); wide.paste(both[1], (400, 0))
        fb = replace(fb, ('i_012', 'i_016')[k], wide)
        if lang == 'ru':    # the library of the firmware: its last row was the manual of one model
            m = re.search(r'<binary[^>]*id="i_052\.png"[^>]*>(.*?)</binary>', fb, re.S)
            im = Image.open(io.BytesIO(base64.b64decode(m.group(1)))).convert('L')
            if im.height > 260:
                fb = replace(fb, 'i_052', im.crop((0, 0, im.width, im.height * 135 // 166)))
            icons = dict((n, re.search(r'<binary[^>]*id="%s\.png"[^>]*>(.*?)</binary>' % n, fb, re.S).group(1)) for n in ('i_043', 'i_044'))
            path_en = os.path.join(folder, 'cr3-manual-en.fb2'); en = open(path_en, encoding='utf-8', newline='').read()
            for n in icons:     # the English manual has two of the pictures
                en = re.sub(r'(<binary[^>]*id="%s\.png"[^>]*>).*?(</binary>)' % n, lambda m: m.group(1) + icons[n] + m.group(2), en, flags=re.S)
            open(path_en, 'w', encoding='utf-8', newline='').write(en)
        # the menus of the firmware stood over old windows: the menu alone
        for name in ('i_021', 'i_043', 'i_045', 'i_039') if lang == 'uk' else ():
            m = re.search(r'<binary[^>]*id="%s\.png"[^>]*>(.*?)</binary>' % name, fb, re.S)
            im = Image.open(io.BytesIO(base64.b64decode(m.group(1)))).convert('L')
            dark = [x for x in range(im.width) if sum(1 for y in range(im.height) if im.getpixel((x, y)) < 90) > im.height * .3]
            rows = [y for y in range(im.height) if sum(1 for x in range(im.width) if im.getpixel((x, y)) < 90) > (dark[-1] - dark[0]) * .8]
            box = im.crop((dark[0] - 2, rows[0] - 2, dark[-1] + 3, rows[-1] + 3)); wide = Image.new('L', (im.width, box.height), 255)
            wide.paste(box, ((im.width - box.width) // 2, 0)); fb = replace(fb, name, wide)
        # pictures no text uses
        for name in re.findall(r'<binary[^>]*id="([^"]+)"', fb):
            if 'href="#%s"' % name not in fb:
                fb = re.sub(r'\s*<binary[^>]*id="%s"[^>]*>.*?</binary>' % re.escape(name), '', fb, flags=re.S); print(lang, 'not used, taken out:', name)
        open(path, 'w', encoding='utf-8', newline='').write(fb); print(path, len(fb))

if __name__ == '__main__':
    if sys.argv[1] == 'samples':
        samples(sys.argv[2], sys.argv[3])
    else:
        put(sys.argv[2])
