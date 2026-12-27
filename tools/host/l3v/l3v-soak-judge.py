#!/usr/bin/env python3
"""l3v-soak-judge.py (platform, 2026-12-27): the judge of l3v-soak.sh (queue row 226, V6). Run it with python3 -I.

    l3v-soak-judge.py sc1 REC_LIVE HB_LOG     SC-1's watch, every 10 s while the night runs: prints OK, WAIT (the
        heartbeat is older than 30 s: the runner decides about a hang) or BREAK and the reason. From the recorder's
        TEMP lines (every 10 s, hundredths of a degree C): CPU 80.00, GPU 76.00, eDRAM 71.00, chassis 50.00 reached;
        a rise of more than 5.00 in 60 s; the SMC's reply count not risen in 60 s; no TEMP line for 120 s
    l3v-soak-judge.py loads LOOK              the loads at a look (its LOADS line): BREAK when a cgbench run or an
        avmig round ended with an exit code other than 0
    l3v-soak-judge.py final OUTDIR            the morning's verdict, N1 to N5 (criteria written before the run):
        N1 no hang: the runner's exit 0 with TIME UP (not ended early), no STOP of the soak, every look answered,
           and the longest heartbeat gap at most HB_GAP_MAX s (soak.env; 60 for the row; 300 s is the runner's hang)
        N2 every look's V3 PASS (counters 0, EmulatedUser and ColdClaimed risen since the look before, no new
           EXC_BAD_INSTRUCTION or other crash report, 0 "Illegal instruction", the GUI, no panic, SC-1's limits),
           at least one look per LOOK_S of the main watch less one (unless the night ended early), and V3 from the
           start to the end PASS
        N3 SC-1's watch never broke, and the night's highest temperatures (recorded)
        N4 the load ran: fork-storm at least 10 bursts a minute of the main watch; each cgbench loop and the avmig
           loop at least one finished run an hour (at least 1), every run exit 0; every finished avmig round's
           lines but S and "I hw.model" equal to the G5's reference (avmig 7aa788b, 6 threads x 20,000); no
           "Illegal instruction" in the loads' output or load.err
        N5 HEALTH PASS at the end
"""
import math
import os
import re
import sys

LIMITS = (('cpu', 8000), ('gpu', 7600), ('edram', 7100), ('chassis', 5000))


def temps(path):
    rows = []
    try:
        for line in open(path, errors='replace'):
            m = re.match(r'(\d+) TEMP \S+ (.*)$', line.strip())
            if m:
                kv = dict(x.split('=', 1) for x in m.group(2).split() if '=' in x)
                rows.append((int(m.group(1)), kv))
    except OSError:
        pass
    return rows


def last_hb(path):
    t = None
    try:
        for line in open(path, errors='replace'):
            f = line.split()
            if len(f) >= 4 and f[2] == 'HB' and f[0].isdigit():
                t = int(f[0])
    except OSError:
        pass
    return t


def sc1(rec, hb, now=None):
    import time
    now = now or int(time.time())
    rows, h = temps(rec), last_hb(hb)
    if h is None or now - h > 30:
        return 'WAIT the heartbeat is %s s old: the runner decides' % ('-' if h is None else now - h)
    if not rows or now - rows[-1][0] > 120:
        return 'BREAK no TEMP line for 120 s (the last %s s ago)' % ('-' if not rows else now - rows[-1][0])
    t, kv = rows[-1]
    for name, lim in LIMITS:
        v = kv.get(name, '-')
        if not v.isdigit():
            return 'BREAK %s not read (%s)' % (name, v)
        if int(v) >= lim:
            return 'BREAK %s %.2f reached the limit %.2f' % (name, int(v) / 100, lim / 100)
    for name, _ in LIMITS:
        old = [int(k[name]) for s, k in rows if t - 60 <= s < t and k.get(name, '').isdigit()]
        if old and int(kv[name]) - min(old) > 500:
            return 'BREAK %s rose %.2f in 60 s (%.2f to %.2f)' % (name, (int(kv[name]) - min(old)) / 100,
                                                                  min(old) / 100, int(kv[name]) / 100)
    rep = kv.get('replies', '-')
    older = [k.get('replies') for s, k in rows if s <= t - 60]
    if older and older[-1] == rep:
        return 'BREAK the SMC gave no reply in 60 s (replies %s)' % rep
    return 'OK %s' % ' '.join('%s=%s' % (n, kv.get(n)) for n, _ in LIMITS)


def loads_line(path):
    for line in open(path, errors='replace'):
        if line.startswith('LOADS '):
            f = line.split()[1:]
            return {f[i]: f[i + 1] for i in range(0, len(f) - 1, 2)}
    return None


def loads(path):
    d = loads_line(path)
    if d is None:
        return 'BREAK no LOADS line'
    if d.get('cgexit') != '0' or d.get('avexit') != '0':
        return 'BREAK a load ended badly: cgbench runs with an exit other than 0: %s of %s; avmig rounds: %s of %s' % (
            d.get('cgexit'), d.get('cgruns'), d.get('avexit'), d.get('avruns'))
    return 'OK cgbench runs %s, avmig rounds %s, bursts %s' % (d.get('cgruns'), d.get('avruns'), d.get('bursts'))


def read(path):
    try:
        return open(path, errors='replace').read()
    except OSError:
        return None


def rounds(text):
    """avmig.txt: {n: (exit or None, [lines])} for each ROUND n."""
    res, cur = {}, None
    for line in (text or '').splitlines():
        m = re.match(r'ROUND (\d+) start ', line)
        if m:
            cur = int(m.group(1)); res[cur] = [None, []]; continue
        m = re.match(r'ROUND (\d+) exit (\d+) ', line)
        if m and int(m.group(1)) in res:
            res[int(m.group(1))][0] = int(m.group(2)); cur = None; continue
        if cur is not None and not line.startswith('LOOP END'):
            res[cur][1].append(line)
    return res


def comparable(lines):
    return [l for l in lines if l.strip() and not l.startswith('S\t') and not l.startswith('I\thw.model\t')]


def final(out):
    env = dict(l.strip().split('=', 1) for l in open(os.path.join(out, 'soak.env')) if '=' in l)
    gapmax, look_s, main_s = int(env.get('HB_GAP_MAX', 60)), int(env.get('LOOK_S', 900)), int(env.get('MAIN_S', 0))
    mins = main_s / 60
    ok, bad, n = True, [], 0

    def check(tag, good, text):
        nonlocal ok, n
        n += 1
        print('%s %s %s' % ('PASS' if good else 'FAIL', tag, text))
        if not good:
            ok = False
            bad.append(tag)

    run = read(os.path.join(out, 'run.log')) or ''
    soak = read(os.path.join(out, 'soak.log')) or ''
    code = (read(os.path.join(out, 'exit.code')) or '-').strip()
    stops = [l for l in soak.splitlines() if ' STOP: ' in l]
    gaps, prev = [], None
    for line in (read(os.path.join(out, 'hb.log')) or '').splitlines():
        f = line.split()
        if len(f) >= 4 and f[2] == 'HB' and f[0].isdigit():
            if prev is not None:
                gaps.append(int(f[0]) - prev)
            prev = int(f[0])
    g = max(gaps) if gaps else None
    endnow = 'END NOW' in run
    lres = re.findall(r'^\S+ \S+ LOOK (\d+): (.*)$', soak, re.M)
    silent = [k for k, v in lres if v.startswith('no answer')]
    check('N1', code == '0' and 'TIME UP' in run and not endnow and not stops and not silent and g is not None
          and g <= gapmax, 'the runner exit %s%s; %d heartbeats, the longest gap %s s (limit %d); %d looks without an '
          'answer%s' % (code, ', ended early by OUTDIR/.endnow' if endnow else ', TIME UP' if 'TIME UP' in run else
                        ', no TIME UP', len(gaps) + (prev is not None), g, gapmax, len(silent),
                        '; ' + '; '.join(s.split(' STOP: ', 1)[1] for s in stops) if stops else ''))
    answered = [(k, v) for k, v in lres if not v.startswith('no answer')]
    lbad = ['%s: %s' % (k, v[:120]) for k, v in answered if 'RESULT V3 PASS' not in v]
    want = 0 if stops or endnow else max(0, int(main_s // look_s) - 1)   # a night ended early: N1 has failed
    endv3 = read(os.path.join(out, 'end.v3')) or ''
    check('N2', not lbad and len(answered) >= want and 'RESULT V3 PASS' in endv3,
          '%d looks answered (at least %d wanted), %d not PASS; V3 from the start to the end: %s%s' % (
              len(answered), want, len(lbad), (re.findall(r'RESULT V3 \w+.*', endv3) or ['missing'])[0],
              '; ' + '; '.join(lbad[:3]) if lbad else ''))
    rows = temps(os.path.join(out, 'rec-live.txt'))
    hi = {nm: max([int(k[nm]) for _, k in rows if k.get(nm, '').isdigit()] or [0]) for nm, _ in LIMITS}
    sc = [s for s in stops if 'SC-1' in s]
    check('N3', not sc and bool(rows), "SC-1's watch: %d TEMP lines, %s; the night's highest: %s" % (
        len(rows), 'never broke' if not sc else 'BROKE', ' '.join('%s %.2f' % (k, v / 100) for k, v in hi.items())))
    x = os.path.join(out, 'x')
    probs = []
    bursts = len(re.findall(r' B\d+ done$', read(os.path.join(out, 'load.txt')) or '', re.M))
    if bursts < 10 * mins:
        probs.append('fork-storm %d bursts (at least %d)' % (bursts, math.ceil(10 * mins)))
    per = max(1, math.ceil(mins / 60))
    for i in (1, 2, 3):
        t = read(os.path.join(x, 'cg%d.txt' % i)) or ''
        ex = re.findall(r'^EXIT \d+ (\d+) ', t, re.M)
        if len(ex) < per or any(e != '0' for e in ex):
            probs.append('cgbench loop %d: %d runs, exits %s' % (i, len(ex), ','.join(sorted(set(ex))) or '-'))
    ref = comparable((read(os.path.join(out, 'frozen', 'avmig-ref.txt')) or '').splitlines())
    rd = rounds(read(os.path.join(x, 'avmig.txt')))
    fin = {k: v for k, v in rd.items() if v[0] is not None}
    notzero = sorted(k for k, v in fin.items() if v[0] != 0)
    differ = sorted(k for k, v in fin.items() if v[0] == 0 and comparable(v[1]) != ref)
    if not ref:
        probs.append('no avmig reference')
    if len(fin) < per or notzero or differ:
        probs.append('avmig: %d rounds finished, exit not 0 in %s, lines unlike the reference in %s' % (
            len(fin), notzero or '-', differ or '-'))
    ill = sum((read(os.path.join(x, f)) or '').count('Illegal instruction')
              for f in ('cg1.txt', 'cg2.txt', 'cg3.txt', 'avmig.txt', 'load.err'))
    if ill:
        probs.append('%d "Illegal instruction" in the loads\' output' % ill)
    models = sorted({l.split('\t')[2] for v in rd.values() for l in v[1] if l.startswith('I\thw.model\t')})
    check('N4', not probs, 'the load: %d bursts in %.0f min, cgbench runs %s, avmig rounds %d (hw.model %s)%s' % (
        bursts, mins, '/'.join(str(len(re.findall(r'^EXIT ', read(os.path.join(x, 'cg%d.txt' % i)) or '', re.M)))
                                for i in (1, 2, 3)), len(fin), ','.join(models) or '-',
        '; ' + '; '.join(probs) if probs else ''))
    h = [l for l in (read(os.path.join(out, 'health-end.txt')) or '').splitlines() if l.startswith('HEALTH')]
    check('N5', bool(h) and h[-1] == 'HEALTH PASS', 'the end: %s' % (h[-1] if h else 'no HEALTH line'))
    cn = read(os.path.join(out, 'crash-new.txt'))
    print('REC new crash reports: %s' % ('none' if cn is not None and not cn.strip() else
                                         'unread' if cn is None else '%d lines' % len(cn.splitlines())))
    print('RESULT V6 %s (%d criteria%s)' % ('PASS' if ok else 'FAIL', n, '; failed: ' + ', '.join(bad) if bad else ''))
    return 0 if ok else 1


def main(a):
    if len(a) >= 3 and a[0] == 'sc1':
        r = sc1(a[1], a[2])
    elif len(a) >= 2 and a[0] == 'loads':
        r = loads(a[1])
    elif len(a) >= 2 and a[0] == 'final':
        return final(a[1])
    else:
        print(__doc__)
        return 2
    print(r)
    return 0 if r.startswith(('OK', 'WAIT')) else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
