# The icon of the item CoolReader of the Applications screen (applications/icons/coolreader.bmp and
# coolreader_f.bmp, 128 x 128, 8-bit gray), in the look of the icons of the firmware: thin lines, no
# background, no fill. The open book is the icon "book-open" of Lucide (thirdparty/lucide, ISC), the
# letters C and R are set in Segoe UI. Edge (headless) draws it at 1024 px; it is brought down to
# 128 px here. The tapped icon (_f) has the same picture with heavier lines.
#   python -I dev/tools/make_app_icon.py
# Runs on Windows (Edge and the font Segoe UI are needed); writes the two files in place.
import os, re, subprocess, sys, tempfile
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
EDGE = r'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe'
SVG = os.path.join(ROOT, 'thirdparty', 'lucide', 'book-open.svg')
OUT = os.path.join(ROOT, 'data', 'common', 'applications', 'icons')
BIG, N = 1024, 128
VIEW = '-2 -2 28 28'   # the picture takes about 24/28 of the icon, as the icons of the firmware do

def letters(text, x, y, size, weight):
    return ('<text x="%s" y="%s" font-family="Segoe UI" font-weight="%d" font-size="%s" '
            'text-anchor="middle" fill="#000" stroke="none">%s</text>' % (x, y, weight, size, text))

def draw(stroke, weight, work):
    t = open(SVG, encoding='utf-8').read()
    inner = re.search(r'<svg[^>]*>(.*)</svg>', t, re.S).group(1)
    inner += letters('C', 7, 13.6, 7.5, weight) + letters('R', 17, 13.6, 7.5, weight)
    html = os.path.join(work, 'icon.html')
    png = os.path.join(work, 'icon.png')
    open(html, 'w', encoding='utf-8').write(
        '<!DOCTYPE html><html><body style="margin:0;background:#fff">'
        '<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="%s" fill="none" '
        'stroke="#000" stroke-width="%s" stroke-linecap="round" stroke-linejoin="round">%s</svg>'
        '</body></html>' % (BIG, BIG, VIEW, stroke, inner))
    if os.path.exists(png):
        os.remove(png)
    subprocess.run([EDGE, '--headless=new', '--disable-gpu', '--hide-scrollbars', '--force-device-scale-factor=1',
                    '--default-background-color=FFFFFFFF', '--window-size=%d,%d' % (BIG, BIG),
                    '--screenshot=%s' % png, 'file:///' + html.replace('\\', '/')],
                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=60)
    return Image.open(png).convert('L').crop((0, 0, BIG, BIG)).resize((N, N), Image.LANCZOS)

with tempfile.TemporaryDirectory() as work:
    # the lines of the firmware icons are about 3 px of 128: 0.72 of the 24 units of the icon
    draw(0.72, 400, work).save(os.path.join(OUT, 'coolreader.bmp'))
    draw(1.05, 600, work).save(os.path.join(OUT, 'coolreader_f.bmp'))
print('written', os.path.join(OUT, 'coolreader.bmp'), os.path.join(OUT, 'coolreader_f.bmp'))
