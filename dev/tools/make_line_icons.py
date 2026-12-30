"""The pictures of the skins in one hand: thin lines with round ends and corners on a grid of 24 x 24, as
the icon of the program (make_app_icon.py) and the file manager (cr3gui/src/pb_fmdraw.h). Several follow
the icons of Lucide (thirdparty/lucide, ISC).
  python -I dev/tools/make_line_icons.py <repository> [output folder]
Every picture a skin has gets a new one of the same name, size and kind (opaque or transparent), so the
layout of the skins stays. Needs Pillow; the labels of
the quick menu are set in Arial (Windows).
"""
import math, os, sys
from PIL import Image, ImageChops, ImageDraw, ImageFont

PICTURES = {
    'folder': 'M20 20 Q22 20 22 18 L22 8 Q22 6 20 6 L12.1 6 Q11 6 10.4 5.1 L9.6 3.9 Q9 3 7.9 3 L4 3 Q2 3 2 5 L2 18 Q2 20 4 20 L20 20',
    'folderplus': '@folder M12 10 L12 16 M9 13 L15 13',
    'home': 'M3 10.5 Q3 9.6 3.7 9 L10.7 3 Q12 2 13.3 3 L20.3 9 Q21 9.6 21 10.5 L21 19 Q21 21 19 21 L5 21 Q3 21 3 19 L3 10.5 M9 21 L9 14 Q9 13 10 13 L14 13 Q15 13 15 14 L15 21',
    'book': 'M4 19.5 L4 4.5 Q4 2 6.5 2 L19 2 Q20 2 20 3 L20 21 Q20 22 19 22 L6.5 22 Q4 22 4 19.5 Q4 17 6.5 17 L20 17',
    'file': 'M15 2 L6 2 Q4 2 4 4 L4 20 Q4 22 6 22 L18 22 Q20 22 20 20 L20 7 L15 2 M14 2 L14 6 Q14 8 16 8 L20 8',
    'open': 'M12 7 L12 21 M3 18 Q2 18 2 17 L2 4 Q2 3 3 3 L8 3 Q12 3 12 7 Q12 3 16 3 L21 3 Q22 3 22 4 L22 17 Q22 18 21 18 L15 18 Q12 18 12 21 Q12 18 9 18 L3 18',
    'storage': 'M7 2 L17 2 Q19 2 19 4 L19 20 Q19 22 17 22 L7 22 Q5 22 5 20 L5 4 Q5 2 7 2 M11 18.5 L13 18.5 M8 5.5 L16 5.5 L16 15 L8 15 L8 5.5',
    'server': 'M4 3 L20 3 Q22 3 22 5 L22 9 Q22 11 20 11 L4 11 Q2 11 2 9 L2 5 Q2 3 4 3 M4 13 L20 13 Q22 13 22 15 L22 19 Q22 21 20 21 L4 21 Q2 21 2 19 L2 15 Q2 13 4 13 M6 7 L6.1 7 M6 17 L6.1 17 M10 7 L16 7 M10 17 L16 17',
    'star': 'M12 2.8 L14.8 8.6 L21.2 9.5 L16.6 14 L17.7 20.3 L12 17.3 L6.3 20.3 L7.4 14 L2.8 9.5 L9.2 8.6 L12 2.8',
    'plus': 'M5 12 L19 12 M12 5 L12 19',
    'minus': 'M5 12 L19 12',
    'box': 'M5 3 L19 3 Q21 3 21 5 L21 19 Q21 21 19 21 L5 21 Q3 21 3 19 L3 5 Q3 3 5 3',
    'tick': '@box M7.5 12.3 L10.7 15.5 L16.8 8.8',
    'next': 'M9 5 L16 12 L9 19',
    'prev': 'M15 5 L8 12 L15 19',
    'copy': 'M10 8 L20 8 Q22 8 22 10 L22 20 Q22 22 20 22 L10 22 Q8 22 8 20 L8 10 Q8 8 10 8 M4 16 Q2 16 2 14 L2 4 Q2 2 4 2 L14 2 Q16 2 16 4',
    'move': 'M2 9 L2 5 Q2 3 4 3 L7.9 3 Q9 3 9.6 3.9 L10.4 5.1 Q11 6 12.1 6 L20 6 Q22 6 22 8 L22 18 Q22 20 20 20 L4 20 Q2 20 2 18 L2 17 M2 13 L12 13 M9 10 L12 13 L9 16',
    'trash': 'M3 6 L21 6 M19 6 L19 20 Q19 22 17 22 L7 22 Q5 22 5 20 L5 6 M8 6 L8 4 Q8 2 10 2 L14 2 Q16 2 16 4 L16 6 M10 11 L10 17 M14 11 L14 17',
    'all': 'M2 12.5 L6.5 17 L16 6.5 M12.5 16 L13.5 17 L22.5 7',
    'x': 'M6 6 L18 18 M18 6 L6 18',
    'check': 'M4 12.5 L9.5 18 L20 6.5',
    'bookmark': 'M17 3 Q19 3 19 5 L19 21 L12 17 L5 21 L5 5 Q5 3 7 3 L17 3',
    'toc': 'M3 5 L3.1 5 M3 12 L3.1 12 M3 19 L3.1 19 M8 5 L21 5 M8 12 L21 12 M8 19 L21 19',
    'search': 'C11 11 8 0 360 M21 21 L16.7 16.7',
    'rotate': 'M6 18 L4 18 Q2 18 2 16 L2 4 Q2 2 4 2 L10 2 Q12 2 12 4 L12 10 M8 13 L20.5 13 Q22.5 13 22.5 15 L22.5 20.5 Q22.5 22.5 20.5 22.5 L8 22.5 Q6 22.5 6 20.5 L6 15 Q6 13 8 13 M15.5 3 Q20 3 20 8.7 M17.2 6.2 L20 9 L22.8 6.2',
    'stats': 'M3 3 L3 19 Q3 21 5 21 L21 21 M8 17 L8 13 M13 17 L13 6 M18 17 L18 10',
    'cite': 'M22 13 L22 15 Q22 17 20 17 L7 17 L2 21.5 L2 5 Q2 3 4 3 L12 3 M20.4 2.6 Q21.6 3.8 20.4 5 L13.5 12 L10 13 L11 9.5 L18 2.6 Q19.2 1.6 20.4 2.6',
    'goto': 'M15 2 L6 2 Q4 2 4 4 L4 20 Q4 22 6 22 L18 22 Q20 22 20 20 L20 7 L15 2 M8 14 L15.5 14 M12.5 11 L15.5 14 L12.5 17',
    'dict': '@book M8.5 13 L12 5.5 L15.5 13 M9.7 10.5 L14.3 10.5',
    'globe': 'C12 12 10 0 360 M2 12 L22 12 M12 2 Q6.5 7 6.5 12 Q6.5 17 12 22 Q17.5 17 17.5 12 Q17.5 7 12 2',
    'exit': 'M9 21 L5 21 Q3 21 3 19 L3 5 Q3 3 5 3 L9 3 M16 17 L21 12 L16 7 M21 12 L9 12',
    'gear': 'M4 6 L13 6 M18 6 L20 6 C15.5 6 2.5 0 360 M4 12 L6 12 M11 12 L20 12 C8.5 12 2.5 0 360 M4 18 L13 18 M18 18 L20 18 C15.5 18 2.5 0 360',
    'type': 'M4 7 L4 4 L20 4 L20 7 M12 4 L12 20 M9 20 L15 20',
    'page': '@file M8 13 L16 13 M8 17 L16 17',
    'hand': 'M12 3 Q14 3 14 5 L14 11 L17.5 12 Q20 12.7 20 15 L20 16 Q20 22 14 22 L12.5 22 Q10 22 8.5 20 L4.8 15.2 Q4 13.8 5.4 13 Q6.6 12.4 7.8 13.6 L10 15.5 L10 5 Q10 3 12 3',
    'wifi': 'M12 20 L12.1 20 M8.5 16.4 Q12 13.3 15.5 16.4 M5 12.9 Q12 6.9 19 12.9 M2 8.8 Q12 0.8 22 8.8',
    'sync': 'C12 12 9 200 330 C12 12 9 20 150 M20.5 3 L20.5 8 L15.5 8 M3.5 21 L3.5 16 L8.5 16',
    'info': 'C12 12 10 0 360 M12 16 L12 11.5 M12 8 L12.1 8',
    'save': 'M12 3 L12 15 M7 10.5 L12 15.5 L17 10.5 M3 16 L3 19 Q3 21 5 21 L19 21 Q21 21 21 19 L21 16',
    'kbd': 'M4 5 L20 5 Q22 5 22 7 L22 17 Q22 19 20 19 L4 19 Q2 19 2 17 L2 7 Q2 5 4 5 M6 9 L6.1 9 M10 9 L10.1 9 M14 9 L14.1 9 M18 9 L18.1 9 M6 12.5 L6.1 12.5 M10 12.5 L10.1 12.5 M14 12.5 L14.1 12.5 M18 12.5 L18.1 12.5 M7.5 15.8 L16.5 15.8',
    'swap': 'M8 3 L4 7 L8 11 M4 7 L20 7 M16 21 L20 17 L16 13 M20 17 L4 17',
    'fit': 'M8 3 L5 3 Q3 3 3 5 L3 8 M16 3 L19 3 Q21 3 21 5 L21 8 M8 21 L5 21 Q3 21 3 19 L3 16 M16 21 L19 21 Q21 21 21 19 L21 16',
    'back': 'M19 12 L5 12 M12 19 L5 12 L12 5',
    'fwd': 'M5 12 L19 12 M12 5 L19 12 L12 19',
    'up': 'M12 19 L12 5 M5 12 L12 5 L19 12',
    'down': 'M12 5 L12 19 M5 12 L12 19 L19 12',
    'cloud': 'M17.5 19 L7 19 Q2 18.5 2 14 Q2.3 9.8 6.5 9.3 Q8 4.5 12.5 4.8 Q16.8 5.2 17.6 10 Q22 10.3 22 14.5 Q21.8 18.7 17.5 19',
    'grid': 'M4 3 L9 3 Q10 3 10 4 L10 9 Q10 10 9 10 L4 10 Q3 10 3 9 L3 4 Q3 3 4 3 M15 3 L20 3 Q21 3 21 4 L21 9 Q21 10 20 10 L15 10 Q14 10 14 9 L14 4 Q14 3 15 3 M4 14 L9 14 Q10 14 10 15 L10 20 Q10 21 9 21 L4 21 Q3 21 3 20 L3 15 Q3 14 4 14 M15 14 L20 14 Q21 14 21 15 L21 20 Q21 21 20 21 L15 21 Q14 21 14 20 L14 15 Q14 14 15 14',
    'bookmarkplus': '@bookmark M12 6.5 L12 12.5 M9 9.5 L15 9.5',
    'bookmarktick': '@bookmark M8.5 9.3 L11 11.8 L15.5 6.8',
    'power': 'M12 2 L12 11 C12 13 8.5 -50 230',
    'hourglass': 'M5 2 L19 2 M5 22 L19 22 M7 2 L7 6 Q7 8 8.5 9.3 L12 12 L15.5 9.3 Q17 8 17 6 L17 2 M7 22 L7 18 Q7 16 8.5 14.7 L12 12 L15.5 14.7 Q17 16 17 18 L17 22',
    'scan': 'M7 3 L5 3 Q3 3 3 5 L3 7 M17 3 L19 3 Q21 3 21 5 L21 7 M7 21 L5 21 Q3 21 3 19 L3 17 M17 21 L19 21 Q21 21 21 19 L21 17 M8 8.5 L16 8.5 M8 12 L16 12 M8 15.5 L13 15.5',
    'clock': 'C12 12 9.5 0 360 M12 6.5 L12 12 L15.5 14',
    'para': 'M2 5 L13 5 M2 10 L13 10 M2 15 L13 15 M2 20 L8 20',
    'phrase': 'M4.5 7 L3 7 Q2 7 2 8 L2 16 Q2 17 3 17 L4.5 17 M10.5 7 L12 7 Q13 7 13 8 L13 16 Q13 17 12 17 L10.5 17 M5.5 12 L9.5 12',
    'paraplus': '@para M17 12 L23 12 M20 9 L20 15',
    'paraminus': '@para M17 12 L23 12',
    'paramove': '@para M20 4 L20 20 M17.5 6.5 L20 4 L22.5 6.5 M17.5 17.5 L20 20 L22.5 17.5',
    'phraseplus': '@phrase M17 12 L23 12 M20 9 L20 15',
    'phraseminus': '@phrase M17 12 L23 12',
    'image': 'M5 3 L19 3 Q21 3 21 5 L21 19 Q21 21 19 21 L5 21 Q3 21 3 19 L3 5 Q3 3 5 3 C8.7 8.7 1.8 0 360 M21 15 L17.5 11.5 L7.5 21',
    'sun': 'C12 12 4 0 360 M12 2 L12 4 M12 20 L12 22 M4.9 4.9 L6.3 6.3 M17.7 17.7 L19.1 19.1 M2 12 L4 12 M20 12 L22 12 M4.9 19.1 L6.3 17.7 M17.7 6.3 L19.1 4.9',
    'para-align': 'M4 5 L20 5 M4 10 L16 10 M4 15 L20 15 M4 20 L12 20',
}

def path_of(name):
    p = PICTURES[name]
    while '@' in p:
        i = p.index('@')
        j = (p + ' ').index(' ', i)
        p = p[:i] + PICTURES[p[i + 1:j]] + p[j:]
    return p

def cover(name, size, weight=1.0):
    """how much the lines cover every pixel: an image 'L' of size x size"""
    s = 8
    m = Image.new('L', (size * s, size * s), 0)
    d = ImageDraw.Draw(m)
    k = size * s / 24
    w = max(1.6, min(4.5, size * 1.6 / 24)) * s * weight
    def line(a, b):
        d.line([a, b], fill=255, width=int(round(w)))
        for p in (a, b):
            d.ellipse([p[0] - w / 2, p[1] - w / 2, p[0] + w / 2, p[1] + w / 2], fill=255)
    parts, i, at = path_of(name).split(' '), 0, (0, 0)
    while i < len(parts):
        kind, n = parts[i][0], {'M': 2, 'L': 2, 'Q': 4, 'C': 5}[parts[i][0]]
        v = [float(parts[i][1:])] + [float(z) for z in parts[i + 1:i + n]]
        i += n
        if kind == 'M':
            at = (v[0] * k, v[1] * k)
        elif kind == 'L':
            to = (v[0] * k, v[1] * k)
            line(at, to)
            at = to
        else:
            last = at if kind == 'Q' else None
            for step in range(0, 49):
                u = step / 48
                if kind == 'Q':
                    p = tuple(((1 - u) ** 2 * at[q] + 2 * u * (1 - u) * v[q] * k + u * u * v[2 + q] * k) for q in (0, 1))
                else:   # C: a part of a circle, x y radius from to (degrees, clockwise)
                    a = math.radians(v[3] + (v[4] - v[3]) * u)
                    p = ((v[0] + v[2] * math.cos(a)) * k, (v[1] + v[2] * math.sin(a)) * k)
                if last is not None:
                    line(last, p)
                last = p
            at = last
    return m.resize((size, size), Image.LANCZOS)

def font(size, bold=False):
    return ImageFont.truetype(r'C:\Windows\Fonts\%s.ttf' % ('arialbd' if bold else 'arial'), size)

class Sheet:
    """lines are gathered as cover, then given a colour over white, over black (a tap) or over nothing"""
    def __init__(self, w, h):
        self.w, self.h, self.m = w, h, Image.new('L', (w, h), 0)
    def icon(self, name, cx, cy, size, weight=1.0):
        c = cover(name, size, weight)
        part = Image.new('L', (self.w, self.h), 0)
        part.paste(c, (int(round(cx - size / 2)), int(round(cy - size / 2))))
        self.m = ImageChops.lighter(self.m, part)
        return self
    def text(self, cx, cy, s, size, bold=False):
        part = Image.new('L', (self.w, self.h), 0)
        ImageDraw.Draw(part).text((cx, cy), s, font=font(size, bold), fill=255, anchor='mm')
        self.m = ImageChops.lighter(self.m, part)
        return self
    def frame(self):
        s = 4
        b = Image.new('L', (self.w * s, self.h * s), 0)
        t = max(2, self.h // 40)
        ImageDraw.Draw(b).rounded_rectangle([t * s, t * s, (self.w - t) * s - 1, (self.h - t) * s - 1], self.h * s // 6, outline=255, width=t * s)
        self.m = ImageChops.lighter(self.m, b.resize((self.w, self.h), Image.LANCZOS))
        return self
    def opaque(self, level=0):
        """level: the gray of the lines, on white"""
        return self.m.point(lambda v: 255 - v * (255 - level) // 255)
    def clear(self, level=0):
        im = Image.new('RGBA', (self.w, self.h), (level, level, level, 0))
        im.putalpha(self.m)
        return im
    def pressed(self, clear=False):
        """a tap: a round frame about the picture. No black plate: an area filled and emptied again
        leaves its shadow on an e-ink screen, a thin line does not"""
        s = 4
        p = Image.new('L', (self.w * s, self.h * s), 0)
        side = min(self.w, self.h) * s
        x, y, gap, t = (self.w * s - side) // 2, (self.h * s - side) // 2, side // 24, max(2 * s, side // 40)
        ImageDraw.Draw(p).rounded_rectangle([x + gap, y + gap, x + side - gap - 1, y + side - gap - 1], side // 5, outline=255, width=t)
        self.m = ImageChops.lighter(self.m, p.resize((self.w, self.h), Image.LANCZOS))
        return self.clear() if clear else self.opaque()

LIGHT = 165     # an arrow that leads nowhere

MENU = {'home': 'home', 'files': 'folder', 'toc': 'toc', 'goto': 'goto', 'search': 'search', 'bookmarks': 'bookmark',
        'dictionary': 'dict', 'stats': 'stats', 'rotate': 'rotate', 'settings': 'gear', 'cite': 'cite', 'opds': 'globe', 'pageview': 'scan'}
CITE = {'a': 'paramove', 'a+': 'paraplus', 'a-': 'paraminus', 'c+': 'phraseplus', 'c-': 'phraseminus', 'cancel': 'x', 'save': 'check'}
OLD_CITE = {'grow': 'paraplus', 'shrink': 'paraminus', 'move': 'paramove', 'grow_phrase': 'phraseplus', 'shrink_phrase': 'phraseminus'}
# the actions of the quick menu are those of the keys of each reader, the pictures stand in their order
QUICK = {
    'pb618fw5': 'goto home search bookmark grid rotate dict toc gear', 'pb631fw5': 'goto home search bookmark grid rotate dict toc gear',
    'pb626fw5': 'goto exit search bookmark grid rotate dict toc gear', 'pb700fw5': 'goto home search bookmark grid bookmarkplus dict toc gear',
    None: 'goto exit search bookmark x rotate dict toc gear'}
LABELS = {'en': 'Go to page|Exit|Search|Bookmarks|Cancel|Rotate|Dictionary|Contents|Settings',
          'ru': '\u041d\u0430 \u0441\u0442\u0440\u0430\u043d\u0438\u0446\u0443|\u0412\u044b\u0445\u043e\u0434|\u041f\u043e\u0438\u0441\u043a|\u0417\u0430\u043a\u043b\u0430\u0434\u043a\u0438|\u041e\u0442\u043c\u0435\u043d\u0430|\u041f\u043e\u0432\u043e\u0440\u043e\u0442|\u0421\u043b\u043e\u0432\u0430\u0440\u044c|\u0421\u043e\u0434\u0435\u0440\u0436\u0430\u043d\u0438\u0435|\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438',
          'uk': '\u041d\u0430 \u0441\u0442\u043e\u0440\u0456\u043d\u043a\u0443|\u0412\u0438\u0445\u0456\u0434|\u041f\u043e\u0448\u0443\u043a|\u0417\u0430\u043a\u043b\u0430\u0434\u043a\u0438|\u0421\u043a\u0430\u0441\u0443\u0432\u0430\u0442\u0438|\u041f\u043e\u0432\u043e\u0440\u043e\u0442|\u0421\u043b\u043e\u0432\u043d\u0438\u043a|\u0417\u043c\u0456\u0441\u0442|\u041d\u0430\u043b\u0430\u0448\u0442\u0443\u0432\u0430\u043d\u043d\u044f'}
def picture(name, skin, w, h, clear):
    """the new picture of this name, or None: it stays as it is"""
    s, side = Sheet(w, h), min(w, h)
    done = lambda level=0: s.clear(level) if clear else s.opaque(level)
    if name.startswith('icon_'):
        key, tap, alt = name[5:], name.endswith('_tap'), '_alt' in name
        key = key.replace('_tap', '').replace('_alt', '')
        if key not in MENU:
            return None
        s.icon('bookmarktick' if alt else MENU[key], w / 2, h / 2, side * 60 // 100, 1.5 if tap else 1.0)
        return s.pressed(clear) if tap else done()
    if name.startswith('cite_'):
        key = name[5:]
        chosen = key.endswith('_select') or key.endswith('_sel')
        key = key.replace('_select', '').replace('_sel', '')
        if key in ('up', 'down'):
            return s.icon(key, w / 2, h / 2, side * 56 // 100) and done()
        if key not in CITE and key not in OLD_CITE:
            return None
        s.icon(CITE.get(key) or OLD_CITE[key], w / 2, h / 2, side * (84 if side < 40 else 60) // 100)
        return s.frame() and done() if chosen else done()
    if name.startswith('arrow-') and name.endswith('_623'):
        left = 'left' in name
        s.icon('prev' if left else 'next', w / 2, h / 2, side * 62 // 100, 1.15)
        return done(LIGHT if 'disabled' in name else 0)
    if name in ('arrow_back', 'arrow_back_623'):
        return s.icon('prev', w / 2, h / 2, side * (80 if side < 40 else 56) // 100) and done()
    simple = {'arrow_left_black': 'back', 'arrow_right_black': 'fwd', 'arrow_left_grey': 'back', 'arrow_right_grey': 'fwd', 'arrow_left_white': 'back',
              'arrow_right_white': 'fwd', 'toolbar_move_up': 'up', 'toolbar_move_down': 'down', 'links_cancel': 'x', 'cr3_wait_icon': 'hourglass', 'standby': 'power'}
    key = name.replace('_sel', '').replace('_bg', '')
    if key in simple:
        s.icon(simple[key], w / 2, h / 2, side * (84 if side < 40 else 60) // 100, 1.5 if name.endswith(('_bg', '_sel')) else 1.0)
        if name.endswith('_sel'):
            return s.pressed(clear)
        return done(LIGHT if 'grey' in name or 'white' in name else 0)
    if name == 'marker':     # the row the keys start from
        return s.icon('next', w / 2 - 4, h / 2, min(h, w * 34 // 10, 32), 1.6) and done()   # off the text beside it
    if name == 'cr3_dict_tools':
        cell = w / 6
        for i, what in enumerate(('prev', 'G', 'W', 'toc', 'swap', 'kbd')):
            if len(what) == 1:
                s.text(cell * (i + .5), h / 2, what, h * 50 // 100)
            else:
                s.icon(what, cell * (i + .5), h / 2, h * 52 // 100)
        return done()
    if name.startswith('cr3_pb_quickmenu'):
        words = LABELS.get(name[-2:], '').split('|') if name[-3] == '_' else None
        for i, what in enumerate(QUICK.get(skin, QUICK[None]).split()):
            cx, cy = w * (i % 3 * 2 + 1) / 6, h * (i // 3 * 2 + 1) / 6
            size = h * (12 if words else 15) // 100
            s.icon(what, cx, cy - (h * 3 / 100 if words else 0), size)
            if words:
                s.text(cx, cy + h * 85 / 1000, words[i], h * 42 // 1000)
        return done()
    return None

def main():
    root, out = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None
    skins = os.path.join(root, 'cr3gui', 'data', 'devices', 'pb360', 'skins')
    made = left = 0
    for skin in sorted(os.listdir(skins)):
        folder = os.path.join(skins, skin)
        target = os.path.join(out, skin) if out else folder
        os.makedirs(target, exist_ok=True)
        for f in sorted(os.listdir(folder)):
            if not f.endswith('.png'):
                continue
            old = Image.open(os.path.join(folder, f))
            clear = old.convert('RGBA').getextrema()[3][0] < 255
            new = picture(f[:-4], skin, old.width, old.height, clear)
            if new is None:
                left += 1
                continue
            assert new.size == old.size
            new.save(os.path.join(target, f), optimize=True)
            made += 1
    print('%d pictures made, %d left as they were' % (made, left))

if __name__ == '__main__':
    main()
