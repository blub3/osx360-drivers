#!/usr/bin/env python3
"""What WindowServer's GLD for GPU alone did in one run of ws-g3.sh (GPU plan step 4.3, g3a to g3d).

  g3-log.py [--require-comparison|--g3c] MODE GLD_LOG... DISPLAY_LOG     MODE refuse, check or show (the limits file's)
  g3-log.py --selftest
Facts, one line each, "<- not as MODE must leave it" where one fails; exit 0 if all hold:
  the GLD log is WindowServer's; CoreGraphics' format request answered (a format that fits, result 0) and 32 MB reported;
  the rectangle limit raised (limits-after, rectangle 0 to the 2D limit); no E line; the surface attaches (0x50): refuse:
  every one answered 0x2715, at least one; check and show: answers 0 to 4 or 0x2715; the display log: the limits taken with
  one start left before; refuse: nothing taken; check (g3b): exactly 20 accepted, the CPU picture shown for each, and zero
  wrong pixels for every GPU comparison; --g3c: exactly 20 accepted and shown, with at least one GPU presentation and
  no differences beyond tolerance in any GPU comparison; other show runs: at most UPDATES taken, nothing given up.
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
BOUNDED_UPDATES = 20
BOUNDED_PIXELS = 32768


def facts(mode, gld_texts, display_text, require_comparison=False, g3c=False):
    bounded = mode == 'check' or g3c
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
    limits_ok = m and int(m.group(1)) == MODES[mode] and m.group(4) == '1'
    if bounded:
        limits_ok = limits_ok and tuple(map(int, m.group(2, 3))) == (BOUNDED_UPDATES, BOUNDED_PIXELS)
    fact('limits taken: %s' % (m.group(0)[len('display: limits: '):] if m else 'no such line'), limits_ok)
    taken = len(re.findall(r'^display: attach .*: taken;', display_text, re.M))
    refused = re.findall(r'^display: refused: (.*)$', display_text, re.M)
    given = len(re.findall(r'^display: given up', display_text, re.M))
    reasons = sorted(set(refused))
    if mode == 'refuse':
        ok = taken == 0 and refused and set(refused) == {'mode'}
    elif bounded:
        accepted = sum(a <= 4 for a in surface)
        fact('GLD accepted %d surface attaches, expected %d' % (accepted, BOUNDED_UPDATES), accepted == BOUNDED_UPDATES)
        ok = taken == BOUNDED_UPDATES and given == 0
    else:
        ok = m is not None and taken <= int(m.group(2)) and given == 0
    fact('display: %d taken, %d refused (%s), %d given up' % (taken, len(refused), ', '.join(reasons), given), ok)
    if bounded:
        updates = re.findall(r'^display: update (\d+): (software shown|GPU shown|nothing shown) \((.*)\)$', display_text, re.M)
        shown, checked, gpu_shown = [], [], 0
        for n, result, why in updates:
            if g3c and result == 'GPU shown' and why == 'ok':
                gpu_shown += 1
                shown.append(int(n))
                checked.append(int(n))
            elif result == 'software shown':
                if why == 'check mode' and not g3c:
                    checked.append(int(n))
                    shown.append(int(n))
                elif why == 'ok' or why.startswith('not understood: '):
                    shown.append(int(n))
        description = 'CPU picture shown' if not g3c else 'CPU or GPU picture shown (%d GPU)' % gpu_shown
        fact('%s for %d updates, expected %d' % (description, len(shown), BOUNDED_UPDATES),
             len(updates) == BOUNDED_UPDATES and shown == list(range(1, BOUNDED_UPDATES + 1)))
        comparisons = [tuple(map(int, row)) for row in re.findall(
            r'^display: comparison (\d+): (\d+) pixels, (\d+) wrong, (\d+) outside$', display_text, re.M)]
        fact('GPU comparisons: %d updates, %d pixels, %d wrong, %d outside' %
             (len(comparisons), sum(c[1] for c in comparisons), sum(c[2] for c in comparisons), sum(c[3] for c in comparisons)),
             [c[0] for c in comparisons] == checked and all(c[2:] == (0, 0) for c in comparisons))
        if require_comparison or g3c:
            fact('at least one covered pixel %s' % ('shown from the GPU' if g3c else 'compared on the GPU'),
                 any(c[0] in checked and c[1] > 0 for c in comparisons))
    return out


def main(argv):
    if argv == ['--selftest']:
        return selftest()
    require_comparison = argv[:1] == ['--require-comparison']
    g3c = argv[:1] == ['--g3c']
    if require_comparison or g3c:
        argv = argv[1:]
    if len(argv) < 3 or argv[0] not in MODES:
        print(__doc__); return 2
    if require_comparison and argv[0] != 'check':
        print('--require-comparison needs check mode'); return 2
    if g3c and argv[0] != 'show':
        print('--g3c needs show mode'); return 2
    gld = [open(p).read() for p in argv[1:-1]]
    display = open(argv[-1]).read() if os.path.exists(argv[-1]) else ''
    f = facts(argv[0], gld, display, require_comparison=require_comparison, g3c=g3c)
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
    def log(attach_answer=0x2715, fits=1, raised=True, extra=(), attachments=3):
        n[0] = 0
        lines = ['XGLD 1 77 20000 ' + ws, line('C', 'gldChoosePixelFormat', 1, 2, 3, 0, 0, 0, 0, 0, 0), line('H', 'gldChoosePixelFormat', 3, fits, 0),
                 line('H', 'gldGetRendererInfo', 0, 32 << 20), line('L', 'limits-before', 5, 0x1000, 0, 0, 0, 0)]
        if raised: lines.append(line('L', 'limits-after', 5, 0x1000, 0, 0x1000, 0, 0))
        for _ in range(attachments):
            lines += [line('C', 'gldAttachDrawable', 9, 1, 0x50, 0, 0, 0, 0, 0, 0), line('R', 'gldAttachDrawable', attach_answer)]
        lines += list(extra)
        return '\n'.join(lines) + '\n'
    refuse_display = 'display: limits: ok, mode 0, 0 updates, 0 pixels, 1 starts were left\n' + 'display: refused: mode\n' * 3
    show_display = 'display: limits: ok, mode 2, 20 updates, 32768 pixels, 1 starts were left\n' + 'display: attach (0, 0, 1), screen 0x0: taken; shape\n' * 3
    def check_display(count):
        text = 'display: limits: ok, mode 1, 20 updates, 32768 pixels, 1 starts were left\n'
        for i in range(1, count + 1):
            text += 'display: attach (0, 0, 1), screen 0x0: taken; shape\n'
            text += 'display: update %d: software shown (%s)\n' % (i, 'check mode' if i == 1 else 'not understood: texture')
            if i == 1:
                text += 'display: comparison 1: 200 pixels, 0 wrong, 0 outside\n'
        return text + 'display: refused: limit of updates\n'
    check_log = log(attach_answer=2, attachments=20)
    check = check_display(20)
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
        ('check, exactly 20 accepted', 'check', check_log, check, True),
        ('check, 19 display accepts', 'check', check_log, check_display(19), False),
        ('check, 21 display accepts', 'check', check_log, check_display(21), False),
        ('check, 19 GLD accepts', 'check', log(attach_answer=2, attachments=19), check, False),
        ('check, wrong configured cap', 'check', check_log, check.replace('20 updates', '21 updates'), False),
        ('check, one given up', 'check', check_log, check + 'display: given up: slot 3\n', False),
        ('check, GPU refused', 'check', check_log, check.replace('not understood: texture', 'the GPU refused'), False),
        ('check, GPU shown', 'check', check_log, check.replace('software shown (check mode)', 'GPU shown (check mode)'), False),
        ('check, missing comparison', 'check', check_log, re.sub(r'^display: comparison .*\n', '', check, flags=re.M), False),
        ('check, wrong pixel', 'check', check_log, check.replace('0 wrong', '1 wrong'), False),
        ('check, changed pixel outside a layer', 'check', check_log, check.replace('0 outside', '1 outside'), False),
        ('check, alpha rejected every pixel', 'check', check_log, check.replace('200 pixels', '0 pixels'), True),
    ]
    cpu_only = re.sub(r'^display: comparison .*\n', '', check, flags=re.M).replace('(check mode)', '(not understood: texture)')
    for name, display, want in [('compared pixels', check, True), ('CPU only', cpu_only, False),
                                ('no covered pixels', check.replace('200 pixels', '0 pixels'), False)]:
        cases.append(('check with required comparison, ' + name, 'check', check_log, display, want, True))
    g3c = check.replace('mode 1', 'mode 2').replace('software shown (check mode)', 'GPU shown (ok)')
    g3c_cases = [
        ('GPU and CPU output', check_log, g3c, True),
        ('too few GLD accepts', log(attach_answer=2, attachments=19), g3c, False),
        ('only CPU output', check_log, cpu_only.replace('mode 1', 'mode 2'), False),
        ('check mode fallback', check_log, check.replace('mode 1', 'mode 2'), False),
        ('GPU lost', check_log, g3c.replace('GPU shown (ok)', 'software shown (the GPU was lost)'), False),
        ('nothing presented', check_log, g3c.replace('GPU shown (ok)', 'nothing shown (ok)'), False),
        ('missing comparison', check_log, re.sub(r'^display: comparison .*\n', '', g3c, flags=re.M), False),
        ('comparison attached to CPU update', check_log, g3c.replace('comparison 1', 'comparison 2'), False),
        ('comparison with no coverage', check_log, g3c.replace('200 pixels', '0 pixels'), False),
        ('wrong pixel', check_log, g3c.replace('0 wrong', '1 wrong'), False),
        ('modified pixel outside the drawing', check_log, g3c.replace('0 outside', '1 outside'), False),
        ('wrong pixel cap', check_log, g3c.replace('32768 pixels', '32769 pixels'), False),
    ]
    for name, gld, display, want in g3c_cases:
        cases.append(('g3c, ' + name, 'show', gld, display, want, False, True))
    failures = 0
    for name, mode, gld, display, want, *options in cases:
        result = facts(mode, [gld], display, *options)
        got = all(ok for _, ok in result)
        if got != want:
            failures += 1
            print('FAIL selftest: %s: %s' % (name, [t for t, ok in result if not ok]))
    print('selftest %s (%d cases)' % ('PASS' if not failures else 'FAIL', len(cases)))
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
