#!/usr/bin/env python3
"""Check and summarize logs of the logging GLD (XenosGLD, format in xenos_gld_log.c).

  xenos-gld-log.py FILE...       check every line, print a summary
  xenos-gld-log.py --selftest    parse made-up logs, right and wrong
"""
import os, sys

WORDS = {'C': 9, 'R': 1, 'V': 4, 'I': 14, 'A': None, 'F': 13, 'L': 1, 'N': 1, 'E': 0}
HERE = os.path.dirname(os.path.abspath(__file__))

def names():
    path = os.path.join(HERE, '..', '..', 'XenosGLD', 'src', 'gld_exports.def')
    return [l[11:-2] for l in open(path) if l.startswith('GLD_EXPORT(')]

class BadLog(Exception):
    pass

def parse(text, known):
    """Return (pid, program, limit, entries); entries sorted by sequence number."""
    lines = text.split('\n')
    if lines[-1]:
        raise BadLog('last line is cut off')
    lines.pop()
    if not lines:
        raise BadLog('empty')
    head = lines[0].split(' ', 4)
    if len(head) != 5 or head[:2] != ['XGLD', '1'] or not head[2].isdigit() or not head[3].isdigit():
        raise BadLog('bad header: ' + lines[0])
    limit, entries = int(head[3]), []
    for n, l in enumerate(lines[1:], 2):
        f = l.split(' ')
        if len(f) < 5 or f[0] not in WORDS:
            raise BadLog('line %d: %s' % (n, l))
        try:
            seq, us, thread = int(f[1]), int(f[2]), int(f[3], 16)
            words = [int(x, 16) for x in f[5:]]
        except ValueError:
            raise BadLog('line %d: not a number: %s' % (n, l))
        if f[0] == 'E':
            if f[4] not in known and f[4] != 'stock-not-loaded':
                raise BadLog('line %d: unknown error %s' % (n, f[4]))
        elif f[4] not in known:
            raise BadLog('line %d: unknown function %s' % (n, f[4]))
        if WORDS[f[0]] is not None and len(words) != WORDS[f[0]]:
            raise BadLog('line %d: %d words' % (n, len(words)))
        if any(w > 0xffffffff for w in words):
            raise BadLog('line %d: word too large' % n)
        entries.append((seq, us, thread, f[0], f[4], words))
    entries.sort(key=lambda e: e[0])
    seen = [e[0] for e in entries]
    if len(set(seen)) != len(seen):
        raise BadLog('a sequence number appears twice')
    inside = [s for s in seen if s <= limit]
    if inside != list(range(1, len(inside) + 1)) or (len(seen) > len(inside) and len(inside) != limit):
        raise BadLog('a sequence number is missing')
    return int(head[2]), head[4], limit, entries

def summary(pid, program, limit, entries):
    out = ['pid %d, %s, %d lines' % (pid, program, len(entries))]
    calls, counted, results = {}, {}, {}
    for seq, us, thread, kind, name, w in entries:
        if kind == 'C': calls[name] = calls.get(name, 0) + 1
        elif kind in 'LN': counted[name] = max(counted.get(name, 0), w[0])
        elif kind == 'R': results.setdefault(name, {}).setdefault(w[0], 0); results[name][w[0]] += 1
        elif kind == 'V': out.append('version %d.%d.%d, renderer 0x%x' % tuple(w))
        elif kind == 'I': out.append('renderer 0x%x flags 0x%x buffers 0x%x colour 0x%x depth 0x%x stencil 0x%x '
                                     'video memory %d MB' % (w[1], w[2], w[3], w[4], w[6], w[7], w[12]))
        elif kind == 'A': out.append('attributes ' + ' '.join(str(x) for x in w))
        elif kind == 'F': out.append('%s: format renderer 0x%x flags 0x%x colour 0x%x depth 0x%x stencil 0x%x '
                                     'display mask 0x%x' % (name, w[1], w[2], w[4], w[6], w[7], w[12]))
        elif kind == 'E': out.append('STOCK RENDERER NOT USABLE: ' + name)
    for name in sorted(set(calls) | set(counted)):
        out.append('%6d %s%s' % (max(calls.get(name, 0), counted.get(name, 0)), name, ''.join(
            ', result 0x%x x%d' % r for r in sorted(results.get(name, {}).items()))))
    return '\n'.join(out)

def selftest():
    known = names()
    args = ' '.join(['0'] * 9)
    good = ('XGLD 1 77 4 /a program\nC 1 5 a0 gldGetVersion %s\nV 2 6 a0 gldGetVersion 2 4 b 200\n'
            'C 4 9 b1 gldFlush %s\nR 3 7 a0 gldGetVersion 1\nN 7 12 a0 gldFlush 900\n') % (args, args)
    failures = 0
    def expect(ok, what):
        nonlocal failures
        if not ok: failures += 1; print('FAIL', what)
    expect(len(known) == 63 and len(set(known)) == 63, '63 names')
    pid, program, limit, entries = parse(good, known)
    expect((pid, program, limit) == (77, '/a program', 4), 'header')
    expect([e[0] for e in entries] == [1, 2, 3, 4, 7], 'order')
    text = summary(pid, program, limit, entries)
    expect('version 2.4.11, renderer 0x200' in text and '  2304 gldFlush' in text and 'result 0x1 x1' in text, text)
    for what, old, new in (
            ('cut off', good, good[:-1]), ('empty', good, ''), ('header', 'XGLD 1', 'XGLD 2'),
            ('limit', '77 4', '77 x'), ('kind', 'C 1', 'Q 1'), ('function', 'C 1 5 a0 gldGetVersion', 'C 1 5 a0 gldFoo'),
            ('words', 'R 3 7 a0 gldGetVersion 1', 'R 3 7 a0 gldGetVersion'),
            ('words', 'V 2 6 a0 gldGetVersion 2 4 b', 'V 2 6 a0 gldGetVersion 2 4'),
            ('gap', 'R 3 7 a0 gldGetVersion 1\n', ''), ('twice', 'R 3', 'R 2'), ('number', 'b 200', 'b 20g'),
            ('size', 'b 200', 'b 200000000'), ('short', 'N 7 12 a0 gldFlush 900', 'N 7 12'),
            ('error', 'N 7 12 a0 gldFlush 900', 'E 7 12 a0 something')):
        bad = good.replace(old, new, 1)
        try: parse(bad, known); expect(False, 'accepted: ' + what)
        except BadLog: pass
    print('FAIL' if failures else 'PASS', 'xenos-gld-log selftest')
    return failures != 0

if __name__ == '__main__':
    if sys.argv[1:] == ['--selftest']:
        sys.exit(selftest())
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    bad = 0
    for path in sys.argv[1:]:
        try: print(summary(*parse(open(path).read(), names())))
        except BadLog as e: bad = 1; print('%s: BAD LOG: %s' % (path, e))
    sys.exit(bad)
