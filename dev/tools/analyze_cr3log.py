#!/usr/bin/env python3
"""Reads logs of CoolReader on PocketBook (cr3log.log, cr3log.prev.log) and shows what to look at.

The program writes a "step:" line at the key moments of its work when the log is on (pbLogStep,
cr3gui/src/pb_debug.cpp): the memory in use (rss) and the most it has used (peak), its threads and
open files, its process. The same step repeated in a check of the basic scenarios (each scenario
three times in a row) should hold about the same; this script shows:

  * every run of the program (a process): when it started, how it ended, its steps;
  * the steps of the same name compared from the first to the last: memory, threads, files;
  * copies of the program at the same time (two processes with steps that overlap in time);
  * slow places: "perf:" lines over a limit, and a close of a book that took long;
  * errors and warnings of the log.

Usage: python -I analyze_cr3log.py cr3log.prev.log cr3log.log [--slow-ms 1500]
The files are read in the order given (the previous run first).
"""
import re
import sys
from collections import OrderedDict, defaultdict

LINE = re.compile(r'^(\d{4}/\d\d/\d\d) (\d\d):(\d\d):(\d\d)\.(\d+)\s+(\w+)\s+(.*)$')
STEP = re.compile(r'^step: (.*?); rss (-?\d+) KB, peak (-?\d+) KB, threads (-?\d+), files (-?\d+), '
                  r'process (\d+), (-?\d+) s$')
EVENT = re.compile(r'^event of the firmware: (\S+) \((\d+)\).*; process (\d+)$')
MS = re.compile(r'(\d+(?:\.\d+)?) ?ms\b')
# a line of a prepared page also tells how long the page before was read: only its own time counts
MS_PAGE = re.compile(r' in (\d+(?:\.\d+)?) ms')


def seconds(m):
    return int(m.group(2)) * 3600 + int(m.group(3)) * 60 + int(m.group(4)) + float('0.' + m.group(5))


def read(paths):
    rows = []
    for order, path in enumerate(paths):
        try:
            text = open(path, 'rb').read().decode('utf-8', 'replace')
        except OSError as e:
            print('cannot read %s: %s' % (path, e))
            continue
        day_shift = 0.0
        last = None
        for raw in text.splitlines():
            m = LINE.match(raw.strip())
            if not m:
                continue
            t = seconds(m) + day_shift
            if last is not None and t + 3600 < last:  # past midnight
                day_shift += 86400
                t += 86400
            last = t
            rows.append((order, path, m.group(1), t, m.group(6), m.group(7), raw.strip()))
    return rows


def fmt_kb(kb):
    return '%.1f MB' % (kb / 1024.0) if kb >= 0 else '?'


def main(argv):
    slow_ms = 1500.0
    paths = []
    i = 0
    while i < len(argv):
        if argv[i] == '--slow-ms' and i + 1 < len(argv):
            slow_ms = float(argv[i + 1])
            i += 2
            continue
        paths.append(argv[i])
        i += 1
    if not paths:
        print(__doc__)
        return 2
    rows = read(paths)
    if not rows:
        print('no log lines')
        return 1

    steps = []          # (path, time, name, rss, peak, threads, files, pid, uptime)
    events = defaultdict(list)
    errors = []
    slow = []
    for order, path, day, t, level, msg, raw in rows:
        m = STEP.match(msg)
        if m:
            steps.append((path, day, t, m.group(1), int(m.group(2)), int(m.group(3)), int(m.group(4)),
                          int(m.group(5)), int(m.group(6)), int(m.group(7))))
            continue
        m = EVENT.match(msg)
        if m:
            events[int(m.group(3))].append((t, m.group(1)))
        if level in ('ERROR', 'WARN'):
            errors.append(raw)
        if msg.startswith('perf:') or msg.startswith('Close book: done') or msg.startswith('file manager:') \
                or msg.startswith('transfer:') or msg.startswith('web::request') or msg.startswith('perf: network'):
            found = MS_PAGE.findall(msg) if msg.startswith('perf: page') else MS.findall(msg)[:1]
            if found and float(found[0]) >= slow_ms:
                slow.append((float(found[0]), raw))
        m2 = re.search(r', (\d+) ms$', msg)
        if msg.startswith('file manager:') and m2 and float(m2.group(1)) >= slow_ms:
            slow.append((float(m2.group(1)), raw))

    # ---- runs of the program
    runs = OrderedDict()
    for s in steps:
        runs.setdefault((s[0], s[8]), []).append(s)
    print('=== Runs of the program: %d' % len(runs))
    for (path, pid), ss in runs.items():
        first, last = ss[0], ss[-1]
        ended = 'exit' if any(x[3] in ('exit', 'close book') for x in ss) else 'no exit step (ended by the firmware, a crash or the log was read while it ran)'
        print('  %s, process %d: %s %s .. %s, %d steps, memory %s -> %s (peak %s); %s'
              % (path.replace('\\', '/').split('/')[-1], pid, first[1], hms(first[2]), hms(last[2]), len(ss),
                 fmt_kb(first[4]), fmt_kb(last[4]), fmt_kb(max(x[5] for x in ss)), ended))

    # ---- copies at the same time
    spans = [(min(x[2] for x in ss), max(x[2] for x in ss), pid, path) for (path, pid), ss in runs.items()]
    overlaps = []
    for a in range(len(spans)):
        for b in range(a + 1, len(spans)):
            if spans[a][3] == spans[b][3] and spans[a][0] < spans[b][1] and spans[b][0] < spans[a][1]:
                overlaps.append((spans[a][2], spans[b][2]))
    print('\n=== Copies of the program at the same time: %s'
          % ('none' if not overlaps else ', '.join('%d and %d' % o for o in overlaps)))

    # ---- the same step from the first to the last
    by_name = OrderedDict()
    for s in steps:
        by_name.setdefault(s[3], []).append(s)
    print('\n=== Steps repeated: the first and the last of each name')
    print('  %-34s %5s %22s %16s %14s' % ('step', 'times', 'memory first -> last', 'threads', 'files'))
    flags = []
    for name, ss in by_name.items():
        a, z = ss[0], ss[-1]
        print('  %-34s %5d %10s -> %9s %7d -> %-6d %6d -> %-5d'
              % (name[:34], len(ss), fmt_kb(a[4]), fmt_kb(z[4]), a[6], z[6], a[7], z[7]))
        if len(ss) >= 3:
            # growth inside one run only: another run starts from scratch
            same_run = [x for x in ss if x[8] == z[8] and x[0] == z[0]]
            if len(same_run) >= 3:
                f, l = same_run[0], same_run[-1]
                if l[4] - f[4] > 8 * 1024:
                    flags.append('memory grows at "%s": %s -> %s in process %d (%d times)'
                                 % (name, fmt_kb(f[4]), fmt_kb(l[4]), l[8], len(same_run)))
                if l[6] > f[6]:
                    flags.append('threads grow at "%s": %d -> %d in process %d' % (name, f[6], l[6], l[8]))
                if l[7] > f[7] + 2:
                    flags.append('open files grow at "%s": %d -> %d in process %d' % (name, f[7], l[7], l[8]))

    print('\n=== To look at')
    if overlaps:
        flags.insert(0, 'two copies of the program ran at the same time')
    for f in flags:
        print('  * ' + f)
    if not flags:
        print('  nothing grows from one repetition to the next')

    print('\n=== Slow places (%.0f ms and more): %d' % (slow_ms, len(slow)))
    for v, raw in sorted(slow, reverse=True)[:30]:
        print('  %7.0f ms  %s' % (v, raw[:220]))

    print('\n=== Errors and warnings of the log: %d' % len(errors))
    seen = OrderedDict()
    for raw in errors:
        key = re.sub(r'\d+', '#', LINE.match(raw).group(7))[:160]
        seen[key] = seen.get(key, 0) + 1
    for key, n in list(seen.items())[:40]:
        print('  %4d x %s' % (n, key))

    print('\n=== Events of the firmware per process')
    for pid, ev in events.items():
        names = OrderedDict()
        for t, n in ev:
            names[n] = names.get(n, 0) + 1
        print('  process %d: %s' % (pid, ', '.join('%s %d' % kv for kv in names.items())))
    return 0


def hms(t):
    t = t % 86400
    return '%02d:%02d:%02d' % (int(t) // 3600, int(t) % 3600 // 60, int(t) % 60)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
