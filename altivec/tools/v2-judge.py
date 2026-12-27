#!/usr/bin/env python3
"""V2 of queue row 224, and of a second S1: judges one step's three copies against the G5's reference.

    v2-judge.py STEP REFERENCE DIR [--estimates=FILE] [--hidden]
    v2-judge.py crash STEP DIR

STEP is cold, yield, avtest or avmig. DIR holds STEP-1.txt to STEP-3.txt and STEP-1.rc to STEP-3.rc (the exit
status of each copy). The rules: altivec/LOG.md (2026-12-27, "V2"); for avtest and the crash entries the lead's
decision 82 on altivec/docs/ALTIVEC-TO-DEFAULT.md, section 9 (D1, V2 for a second S1):

    cold, yield  every line that does not start with '#' equal to the reference's (61 of 61)
    avtest       the three outputs byte for byte equal to each other; every line that does not start with '#'
                 equal to the reference's, except vsl and vsr (set aside: the manual leaves their result open)
                 and the four estimates, which meet D1 element by element where they differ from the G5:
                   case 1  the exact value, in double precision from the float32 input, is finite and not zero,
                           and the copy's element is finite, not zero, and within the manual's bound of it:
                           relative 1/4096 (vrefp, vrsqrtefp), relative 1/16 (vexptefp), absolute 2^-5 (vlogefp);
                           denormal results included. With nj=1 a denormal input counts as a zero of its sign
                           (estcmp.py's arithmetic, copied here so the frozen judge is one file)
                   case 2  vexptefp with nj=0, the exact value a float32 denormal, the copy's element +0:
                           exactly 2 such elements per copy
                 every other differing element fails, and so does a line whose other fields (sat=) differ
    avmig        every line equal to the reference's, except the S line (the time) and the
                 'I hw.model' line (the machine's name)
    every copy   exit 0; an exit of 132 is named SIGILL

  Q2 of row 232 (the entry l3q, AltiVec usable but hw.vectorunit hidden; the row's criteria):
    avtest --estimates=FILE   every line that does not start with '#' and is not one of the four estimates
                 equal to the G5's (vsl and vsr included: on l3v they equalled the G5's), and the estimate lines
                 byte for byte equal to FILE's (l3v's of 12-27); no D1, no byte-identity demanded (shown)
    avmig --hidden            as avmig, and the 'I hw.vectorunit' line set aside from the G5 comparison but
                 required to read 0 (the hidden answer) in each copy

    crash        DIR/crash-new.txt holds the bytes the crash reports gained over the step, each file's part after
                 a line '=== FILE name'; DIR/STEP-1.pid to STEP-3.pid hold the copies' PIDs. Over avtest: exactly
                 two entries per copy, all in avtest.crash.log under that copy's PID, and nothing else: one
                 EXC_BAD_INSTRUCTION with frame 0 at 'av_self_illegal + 0', and one EXC_BAD_ACCESS at 0x100 with
                 frame 0 at 'av_stubs + 256'. Over the other steps: no entry. An entry whose PID, exception or
                 frame 0 cannot be read fails: the entry format (a line of asterisks between entries, 'PID:',
                 'Exception:', 'Codes: ... at 0x...', 'Thread N Crashed:' and its line '0 ...') is Tiger's as
                 remembered [i], to be checked against V2's own entries on the Xbox before a second S1. Prints
                 only the fields it read, never a path or a host name.

Prints one line per copy, then 'STEP PASS' or 'STEP FAIL why'. Exit 0 PASS, 1 FAIL, 2 a file is missing.
"""
import hashlib
import math
import os
import re
import struct
import sys

SET_ASIDE = ('vsl', 'vsr')
EST = ('vrefp', 'vrsqrtefp', 'vexptefp', 'vlogefp')
BOUND = {'vrefp': ('rel', 1 / 4096.0), 'vrsqrtefp': ('rel', 1 / 4096.0), 'vexptefp': ('rel', 1 / 16.0),
         'vlogefp': ('abs', 1 / 32.0)}
CASE2_PER_COPY = 2
SELF_ILL = ('EXC_BAD_INSTRUCTION', None, 'av_self_illegal + 0')
SELF_ACC = ('EXC_BAD_ACCESS', 0x100, 'av_stubs + 256')


def lines(path):
    with open(path, errors='replace') as f:
        return [l.rstrip('\n') for l in f]


def op_of(l):
    return l.split(' ', 1)[0]


def keep(step, ls, est_ref=None, hidden=False):
    if step in ('cold', 'yield'):
        return [l for l in ls if not l.startswith('#')]
    if step == 'avtest':
        aside = EST if est_ref is not None else SET_ASIDE + EST
        return [l for l in ls if not l.startswith('#') and op_of(l) not in aside]
    return [l for l in ls if not l.startswith('S\t') and not l.startswith('I\thw.model\t')
            and not (hidden and l.startswith('I\thw.vectorunit\t'))]


# estcmp.py's arithmetic
def lanes(hexs):
    raw = bytes.fromhex(hexs)
    return [struct.unpack('>I', raw[i:i + 4])[0] for i in range(0, 16, 4)]


def f32(bits):
    return struct.unpack('>f', struct.pack('>I', bits))[0]


def kind(bits):
    e, m = (bits >> 23) & 0xFF, bits & 0x7FFFFF
    if e == 0:
        return 'zero' if m == 0 else 'denormal'
    if e == 255:
        return 'inf' if m == 0 else 'nan'
    return 'normal'


def exact(op, x):
    try:
        if op == 'vrefp':
            return 1.0 / x
        if op == 'vrsqrtefp':
            return 1.0 / math.sqrt(x)
        if op == 'vexptefp':
            return 2.0 ** x
        if op == 'vlogefp':
            return math.log2(x)
    except (ZeroDivisionError, ValueError, OverflowError):
        return None
    return None


def as_f32_kind(v):
    try:
        return kind(struct.unpack('>I', struct.pack('>f', v))[0])
    except OverflowError:
        return 'inf'


def split_est(l):
    for sep in (' ~ ', ' > '):
        if sep in l:
            k, v = l.split(sep, 1)
            f = v.split()
            d = [x[2:] for x in f if x.startswith('d=')]
            return k, (d[0] if len(d) == 1 and len(d[0]) == 32 else None), ' '.join(x for x in f if not x.startswith('d='))
    return l, None, ''


def d1(ref_est, got_est, ins):
    """D1 on one copy's estimate lines. Returns (elements differing, case 1 count, case 2 inputs, worst error per
    op, failures as text)."""
    n, c1, c2, worst, bad = 0, 0, [], {}, []
    if len(ref_est) != len(got_est):
        return n, c1, c2, worst, ['%d estimate lines, the G5 has %d' % (len(got_est), len(ref_est))]
    for a, b in zip(ref_est, got_est):
        if a == b:
            continue
        ka, da, ra = split_est(a)
        kb, db, rb = split_est(b)
        if ka != kb or ra != rb or da is None or db is None:
            bad.append('line not comparable: G5 "%s", copy "%s"' % (a[:120], b[:120]))
            continue
        op = ka.split()[0]
        fld = dict(f.split('=', 1) for f in ka.split()[1:] if '=' in f)
        if fld.get('b') not in ins:
            bad.append('%s: input %s not found' % (ka, fld.get('b')))
            continue
        xs, dr, dc = lanes(ins[fld['b']]), lanes(da), lanes(db)
        for i in range(4):
            if dr[i] == dc[i]:
                continue
            n += 1
            x = f32(xs[i])
            if fld.get('nj') == '1' and kind(xs[i]) == 'denormal':
                x = math.copysign(0.0, x)
            ex = exact(op, x)
            c = dc[i]
            if ex is not None and math.isfinite(ex) and ex != 0 and kind(c) in ('normal', 'denormal'):
                kindb, lim = BOUND[op]
                e = abs(f32(c) - ex) if kindb == 'abs' else abs(f32(c) - ex) / abs(ex)
                if e <= lim:
                    c1 += 1
                    worst[op] = max(worst.get(op, 0.0), e)
                    continue
                bad.append('%s [%d] x=%.9g: exact %.9g, copy %08x (%.9g), error %.3g beyond %.3g' % (
                    ka, i, x, ex, c, f32(c), e, lim))
                continue
            if (op == 'vexptefp' and fld.get('nj') == '0' and ex is not None and as_f32_kind(ex) == 'denormal'
                    and c == 0):
                c2.append(x)
                continue
            bad.append('%s [%d] x=%.9g: exact %s, G5 %08x (%s), copy %08x (%s): neither case of D1' % (
                ka, i, x, '%.9g' % ex if ex is not None else 'none', dr[i], kind(dr[i]), c, kind(c)))
    return n, c1, c2, worst, bad


def judge(step, refp, d, est_refp=None, hidden=False):
    try:
        refraw = lines(refp)
        est_ref = lines(est_refp) if est_refp else None
    except OSError as e:
        print('%s FAIL the reference cannot be read: %s' % (step, e))
        return 2
    ref = keep(step, refraw, est_ref, hidden)
    ref_est = [l for l in refraw if not l.startswith('#') and op_of(l) in EST]
    ins = dict(l.split(' ', 2)[1:3] for l in refraw if l.startswith('in ') and len(l.split(' ', 2)) == 3)
    why, md5s = [], {}
    for k in (1, 2, 3):
        out, rcp = os.path.join(d, '%s-%d.txt' % (step, k)), os.path.join(d, '%s-%d.rc' % (step, k))
        try:
            rc = open(rcp).read().strip()
            raw = lines(out)
            md5s[k] = hashlib.md5(open(out, 'rb').read()).hexdigest()
        except OSError as e:
            print('copy %d: missing (%s)' % (k, e))
            why.append('copy %d missing' % k)
            continue
        got = keep(step, raw, est_ref, hidden)
        same = sum(1 for a, b in zip(ref, got) if a == b)
        note, est_bad = '', []
        if step == 'avtest' and est_ref is not None:
            got_est = [l for l in raw if not l.startswith('#') and op_of(l) in EST]
            eq = sum(1 for a, b in zip(est_ref, got_est) if a == b)
            note = ', estimate lines %d of %d equal to l3v\'s' % (eq, len(est_ref))
            if eq != len(est_ref) or len(got_est) != len(est_ref):
                why.append('copy %d: estimate lines %d of %d equal to l3v\'s%s' % (
                    k, eq, len(est_ref), '' if len(got_est) == len(est_ref) else ' (the copy has %d)' % len(got_est)))
                est_bad = ['l3v: %s | copy: %s' % (a[:70], b[:70]) for a, b in zip(est_ref, got_est) if a != b]
        elif step == 'avtest':
            set_aside = sum(1 for l in raw if not l.startswith('#') and op_of(l) in SET_ASIDE)
            got_est = [l for l in raw if not l.startswith('#') and op_of(l) in EST]
            n, c1, c2, worst, est_bad = d1(ref_est, got_est, ins)
            note = (', vsl and vsr set aside (%d lines); estimates: %d lines, %d elements differ from the G5: '
                    'case 1 %d (worst %s), case 2 %d (vexptefp nj=0 at x = %s), neither %d' % (
                        set_aside, len(got_est), n, c1,
                        ', '.join('%s %.3g' % (o, worst[o]) for o in EST if o in worst) or 'none',
                        len(c2), ', '.join('%.9g' % x for x in c2) or '-', len(est_bad)))
            if est_bad:
                why.append('copy %d: %d estimate elements meet neither case of D1' % (k, len(est_bad)))
            if len(c2) != CASE2_PER_COPY:
                why.append('copy %d: case 2 of D1 %d times, not %d' % (k, len(c2), CASE2_PER_COPY))
        if step == 'avmig':
            extra = [l for l in raw if l.startswith('S\t') or l.startswith('I\thw.model\t')
                     or (hidden and l.startswith('I\thw.vectorunit\t'))]
            note = ', set aside: ' + ' | '.join(l.replace('\t', ' ') for l in extra)
            if hidden and [l for l in raw if l.startswith('I\thw.vectorunit\t')] != ['I\thw.vectorunit\t0']:
                why.append('copy %d: the I hw.vectorunit line is not exactly one reading 0' % k)
        sig = ' (SIGILL)' if rc == '132' else (' (signal %d)' % (int(rc) - 128) if rc.isdigit() and int(rc) > 128 else '')
        print('copy %d: exit %s%s, %d of %d lines equal to the G5%s%s' % (
            k, rc, sig, same, len(ref), '' if len(got) == len(ref) else ' (the copy has %d)' % len(got), note))
        bad = [(i, a, b) for i, (a, b) in enumerate(zip(ref, got)) if a != b]
        for i, a, b in bad[:5]:
            print('  line %d  G5:   %s' % (i + 1, a[:160].replace('\t', ' ')))
            print('  line %d  Xbox: %s' % (i + 1, b[:160].replace('\t', ' ')))
        for t in est_bad[:5]:
            print('  D1: ' + t)
        if rc != '0':
            why.append('copy %d exit %s%s' % (k, rc, sig))
        if same != len(ref) or len(got) != len(ref):
            why.append('copy %d %d of %d lines equal' % (k, same, len(ref)))
    if step == 'avtest' and len(md5s) == 3 and est_ref is not None:
        print('copies 1 to 3 %s (shown, not judged in Q2)' % (
            'byte-identical (md5 %s)' % md5s[1][:8] if len(set(md5s.values())) == 1 else 'not byte-identical'))
    elif step == 'avtest' and len(md5s) == 3:
        if len(set(md5s.values())) != 1:
            why.append('the three outputs are not byte-identical (%s)' % ', '.join(
                '%d %s' % (k, md5s[k][:8]) for k in sorted(md5s)))
        else:
            print('copies 1 to 3 byte-identical (md5 %s)' % md5s[1][:8])
    if why:
        print('%s FAIL %s' % (step, '; '.join(why)))
        return 1
    tail = ''
    if step == 'avtest' and est_ref is not None:
        tail = ', the %d estimate lines equal to l3v\'s in each' % len(est_ref)
    elif step == 'avtest':
        tail = ', byte-identical, the four estimates within D1 (case 2 exactly %d in each)' % CASE2_PER_COPY
    print('%s PASS 3 of 3 copies exit 0, %d of %d lines equal in each%s' % (step, len(ref), len(ref), tail))
    return 0


def entries(raw):
    """Splits crash-new.txt into (file, entry text) pairs; text outside a '=== FILE' part is its own entry."""
    parts, cur = [], None
    for line in raw.split('\n'):
        if line.startswith('=== FILE '):
            cur = [line[9:].strip(), []]
            parts.append(cur)
            continue
        if cur is None:
            cur = ['?', []]
            parts.append(cur)
        cur[1].append(line)
    out = []
    for name, ls in parts:
        groups, g = [], []
        for line in ls:
            if re.match(r'^\*{5,}\s*$', line):
                groups.append(g)
                g = []
            else:
                g.append(line)
        groups.append(g)
        found = [x for x in groups if any(l.strip() for l in x)]
        if not found:
            out.append((name, None))
        out.extend((name, '\n'.join(x)) for x in found)
    return out


def fields(text):
    if len(re.findall(r'^PID:', text, re.M)) != 1 or len(re.findall(r'^Exception:', text, re.M)) != 1:
        text = ''  # not one entry: nothing is read from it
    pid = re.search(r'^PID:\s*(\d+)\s*$', text, re.M)
    cmd = re.search(r'^Command:\s*(\S.*?)\s*$', text, re.M)
    exc = re.search(r'^Exception:\s*(EXC_[A-Z_]+)', text, re.M)
    addr = re.search(r'^Codes?:.*\bat (0x[0-9a-fA-F]+)', text, re.M)
    fr, ls = None, text.split('\n')
    for i, line in enumerate(ls):
        if re.match(r'^Thread \d+ Crashed:', line):
            for nxt in ls[i + 1:i + 3]:
                m = re.match(r'^0\s+.*?(0x[0-9a-fA-F]+)\s+(\S.*?)\s*$', nxt)
                if m:
                    fr = m.group(2)
                    break
            break
    return (int(pid.group(1)) if pid else None, cmd.group(1) if cmd else None, exc.group(1) if exc else None,
            int(addr.group(1), 16) if addr else None, fr)


def crash(step, d):
    try:
        raw = open(os.path.join(d, 'crash-new.txt'), errors='replace').read()
    except OSError as e:
        print('crash %s FAIL crash-new.txt missing (%s)' % (step, e))
        return 2
    pids = []
    for k in (1, 2, 3):
        try:
            pids.append(int(open(os.path.join(d, '%s-%d.pid' % (step, k))).read().strip()))
        except (OSError, ValueError) as e:
            print('crash %s FAIL copy %d: no PID (%s)' % (step, k, e))
            return 2
    es = entries(raw) if raw.strip() else []
    want = {}
    if step == 'avtest':
        for p in pids:
            want[(p, 'ill')] = 0
            want[(p, 'acc')] = 0
    other = []
    for name, text in es:
        if text is None:
            other.append('%s changed without a readable entry' % name)
            continue
        pid, cmd, exc, addr, fr = fields(text)
        desc = '%s: PID %s, command %s, %s%s, frame 0 %s' % (
            name, pid, cmd or '?', exc or 'no exception read', ' at 0x%x' % addr if addr is not None else '',
            "'%s'" % fr if fr else 'not read')
        print('  entry ' + desc)
        slot = None
        if step == 'avtest' and name == 'avtest.crash.log' and pid in pids:
            if (exc, fr) == (SELF_ILL[0], SELF_ILL[2]):
                slot = (pid, 'ill')
            elif (exc, addr, fr) == SELF_ACC:
                slot = (pid, 'acc')
        if slot is None:
            other.append(desc)
        else:
            want[slot] += 1
    print('crash %s: copies\' PIDs %s; entries %d, of these the named self-test entries %d, other %d' % (
        step, ' '.join(str(p) for p in pids), len(es), sum(want.values()), len(other)))
    why = []
    if len(set(pids)) != 3:
        why.append('the three PIDs are not distinct')
    for (p, w), n in sorted(want.items()):
        if n != 1:
            why.append('PID %d: %d %s entries, not 1' % (p, n, 'EXC_BAD_INSTRUCTION at av_self_illegal + 0'
                                                           if w == 'ill' else 'EXC_BAD_ACCESS at 0x100 in av_stubs + 256'))
    if other:
        why.append('%d other entries' % len(other))
    if why:
        print('crash %s FAIL %s' % (step, '; '.join(why)))
        return 1
    print('crash %s PASS %s' % (step, 'exactly the named self-test entries, 2 per copy' if step == 'avtest'
                                else 'no new crash entry'))
    return 0


def main():
    a = [x for x in sys.argv[1:] if not x.startswith('--')]
    opt = [x for x in sys.argv[1:] if x.startswith('--')]
    est = [x.split('=', 1)[1] for x in opt if x.startswith('--estimates=')]
    hidden = '--hidden' in opt
    if [x for x in opt if not x.startswith('--estimates=') and x != '--hidden']:
        a = []
    if len(a) == 3 and a[0] == 'crash' and a[1] in ('cold', 'yield', 'avtest', 'avmig') and not opt:
        return crash(a[1], a[2])
    if len(a) == 3 and a[0] in ('cold', 'yield', 'avtest', 'avmig'):
        return judge(a[0], a[1], a[2], est[0] if est else None, hidden)
    print('\n'.join(__doc__.strip().splitlines()[2:4]))
    return 2


if __name__ == '__main__':
    sys.exit(main())
