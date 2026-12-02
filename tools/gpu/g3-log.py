#!/usr/bin/env python3
"""What WindowServer's GLD for GPU alone did in one run of ws-g3.sh (GPU plan step 4.3, g3a to g3d).

  g3-log.py MODE GLD_LOG... DISPLAY_LOG     MODE refuse, check or show (the limits file's)
  g3-log.py --selftest
Facts, one line each, "<- not as MODE must leave it" where one fails; exit 0 if all hold:
  the GLD log is WindowServer's; CoreGraphics' format request answered (a format that fits, result 0) and 32 MB reported;
  the rectangle limit raised (limits-after, rectangle 0 to the 2D limit); no E line; the surface attaches (0x50): refuse:
  every one answered 0x2715, at least one; check and show: answers 0 to 4 or 0x2715; the display log: the limits taken with
  one start left before, refuse: nothing taken; check and show: at most UPDATES taken, nothing given up.
"""
import os, re, sys


def parse(text):
    """(pid, program, entries); an entry is (seq, us, thread, kind, name, words). The lines of xenos_gld_log.c, also the
    rectangle limit's 'L limits-before' and 'L limits-after' (which xenos-gld-log.py does not know)."""
    lines = text.split('\n')
    if not lines or not lines[0].startswith('XGLD 1 '):
        raise ValueError('no GLD log header')
    head = lines[0].split(' ', 4)
    entries = []
    for n, l in enumerate(lines[1:], 2):
        if not l: continue
        f = l.split(' ')
        if len(f) < 5 or len(f[0]) != 1:
            raise ValueError('line %d: %s' % (n, l))
        entries.append((int(f[1]), int(f[2]), int(f[3], 16), f[0], f[4], [int(w, 16) for w in f[5:]]))
    return int(head[2]), head[4], sorted(entries)

MODES = {'refuse': 0, 'check': 1, 'show': 2}


def facts(mode, gld_texts, display_text):
    out = []
    def fact(text, ok): out.append((text, bool(ok)))
    entries, programs = [], set()
    for t in gld_texts:
        pid, program, e = parse(t)
        programs.add(program)
        entries += e
    fact('GLD log of %s' % ', '.join(sorted(p.rsplit('/', 1)[-1] for p in programs)),
         programs and all(p.endswith('/CoreGraphics.framework/Resources/WindowServer') for p in programs))
    chosen = [e[5] for e in entries if e[3] == 'H' and e[4] == 'gldChoosePixelFormat']
    fact('format request answered %d times, fitting %s, results %s' % (len(chosen), [w[1] for w in chosen], [w[2] for w in chosen]),
         chosen and all(w[1] >= 1 and w[2] == 0 for w in chosen))
    memory = [e[5][1] for e in entries if e[3] == 'H' and e[4] == 'gldGetRendererInfo']
    fact('video memory reported %s' % sorted(set(memory)), memory and set(memory) == {32 << 20})
    after = [e[5] for e in entries if e[3] == 'L' and e[4] == 'limits-after']
    fact('rectangle limit raised %d times, to %s' % (len(after), sorted(set(w[3] for w in after))), after and all(w[3] == w[1] and w[3] for w in after))
    fact('E lines %d' % sum(e[3] == 'E' for e in entries), not any(e[3] == 'E' for e in entries))
    pending, answers = {}, []
    for e in entries:
        if e[3] == 'C' and e[4] == 'gldAttachDrawable': pending[e[2]] = e[5][2]
        elif e[3] == 'R' and e[4] == 'gldAttachDrawable' and e[2] in pending: answers.append((pending.pop(e[2]), e[5][0]))
    surface = [a for t, a in answers if t == 0x50]
    if mode == 'refuse':
        ok = surface and all(a == 0x2715 for a in surface)
    else:
        ok = surface and all(a <= 4 or a == 0x2715 for a in surface)
    fact('surface attaches %d, answers %s; other attaches %s' % (len(surface), sorted(set('0x%x' % a for a in surface)),
                                                                  sorted(set('0x%x' % t for t, _ in answers if t != 0x50))), ok)
    m = re.search(r'display: limits: ok, mode (\d+), (\d+) updates, (\d+) pixels, (\d+) starts were left', display_text)
    fact('limits taken: %s' % (m.group(0)[len('display: limits: '):] if m else 'no such line'), m and int(m.group(1)) == MODES[mode] and m.group(4) == '1')
    taken = len(re.findall(r'^display: attach .*: taken;', display_text, re.M))
    refused = re.findall(r'^display: refused: (.*)$', display_text, re.M)
    given = len(re.findall(r'^display: given up', display_text, re.M))
    reasons = sorted(set(refused))
    if mode == 'refuse':
        ok = taken == 0 and refused and set(refused) == {'mode'}
    else:
        ok = m is not None and taken <= int(m.group(2)) and given == 0
    fact('display: %d taken, %d refused (%s), %d given up' % (taken, len(refused), ', '.join(reasons), given), ok)
    return out


def main(argv):
    if argv == ['--selftest']:
        return selftest()
    if len(argv) < 3 or argv[0] not in MODES:
        print(__doc__); return 2
    gld = [open(p).read() for p in argv[1:-1]]
    display = open(argv[-1]).read() if os.path.exists(argv[-1]) else ''
    f = facts(argv[0], gld, display)
    for text, ok in f: print(text + ('' if ok else '   <- not as %s must leave it' % argv[0]))
    good = all(ok for _, ok in f)
    print(('as ' if good else 'NOT as ') + '%s must leave it' % argv[0])
    return 0 if good else 1


def selftest():
    ws = '/System/Library/Frameworks/ApplicationServices.framework/Frameworks/CoreGraphics.framework/Resources/WindowServer'
    n = [0]
    def line(kind, name, *words):
        n[0] += 1
        return '%s %d %d a000 %s%s' % (kind, n[0], n[0] * 10, name, ''.join(' %x' % w for w in words))
    def log(attach_answer=0x2715, fits=1, raised=True, extra=()):
        n[0] = 0
        lines = ['XGLD 1 77 20000 ' + ws, line('C', 'gldChoosePixelFormat', 1, 2, 3, 0, 0, 0, 0, 0, 0), line('H', 'gldChoosePixelFormat', 3, fits, 0),
                 line('H', 'gldGetRendererInfo', 0, 32 << 20), line('L', 'limits-before', 5, 0x1000, 0, 0, 0, 0)]
        if raised: lines.append(line('L', 'limits-after', 5, 0x1000, 0, 0x1000, 0, 0))
        for _ in range(3):
            lines += [line('C', 'gldAttachDrawable', 9, 1, 0x50, 0, 0, 0, 0, 0, 0), line('R', 'gldAttachDrawable', attach_answer)]
        lines += list(extra)
        return '\n'.join(lines) + '\n'
    refuse_display = 'display: limits: ok, mode 0, 0 updates, 0 pixels, 1 starts were left\n' + 'display: refused: mode\n' * 3
    show_display = 'display: limits: ok, mode 2, 20 updates, 32768 pixels, 1 starts were left\n' + 'display: attach (0, 0, 1), screen 0x0: taken; shape\n' * 3
    cases = [
        ('refuse as it must', 'refuse', log(), refuse_display, True),
        ('refuse, an attach answered 2', 'refuse', log(attach_answer=2), refuse_display, False),
        ('refuse, nothing fits', 'refuse', log(fits=0), refuse_display, False),
        ('refuse, limit not raised', 'refuse', log(raised=False), refuse_display, False),
        ('refuse, an E line', 'refuse', log(extra=[line('E', 'stock-not-loaded')]), refuse_display, False),
        ('refuse, one taken', 'refuse', log(), refuse_display + 'display: attach (0, 0, 1), screen 0x0: taken; shape\n', False),
        ('refuse, no limits line', 'refuse', log(), 'display: refused: mode\n', False),
        ('refuse, two starts were left', 'refuse', log(), refuse_display.replace('1 starts', '2 starts'), False),
        ('show as it must', 'show', log(attach_answer=2), show_display, True),
        ('show, given up', 'show', log(attach_answer=2), show_display + 'display: given up: slot 3\n', False),
        ('show, more taken than allowed', 'show', log(attach_answer=2), show_display.replace('20 updates', '2 updates'), False),
        ('show with refuse\'s limits', 'show', log(attach_answer=2), refuse_display, False),
    ]
    failures = 0
    for name, mode, gld, display, want in cases:
        got = all(ok for _, ok in facts(mode, [gld], display))
        if got != want:
            failures += 1
            print('FAIL selftest: %s: %s' % (name, [t for t, ok in facts(mode, [gld], display) if not ok]))
    print('selftest %s (%d cases)' % ('PASS' if not failures else 'FAIL', len(cases)))
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
