"""The papers of our own among the backgrounds of a page (cr_*.jpg): python -I dev/tools/make_papers.py data/common/system/share/cr3/textures (numpy, Pillow). Each is made of a height map: folds and wrinkles are ridges of
random lines, bent by noise; the light falls from the upper left. Always the same pictures (the seed)."""
import sys, numpy as np
from PIL import Image, ImageDraw, ImageFilter
W, H = 1072, 1430
def noise(rng, cell, blur=None):
    a = rng.standard_normal((H // cell + 3, W // cell + 3)).astype(np.float32)
    im = Image.fromarray(a).resize((W, H), Image.BICUBIC); return np.asarray(im)
def fractal(rng, first, times, keep=.5):
    out = np.zeros((H, W), np.float32); a = 1.
    for k in range(times):
        out += a * noise(rng, max(2, first >> k)); a *= keep
    return out
def folds(rng, n, bend, size, sharp, length):
    y, x = np.mgrid[0:H, 0:W].astype(np.float32); bx, by = fractal(rng, size, 4) * bend, fractal(rng, size, 4) * bend; h = np.zeros((H, W), np.float32)
    for i in range(n):
        t = rng.uniform(0, np.pi); cx, cy = rng.uniform(0, W), rng.uniform(0, H); c, s = np.cos(t), np.sin(t)
        d = (x + bx - cx) * c + (y + by - cy) * s; along = -(x - cx) * s + (y - cy) * c; L = length * rng.uniform(.4, 1.3)
        h += rng.choice((-1, 1)) * rng.uniform(.4, 1) * np.exp(-np.abs(d) / sharp) * np.exp(-(along / L) ** 4)
    return h
def lit(h, deep):
    gy, gx = np.gradient(h); v = (gx + gy) * deep; return np.tanh(v / 2.2) * 2.2
def norm(a): return (a - a.mean()) / a.std()
def save(name, light, tint, folder, mean=222, sd=13):
    l = np.clip(mean + norm(light) * sd, 120, 255); rgb = np.stack([np.clip(l * t, 0, 255) for t in tint], -1).astype(np.uint8)
    Image.fromarray(rgb).save('%s/%s.jpg' % (folder, name), quality=82, optimize=True)
def main(folder):
    r = np.random.default_rng(7)     # crumpled and smoothed out: large folds, planes of different light between them
    a = lit(folds(r, 46, 26, 260, 16, 700), 1) + .55 * lit(folds(r, 120, 18, 120, 7, 190), 1) ; fine = noise(r, 2)
    save('cr_crumpled', norm(a) + .35 * norm(fractal(r, 300, 3)) + .14 * norm(fine), (1.02, 1.0, .94), folder)
    r = np.random.default_rng(11)    # small wrinkles, the pattern is even all over the page
    a = lit(folds(r, 620, 14, 70, 4.5, 75), 1); save('cr_wrinkled', norm(a) + .18 * norm(noise(r, 2)) + .2 * norm(fractal(r, 200, 3)), (1.03, 1.0, .91), folder)
    r = np.random.default_rng(31)    # hand made paper: fibres
    a = np.zeros((H, W), np.float32); im = Image.new('L', (W, H), 128); d = ImageDraw.Draw(im)
    for i in range(2600):
        px, py, t = r.uniform(0, W), r.uniform(0, H), r.uniform(0, 6.28); pts = [(px, py)]; v = int(r.choice((70, 95, 175, 195)))
        for k in range(int(r.uniform(6, 22))):
            t += r.normal(0, .35); px += 6 * np.cos(t); py += 6 * np.sin(t); pts.append((px, py))
        d.line(pts, fill=v, width=int(r.choice((1, 1, 2))))
    a = np.asarray(im.filter(ImageFilter.GaussianBlur(.8))).astype(np.float32)
    save('cr_fibres', .9 * norm(a) + .5 * norm(fractal(r, 120, 5, .6)) + .25 * norm(noise(r, 2)), (1.03, 1.0, .90), folder)
def test_picture(folder):
    # the letter Q as a tile: whether a background is there, and how strong, is seen at a glance
    im = Image.new('L', (800, 800), 230); d = ImageDraw.Draw(im)
    d.ellipse((230, 200, 570, 560), outline=95, width=62); d.line((430, 440, 590, 600), fill=95, width=62)
    im.resize((200, 200), Image.LANCZOS).convert('RGB').save(folder + '/cr_test.jpg', quality=88, optimize=True)
main(sys.argv[1])
test_picture(sys.argv[1])
