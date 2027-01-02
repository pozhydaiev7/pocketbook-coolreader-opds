# edge.py NAME...: no black line down the last columns of the picture (16 levels of gray left the last pixel of every row black)
import sys
bad = []
for name in sys.argv[1:]:
    d = open('shots/%s.pgm' % name, 'rb').read(); w, h = (int(v) for v in d.split(b'\n', 1)[0].split()[1:3]); d = d[-w * h:]
    if sum(d[::997]) / len(d[::997]) < 110: d = bytes(255 - v for v in d)
    if max(sum(d[y * w + x] < 100 for y in range(h)) for x in range(w - 4, w)) > h // 2: bad.append(name)
print(bad); sys.exit(bool(bad))
