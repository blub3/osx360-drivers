#!/usr/bin/env python3
"""Check and summarize logs of the logging GLD (XenosGLD, format in xenos_gld_log.c).

  xenos-gld-log.py FILE...       check every line, print a summary
  xenos-gld-log.py --program NAME FILE...   also require a complete run by NAME (plan step 4.1b)
  xenos-gld-log.py --compositor PID FILE...   what WindowServer PID asked of the hybrid (plan step 4.4, s4)
  xenos-gld-log.py --refused PID FILE...   the same for s4b: surface drawables asked, each one refused
  xenos-gld-log.py --selftest    parse made-up logs, right and wrong
"""
import os, sys

WORDS = {'C': 9, 'R': 1, 'V': 4, 'I': 14, 'A': None, 'F': 13, 'L': 1, 'N': 1, 'E': 0, 'H': None, 'D': None, 'S': 2}
# D and S: the dispatch slots of the G-01 build (XenosGLD/src/xenos_gld_slots.h); their names are not functions
SLOT_NAMES = {'D': ('table', 'taken', 'full'), 'S': ('slot',)}
SLOT_DISPATCH = {0x00: 'accum', 0x04: 'clear', 0x08: 'read pixels', 0x0c: 'draw pixels', 0x10: 'copy pixels', 0x14: 'bitmap',
                 0x18: 'points', 0x1c: 'lines', 0x20: 'line strip', 0x24: 'line loop', 0x28: 'polygon', 0x2c: 'triangles',
                 0x30: 'triangle fan', 0x34: 'triangle strip', 0x38: 'quads', 0x3c: 'quad strip', 0x40: 'points by pointers',
                 0x44: 'lines by pointers', 0x48: 'polygon by pointers', 0x4c: 'vertex buffer', 0x50: 'primitive buffer begin',
                 0x54: 'primitive buffer end', 0x58: 'finish', 0x5c: 'flush', 0x60: 'swap', 0x64: 'nothing', 0x70: 'vertex array',
                 0x74: 'copy into a texture', 0x78: 'change part of a texture', 0x7c: 'mipmaps', 0x80: 'buffer data'}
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
        if f[0] in SLOT_NAMES:
            if f[4] not in SLOT_NAMES[f[0]]:
                raise BadLog('line %d: unknown %s line %s' % (n, f[0], f[4]))
            if f[0] == 'D' and len(words) != {'table': len(words) if 2 <= len(words) <= 65 else -1, 'taken': 3, 'full': 1}[f[4]]:
                raise BadLog('line %d: %d words' % (n, len(words)))
        elif f[0] == 'E':
            if f[4] not in known and f[4] not in ('stock-not-loaded', 'slots-no-image', 'slots-no-text'):
                raise BadLog('line %d: unknown error %s' % (n, f[4]))
        elif f[4] not in known:
            raise BadLog('line %d: unknown function %s' % (n, f[4]))
        if WORDS[f[0]] is not None and len(words) != WORDS[f[0]]:
            raise BadLog('line %d: %d words' % (n, len(words)))
        if f[0] == 'H' and (f[4], len(words)) not in (('gldChoosePixelFormat', 3), ('gldGetRendererInfo', 2), ('gldAttachDrawable', 3)):
            raise BadLog('line %d: H line of %s with %d words' % (n, f[4], len(words)))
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
                                     'video memory %d bytes' % (w[1], w[2], w[3], w[4], w[6], w[7], w[12]))
        elif kind == 'A': out.append('attributes ' + ' '.join(str(x) for x in w))
        elif kind == 'F': out.append('%s: format renderer 0x%x flags 0x%x colour 0x%x depth 0x%x stencil 0x%x '
                                     'display mask 0x%x' % (name, w[1], w[2], w[4], w[6], w[7], w[12]))
        elif kind == 'H': out.append('HYBRID ' + (name + ': %d formats, %d fit, stock result 0x%x' % tuple(w) if name == 'gldChoosePixelFormat' else name + ': type 0x%x passed on as 0x%x, stock result 0x%x' % tuple(w) if name == 'gldAttachDrawable' else name + ': video memory %d, now %d bytes' % tuple(w)))
        elif kind == 'E': out.append(('SLOTS NOT COUNTED: ' if name.startswith('slots-') else 'STOCK RENDERER NOT USABLE: ') + name)
    for name in sorted(set(calls) | set(counted)):
        out.append('%6d %s%s' % (max(calls.get(name, 0), counted.get(name, 0)), name, ''.join(
            ', result 0x%x x%d' % r for r in sorted(results.get(name, {}).items()))))
    out.extend(slot_summary(entries))
    return '\n'.join(out)

def slots(entries):
    """G-01: (calls per slot, the slots ever taken, tables, contexts beyond the stubs, lost calls)."""
    total, taken, tables, full, lost = {}, set(), [], 0, 0
    for seq, us, thread, kind, name, w in entries:
        if kind == 'S':
            if w[0] == 0xffffffff: lost = max(lost, w[1])
            else: total[w[0]] = max(total.get(w[0], 0), w[1])
        elif kind == 'D' and name == 'taken':
            taken |= {i for i in range(32) if w[1] >> i & 1} | {32 + i for i in range(32) if w[2] >> i & 1}
        elif kind == 'D' and name == 'table': tables.append(w)
        elif kind == 'D' and name == 'full': full += 1
    return total, taken, tables, full, lost

def slot_summary(entries):
    total, taken, tables, full, lost = slots(entries)
    if not (total or taken or tables or full or lost): return []
    out = ['dispatch slots: %d tables, %d taken, %d called%s%s' % (len(tables), len(taken), len(total),
           ', CONTEXTS NOT COUNTED %d' % full if full else '', ', LOST CALLS %d' % lost if lost else '')]
    for slot in sorted(taken | set(total)):
        out.append('%8d slot %2d (+0x%02x) %s%s' % (total.get(slot, 0), slot, slot * 4, SLOT_DISPATCH.get(slot * 4, '?'),
                                                    '' if slot in taken else ' (CALLED, NEVER TAKEN)'))
    return out

def complete(program, entries, wanted):
    """What a full off-screen run must show (step 4.1b); returns the list of what is missing."""
    bad = []
    calls = [e[4] for e in entries if e[3] == 'C']
    if program.rsplit('/', 1)[-1] != wanted: bad.append('program is ' + program)
    if calls[:2] != ['gldInitializeLibrary', 'gldGetVersion']: bad.append('does not start with gldInitializeLibrary, gldGetVersion')
    if [e[5] for e in entries if e[3] == 'V'] != [[2, 4, 11, 0x200]]: bad.append('not one version 2.4.11, renderer 0x200')
    for kind, name in (('I', 'renderer record'), ('A', 'attribute list')):
        if not any(e[3] == kind for e in entries): bad.append('no ' + name)
    if not any(e[3] == 'F' and e[4] == 'gldChoosePixelFormat' for e in entries): bad.append('no pixel format')
    created = [e[5][0] for e in entries if e[3] == 'R' and e[4] == 'gldCreateContext']
    if not created or any(created): bad.append('gldCreateContext results %s' % created)
    if 'gldAttachDrawable' not in calls: bad.append('no gldAttachDrawable')
    # gldFlush and gldFinish are only called for further renderers of a context (GLEngine, glFinish_Exec).
    if calls.count('gldInitDispatch') != len(created): bad.append('gldInitDispatch %d times, %d contexts' % (calls.count('gldInitDispatch'), len(created)))
    if 'gldUpdateDispatch' not in calls: bad.append('no gldUpdateDispatch')
    if any(e[3] == 'E' for e in entries): bad.append('an E line')
    return bad

def compositor(pid, program, entries, server, refused=False):
    """What WindowServer asked of the hybrid (plan step 4.4, s4): a list of facts, each (text, as in step 4.2b)."""
    facts, calls, results = [], {}, {}
    for e in entries:
        if e[3] == 'C': calls[e[4]] = calls.get(e[4], 0) + 1
        elif e[3] in 'LN': calls[e[4]] = max(calls.get(e[4], 0), e[5][0])
        elif e[3] == 'R': results.setdefault(e[4], []).append(e[5][0])
    def fact(text, ok): facts.append((text, bool(ok)))
    fact('program %s, process %d' % (program.rsplit('/', 1)[-1], pid), program.endswith('/CoreGraphics.framework/Resources/WindowServer') and pid == server)
    chosen = [e[5] for e in entries if e[3] == 'H' and e[4] == 'gldChoosePixelFormat']
    fact('compositor formats asked %d times, fitting %s' % (len(chosen), [w[1] for w in chosen]), chosen and all(w[1] and w[2] == 0 for w in chosen))
    memory = [e[5][1] for e in entries if e[3] == 'H' and e[4] == 'gldGetRendererInfo']
    fact('video memory reported %s' % sorted(set(memory)), memory and set(memory) == {32 << 20})
    made = results.get('gldCreateContext', [])
    fact('contexts created %d, results %s' % (len(made), ['0x%x' % r for r in made]), made == [0])
    for name, wanted in (('gldCreateShared', 1), ('gldCreateTexture', 32), ('gldCreatePipelineProgram', 2), ('gldCreateVertexArray', 1)):
        fact('%s %d (4.2b: %d)' % (name, calls.get(name, 0), wanted), calls.get(name, 0) == wanted)
    types = {}
    for e in entries:
        if e[3] == 'C' and e[4] == 'gldAttachDrawable': types[e[5][2]] = types.get(e[5][2], 0) + 1
    answers = sorted(set(results.get('gldAttachDrawable', [])))
    hybrid = [e[5] for e in entries if e[3] == 'H' and e[4] == 'gldAttachDrawable']
    given = results.get('gldAttachDrawable', [])
    shown = sum(types.values())          # calls in full; more may only be counted
    good = not calls.get('gldAttachDrawable', 0)
    if refused:
        good = (shown > 0 and set(types) == {0x50} and set(given) == {0x2715} and len(given) >= shown and
                len(hybrid) == len(given) and all(w == [0x50, 0x36, 0x2715] for w in hybrid))
        fact('hybrid refusals %d of %d answers, stock answers %s' % (len(hybrid), len(given), sorted(set('0x%x' % w[2] for w in hybrid))), good)
    fact('drawables asked %d%s' % (calls.get('gldAttachDrawable', 0), ''.join(', type 0x%x x%d' % t for t in sorted(types.items())) +
         (', answers ' + ' '.join('0x%x' % a for a in answers) if answers else '')), good)
    fact('E lines %d' % sum(e[3] == 'E' for e in entries), not any(e[3] == 'E' for e in entries))
    return facts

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
    hybrid = parse(good.replace('N 7 12 a0 gldFlush 900', 'H 7 12 a0 gldChoosePixelFormat 3 1 0'), known)
    expect('HYBRID gldChoosePixelFormat: 3 formats, 1 fit, stock result 0x0' in summary(*hybrid), 'hybrid line')
    hybrid = parse(good.replace('N 7 12 a0 gldFlush 900', 'H 7 12 a0 gldAttachDrawable 50 36 2715'), known)
    expect('HYBRID gldAttachDrawable: type 0x50 passed on as 0x36, stock result 0x2715' in summary(*hybrid), 'hybrid drawable line')
    expect('version 2.4.11, renderer 0x200' in text and '  2304 gldFlush' in text and 'result 0x1 x1' in text, text)
    # G-01's slot lines: totals are the last (largest) S line of a slot; a slot called but never taken is marked
    sl = good.replace('N 7 12 a0 gldFlush 900\n', 'N 7 12 a0 gldFlush 900\nD 5 1 a0 table 5000 1 2 3\nD 6 1 a0 taken 5000 4000 80000000\n'
                      'S 8 1 a0 slot e 10\nS 9 1 a0 slot e 25\nS 10 1 a0 slot 3f 2\nS 11 1 a0 slot 1 7\nS 12 1 a0 slot ffffffff 3\nD 13 1 a0 full 6000\n')
    sl = sl.replace('XGLD 1 77 4', 'XGLD 1 77 40')
    t = summary(*parse(sl, known))
    expect('dispatch slots: 1 tables, 2 taken, 3 called, CONTEXTS NOT COUNTED 1, LOST CALLS 3' in t and
           '      37 slot 14 (+0x38) quads' in t and '       2 slot 63 (+0xfc) ?' in t and 'slot  1 (+0x04) clear (CALLED, NEVER TAKEN)' in t, t)
    for what, old2, new2 in (('slot name', 'S 8 1 a0 slot', 'S 8 1 a0 slots'), ('slot words', 'S 8 1 a0 slot e 10', 'S 8 1 a0 slot e'),
                             ('taken words', 'taken 5000 4000 80000000', 'taken 5000 4000'), ('D name', 'D 6 1 a0 taken', 'D 6 1 a0 took'),
                             ('table words', 'table 5000 1 2 3', 'table')):
        try: parse(sl.replace(old2, new2, 1), known); expect(False, 'accepted: ' + what)
        except BadLog: pass
    for what, old, new in (
            ('cut off', good, good[:-1]), ('empty', good, ''), ('header', 'XGLD 1', 'XGLD 2'),
            ('limit', '77 4', '77 x'), ('kind', 'C 1', 'Q 1'), ('function', 'C 1 5 a0 gldGetVersion', 'C 1 5 a0 gldFoo'),
            ('words', 'R 3 7 a0 gldGetVersion 1', 'R 3 7 a0 gldGetVersion'),
            ('words', 'V 2 6 a0 gldGetVersion 2 4 b', 'V 2 6 a0 gldGetVersion 2 4'),
            ('gap', 'R 3 7 a0 gldGetVersion 1\n', ''), ('twice', 'R 3', 'R 2'), ('number', 'b 200', 'b 20g'),
            ('size', 'b 200', 'b 200000000'), ('short', 'N 7 12 a0 gldFlush 900', 'N 7 12'),
            ('error', 'N 7 12 a0 gldFlush 900', 'E 7 12 a0 something'),
            ('hybrid', 'N 7 12 a0 gldFlush 900', 'H 7 12 a0 gldFlush 1 2'),
            ('hybrid words', 'N 7 12 a0 gldFlush 900', 'H 7 12 a0 gldAttachDrawable 1 2'),
            ('hybrid words', 'N 7 12 a0 gldFlush 900', 'H 7 12 a0 gldChoosePixelFormat 1 2')):
        bad = good.replace(old, new, 1)
        try: parse(bad, known); expect(False, 'accepted: ' + what)
        except BadLog: pass
    full = ['C 1 1 a0 gldInitializeLibrary ' + args, 'C 2 2 a0 gldGetVersion ' + args, 'V 3 3 a0 gldGetVersion 2 4 b 200',
            'R 4 3 a0 gldGetVersion 1', 'I 5 4 a0 gldGetRendererInfo ' + ' '.join(['0'] * 14),
            'A 6 5 a0 gldChoosePixelFormat 35 8 20', 'F 7 5 a0 gldChoosePixelFormat ' + ' '.join(['0'] * 13),
            'R 8 6 a0 gldCreateContext 0', 'C 9 7 a0 gldAttachDrawable ' + args, 'C 10 8 a0 gldInitDispatch ' + args, 'C 11 9 a0 gldUpdateDispatch ' + args]
    def check(lines, name='gl-check'):
        pid, program, limit, entries = parse('XGLD 1 7 20000 /x/gl-check\n' + ''.join(
            ' '.join([l.split(' ')[0], str(i + 1)] + l.split(' ')[2:]) + '\n' for i, l in enumerate(lines)), known)
        return complete(program, entries, name)
    expect(check(full) == [], 'complete: %s' % check(full))
    expect(check(full, 'WindowServer'), 'other program accepted')
    expect(check(full[1:]) and check([full[1], full[0]] + full[2:]), 'order not checked')
    for k in (2, 4, 5, 6, 7, 8, 9, 10):
        expect(check(full[:k] + full[k+1:]), 'not missed: ' + full[k])
    expect(check(full + ['E 0 9 a0 stock-not-loaded']), 'E line accepted')
    expect(check(full[:7] + ['R 8 6 a0 gldCreateContext 2712'] + full[8:]), 'failed context accepted')
    expect(check(full + [full[9]]), 'extra gldInitDispatch accepted')
    expect(check(full[:2] + ['V 3 3 a0 gldGetVersion 2 4 a 200'] + full[3:]), 'wrong version accepted')
    ws = '/System/Library/Frameworks/ApplicationServices.framework/Frameworks/CoreGraphics.framework/Resources/WindowServer'
    c = lambda name, kind='C', words=args: '%s 0 1 a0 %s %s' % (kind, name, words)
    made = ([c('gldInitializeLibrary'), c('gldGetVersion'), c('gldChoosePixelFormat'), c('gldChoosePixelFormat', 'H', '3 1 0'),
             c('gldGetRendererInfo'), c('gldGetRendererInfo', 'H', '0 2000000'), c('gldCreateShared'), c('gldCreateContext'),
             c('gldCreateContext', 'R', '0')] + [c('gldCreateTexture')] * 32 + [c('gldCreatePipelineProgram')] * 2 + [c('gldCreateVertexArray')])
    def facts(lines, server=524, program=ws, refused=False):
        log = parse('XGLD 1 524 20000 %s\n' % program + ''.join(' '.join([l.split(' ')[0], str(i + 1)] + l.split(' ')[2:]) + '\n' for i, l in enumerate(lines)), known)
        return compositor(log[0], log[1], log[3], server, refused)
    expect(all(ok for _, ok in facts(made)), 'compositor: %s' % [t for t, ok in facts(made) if not ok])
    attach = lambda t: c('gldAttachDrawable', 'C', '0 1 %x 2 3 4 5 6 7' % t)
    for what, lines, text in (
            ('no format', made[:3] + made[4:], 'formats asked 0'), ('unfit', made[:3] + [c('gldChoosePixelFormat', 'H', '3 0 0')] + made[4:], 'fitting [0]'),
            ('failed chooser', made[:3] + [c('gldChoosePixelFormat', 'H', '3 1 2712')] + made[4:], 'formats'),
            ('memory', made[:5] + [c('gldGetRendererInfo', 'H', '0 20')] + made[6:], '[32]'), ('no memory', made[:5] + made[6:], 'reported []'),
            ('no context', made[:8] + made[9:], 'created 0'), ('failed context', made[:8] + [c('gldCreateContext', 'R', '2712')] + made[9:], '0x2712'),
            ('two contexts', made + [made[8]], 'created 2'), ('no shared', made[:6] + made[7:], 'gldCreateShared 0'),
            ('texture less', made[:9] + made[10:], 'gldCreateTexture 31'), ('program less', made[:41] + made[42:], 'gldCreatePipelineProgram 1'),
            ('no vertex array', made[:-1], 'gldCreateVertexArray 0'),
            ('drawable', made + [attach(0x50), attach(0x50), attach(0x36), c('gldAttachDrawable', 'R', '2715')], 'asked 3, type 0x36 x1, type 0x50 x2, answers 0x2715'),
            ('E line', made + ['E 0 1 a0 stock-not-loaded'], 'E lines 1')):
        wrong = [t for t, ok in facts(lines) if not ok]
        expect(len(wrong) == 1 and text in wrong[0], 'compositor %s: %s' % (what, wrong))
    expect([ok for _, ok in facts(made, 525)].count(False) == 1 and [ok for _, ok in facts(made, 524, '/x/WindowServer')].count(False) == 1, 'compositor: other process')
    one = [attach(0x50), c('gldAttachDrawable', 'H', '50 36 2715'), c('gldAttachDrawable', 'R', '2715')]
    for count in (1, 3):
        expect(all(ok for _, ok in facts(made + one * count, refused=True)), 'refused: %s' % facts(made + one * count, refused=True))
    expect(all(ok for _, ok in facts(made + one * 2 + one[1:] + [c('gldAttachDrawable', 'L', '4')], refused=True)), 'refused: a counted call')
    for what, lines in (('none', []), ('display', one + [attach(0x36)] + one[1:]), ('attached', one[:2] + [c('gldAttachDrawable', 'R', '2')]),
                        ('no answer', one[:2]), ('the last one unanswered', one + [one[0]]), ('not by the hybrid', [one[0], one[2]]), ('one not by the hybrid', one + [one[0], one[2]]),
                        ('stock attached', [one[0], c('gldAttachDrawable', 'H', '50 36 2'), one[2]]), ('surface passed on', [one[0], c('gldAttachDrawable', 'H', '50 50 2715'), one[2]]),
                        ('other answer', one[:2] + [c('gldAttachDrawable', 'R', '271a')])):
        wrong = [t for t, ok in facts(made + lines, refused=True) if not ok]
        expect(len(wrong) == 2 and all('drawables' in t or 'refusals' in t for t in wrong), 'refused %s: %s' % (what, wrong))
    expect([ok for _, ok in facts(made[:-1] + one, refused=True)].count(False) == 1, 'refused: the rest is checked')
    many = facts(made + [c('gldCreateTexture', 'L', '40')])
    expect(any('gldCreateTexture 64' in t for t, _ in many), 'compositor: counted calls %s' % many)
    print('FAIL' if failures else 'PASS', 'xenos-gld-log selftest')
    return failures != 0

if __name__ == '__main__':
    if sys.argv[1:] == ['--selftest']:
        sys.exit(selftest())
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    bad, paths, wanted = 0, sys.argv[1:], None
    if paths[0] == '--program':
        wanted, paths = paths[1], paths[2:]
    if paths[0] in ('--compositor', '--refused'):
        refused = paths[0] == '--refused'
        server, paths = int(paths[1]), paths[2:]
        for path in paths:
            try:
                log = parse(open(path).read(), names())
                facts = compositor(log[0], log[1], log[3], server, refused)
                for text, ok in facts: print(text + ('' if ok else '   <- not as %s' % ('expected in s4b' if refused else 'in 4.2b')))
                print(('as ' if all(ok for _, ok in facts) else 'NOT as ') + ('expected in s4b' if refused else 'in 4.2b'))
                bad |= not all(ok for _, ok in facts)
            except (BadLog, OSError) as e: bad = 1; print('%s: BAD LOG: %s' % (path, e))
        sys.exit(bad)
    for path in paths:
        try:
            log = parse(open(path).read(), names())
            print(summary(*log))
            missing = complete(log[1], log[3], wanted) if wanted else []
            if missing: bad = 1; print('%s: INCOMPLETE: %s' % (path, '; '.join(missing)))
        except BadLog as e: bad = 1; print('%s: BAD LOG: %s' % (path, e))
    sys.exit(bad)
