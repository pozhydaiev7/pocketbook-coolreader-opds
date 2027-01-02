# frame.py NAME: the window on the picture has whole sides: the longest black line down the left half has its twin, as long and at
# the same rows, in the right half (a part of the screen shown at a wrong place breaks them)
import sys
d = open('shots/%s.pgm' % sys.argv[1], 'rb').read(); w, h = (int(v) for v in d.split(b'\n', 1)[0].split()[1:3]); d = d[-w * h:]
if sum(d[::997]) / len(d[::997]) < 110: d = bytes(255 - v for v in d)
def line(x):
    best, start = (0, 0), -1
    for y in range(h + 1):
        black = y < h and d[y * w + x] < 60
        if black and start < 0: start = y
        elif not black and start >= 0: best = max(best, (y - start, start)); start = -1
    return best
left = max((line(x), x) for x in range(2, w // 2)); right = max((line(x), x) for x in range(w // 2, w - 2))
print(left, right); sys.exit(not (left[0][0] > h // 10 and abs(left[0][0] - right[0][0]) < 5 and abs(left[0][1] - right[0][1]) < 5 and abs(left[1] + right[1] - w) < 8))
