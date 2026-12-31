"""keys.py, the checks of the scripts keys_*.txt (a reader without a touch screen), called by their lines "#after":
  python3 -I $HERE/keys.py bar A B C    every picture shots/A.pgm ... has one bar beside a row, at a row of its own
  python3 -I $HERE/keys.py none A B     no bar: a page of a book, not a list left open"""
import sys


def bars(name):
    """top and height of every black (at night white) bar at the left edge: CRMenu::drawClient of crgui.cpp"""
    data = open('shots/%s.pgm' % name, 'rb').read()
    width, height = (int(v) for v in data.split(b'\n', 1)[0].split()[1:3])
    data = data[-width * height:]
    if sum(data[::997]) / len(data[::997]) < 110:
        data = bytes(255 - v for v in data)
    # the bar goes from the pixel 2 to 2 + width / 110 + 3; the pixels after it are white
    end = width // 110 + 3
    found, start = [], -1
    for y in range(height + 1):
        row = data[y * width:y * width + end + 6] if y < height else b'\xff' * (end + 6)
        black = max(row[3:end]) < 60 and min(row[end + 3:end + 6]) > 200
        if black and start < 0:
            start = y
        elif not black and start >= 0:
            if height // 70 < y - start < height // 6:
                found.append((start, y - start))
            start = -1
    return found


what, names = sys.argv[1], sys.argv[2:]
if what == 'bar':
    seen = [bars(n) for n in names]
    print(dict(zip(names, seen)))
    sys.exit(any(len(b) != 1 for b in seen) or len(set(b[0][0] for b in seen)) != len(seen))
if what == 'none':
    seen = [bars(n) for n in names]
    print(seen)
    sys.exit(any(seen))
sys.exit(2)
