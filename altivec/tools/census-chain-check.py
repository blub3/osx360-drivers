#!/usr/bin/env python3
"""CC1 to CC5 of the census for step A (LOG.md, "The census for step A"), on
the PC, over what tools/g5-census-chain.sh fetched from the G5. Run from
altivec/:  python3 -I tools/census-chain-check.py OUT
OUT holds off/ (the build with the key false), on/ (key true, G13 cost),
sim/emu/ and sim/ref/ (the twin with emulation simulated, and with one word
refused), booting-imports.txt. Prints one line per criterion; exit 1 if any
fails. If on/run/g14 exists (VRSAVE=1), also G1 to G3 of G14 (LOG.md, "G14,
VRSAVE in supervisor mode"); with a second argument, the out/census-chain of
the staged build, G1 also compares G00 to G13 with it file by file."""
import hashlib
import os
import re
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEC = [sys.executable, '-I', os.path.join(HERE, 'tools', 'census-decode.py')]
REF = os.path.join(HERE, 'census', 'results', 'g5-twin-groups.txt')
OLDIMP = os.path.join(HERE, 'census', 'results', 'kext-imports.txt')
NWORDS, NSETS = 175, 4
EMU = range(83, 105)            # G08: the 22 that trap on the Xenon
REFUSED = 88                    # vmsumshs: refused by the simulated hook in sim/ref
STAGED_MD5 = '788fd1670af2b0bcfde211e7d9e89454'   # AVCensus of e2ba763, staged in chain-r
fails = []


def say(name, ok, detail):
    print('%s %s: %s' % (name, 'pass' if ok else 'FAIL', detail))
    if not ok:
        fails.append(name)


def dec(args):
    p = subprocess.run(DEC + args, capture_output=True, text=True)
    return p.returncode, p.stdout, p.stderr


def records(text):
    a = bytes.fromhex(re.search(r'"CensusA" = <([0-9a-f]*)>', text).group(1))
    b = bytes.fromhex(re.search(r'"CensusB" = <([0-9a-f]*)>', text).group(1))
    return ([struct.unpack('>6I', a[i:i + 24]) for i in range(0, len(a), 24)],
            [struct.unpack('>24I', b[i:i + 96]) for i in range(0, len(b), 96)])


def loads(folder):
    return sorted(os.path.join(folder, f) for f in os.listdir(folder)
                  if re.match(r'G(0\d|1[0-2])(-1)?\.txt$', f))


def merged(name, folder, words):
    rc, out, err = dec(['merge', words] + loads(folder))
    if rc != 0:
        say(name, False, 'merge failed: ' + err.strip().replace('\n', '; '))
        return None
    path = os.path.join(os.path.dirname(folder.rstrip('/')), os.path.basename(folder.rstrip('/')) + '-merged.txt')
    open(path, 'w').write(out)
    return path


def execs(folder):
    n = {}
    for f in os.listdir(folder):
        if f.endswith('.err'):
            for line in open(os.path.join(folder, f)):
                m = re.match(r'twin-exec (\d+) (\S+) (\d+)$', line)
                if m:
                    n[int(m.group(1))] = n.get(int(m.group(1)), 0) + int(m.group(3))
    return n


def summary(table):
    return dict((k.rsplit(' ', 1)[0], int(k.rsplit(' ', 1)[1]))
                for k in table.strip().splitlines()[-1][len('summary: '):].split(', '))


def g14_checks(out, off, on, btxt):
    exe = lambda d, g: os.path.join(d, 'run', g, 'AVCensus.kext', 'Contents', 'MacOS', 'AVCensus')
    md5 = lambda p: hashlib.md5(open(p, 'rb').read()).hexdigest()
    # G1: the executable of G00 to G13 is the staged one, byte for byte.
    gs = ['g%02d' % i for i in range(14)]
    sums = set(md5(exe(on, g)) for g in gs) | set(md5(exe(off, g)) for g in gs[:13])
    same, detail = sums == {STAGED_MD5}, 'AVCensus MD5 in G00 to G13 of both builds: %s' % ' '.join(sorted(sums))
    if len(sys.argv) > 2:
        st = os.path.join(sys.argv[2], 'on')
        diff = [g for g in gs for f in ('Contents/MacOS/AVCensus', 'Contents/Info.plist')
                if open(os.path.join(on, 'run', g, 'AVCensus.kext', f), 'rb').read() !=
                open(os.path.join(st, 'run', g, 'AVCensus.kext', f), 'rb').read()]
        same = same and not diff
        detail += '; G00 to G13 against the staged build (executable and plist): %s' % (
            'identical' if not diff else 'differ: ' + ' '.join(diff))
    say('G1', same, detail)
    # G2: AVCensus-g14 built from clean, same imports, K2 and K4.
    lines = btxt.splitlines()
    k1 = sum(l.startswith('K1 pass: AVCensus-g14 has the same imports') for l in lines)
    plist = open(os.path.join(on, 'run', 'g14', 'AVCensus.kext', 'Contents', 'Info.plist')).read()
    grp = re.search(r'<key>AVCensusGroup</key>\s*<integer>(\d+)</integer>', plist)
    say('G2', k1 == 2 and md5(exe(on, 'g14')) != STAGED_MD5 and grp is not None and grp.group(1) == '14',
        'K1 same imports in %d of 2 builds; AVCensus-g14 MD5 %s; g14 plist group %s; K2 and K4 as in CC1' % (
            k1, md5(exe(on, 'g14')), grp.group(1) if grp else 'missing'))
    # G3: the twin runs G14's path (user mode on the G5); a planted refusal ends in "trap".
    rc1, v1, e1 = dec(['vrsave', os.path.join(on, 'twin', 'G14-1.txt')])
    rcr, vr, er = dec(['vrsave', os.path.join(on, 'twin', 'G14-ref.txt')])
    rct, t1, et = dec(['check', os.path.join(on, 'twin', 'G14-1.txt'), '0', '0', '0'])
    ok1 = rc1 == 0 and 'VEC off: works' in v1 and 'VEC on: works' in v1
    okr = rcr == 0 and 'VEC off: works' in vr and 'VEC on: traps' in vr and \
        re.search(r'VEC on step 2 read +0x[0-9A-F]{8} TRAP .*trapno=0x1C', vr) is not None
    say('G3', ok1 and okr and rct == 0,
        'twin: %s; record 9 refused: %s; T1 on the twin record: %s' % (
            ', '.join(l for l in v1.splitlines() if l.startswith('VEC ') and ':' in l),
            ', '.join(l for l in vr.splitlines() if l.startswith('VEC ') and ':' in l), (t1 or et).strip()))
    open(os.path.join(out, 'g14-twin.txt'), 'w').write(v1 + '\n# record 9 refused\n' + vr)


def main():
    out = sys.argv[1]
    off, on = os.path.join(out, 'off'), os.path.join(out, 'on')
    words = os.path.join(on, 'words.txt')
    g14 = os.path.isdir(os.path.join(on, 'run', 'g14'))

    # CC1: imports; one executable for both builds; K2, K4.
    old = set(open(OLDIMP).read().split())
    new = set(l.split()[0] for l in open(os.path.join(on, 'imports.txt')) if l.strip())
    boot = set(open(os.path.join(out, 'booting-imports.txt')).read().split())
    added, gone = sorted(new - old), sorted(old - new)
    allowed = {'__ZN9IOService11getPlatformEv', '_kOSBooleanTrue', '_absolutetime_to_nanoseconds'}
    exe_off = open(os.path.join(off, 'run', 'g00', 'AVCensus.kext', 'Contents', 'MacOS', 'AVCensus'), 'rb').read()
    exe_on = open(os.path.join(on, 'run', 'g00', 'AVCensus.kext', 'Contents', 'MacOS', 'AVCensus'), 'rb').read()
    btxt = open(os.path.join(off, 'build.txt')).read() + open(os.path.join(on, 'build.txt')).read()
    # K3 as before: the census of 2026-12-07 09:21 had the same two (census/results/g5-build.txt).
    k3_before = {'__ZN15IORegistryEntry25_RESERVEDIORegistryEntry5Ev', '__ZN9IOService19_RESERVEDIOService3Ev'}
    k3 = [set(open(os.path.join(d, 'imports-missing.txt')).read().split()) for d in (off, on)]
    ok = (set(added) <= allowed and not gone and all(s in boot for s in added) and exe_off == exe_on and
          sum(l.startswith('K2 pass') for l in btxt.splitlines()) == 2 and
          any(l.startswith('K4 pass: 13 bundles') for l in btxt.splitlines()) and
          any(l.startswith('K4 pass: %d bundles' % (15 if g14 else 14)) for l in btxt.splitlines()) and
          k3[0] == k3_before and k3[1] == k3_before)
    say('CC1', ok, '%d imports (%d before), new: %s, gone: %s; each new one in the booting mkext: %s; '
        'executable of the key-off and key-on builds identical: %s; %s' % (
            len(new), len(old), ' '.join(added) or 'none', ' '.join(gone) or 'none',
            all(s in boot for s in added), exe_off == exe_on,
            '; '.join(l for l in btxt.splitlines() if l.startswith(('K2', 'K4')))) +
        '; K3 the same two as before (%s): %s' % (' '.join(sorted(k3_before)), k3[0] == k3_before and k3[1] == k3_before))

    # CC2: the key off, as today: the 13 loads' twin, merged, equals the reference byte for byte.
    m_off = merged('CC2', os.path.join(off, 'twin'), words)
    if m_off:
        same = open(m_off, 'rb').read() == open(REF, 'rb').read()
        m_on = merged('CC2', os.path.join(on, 'twin'), words)
        same_on = m_on is not None and open(m_on, 'rb').read() == open(REF, 'rb').read()
        say('CC2', same and same_on, '13 loads of the twin merged, byte-identical to census/results/g5-twin-groups.txt: '
            'key-off build %s, key-on build %s' % (same, same_on))

    ref_a, ref_b = records(open(REF).read())

    # CC3: emulation simulated for G08's 22.
    m_emu = merged('CC3', os.path.join(out, 'sim', 'emu'), words)
    if m_emu:
        rc, table, err = dec(['compare', m_emu, REF, words])
        open(os.path.join(out, 'sim', 'emu-table.md'), 'w').write(table)
        s = summary(table)
        a, b = records(open(m_emu).read())
        others = all(a[i] == ref_a[i] and b[i * NSETS:(i + 1) * NSETS] == ref_b[i * NSETS:(i + 1) * NSETS]
                     for i in range(NWORDS) if i not in EMU)
        emu_ok = all(a[i][1] == 4 and a[i][2] == 0x1C and all(r[2] == 4 for r in b[i * NSETS:(i + 1) * NSETS])
                     for i in EMU)
        n = execs(os.path.join(out, 'sim', 'emu'))
        per = sorted(set(n.get(i, 0) for i in EMU))
        say('CC3', s == {'emulated': 22, 'works': 153} and others and emu_ok and per == [6] and sum(n.values()) == 132,
            'table %s; the 22 emulated in A and in all 4 B sets: %s; every other record identical to CC2: %s; '
            'executions per word %s, in all %d' % (s, emu_ok, others, per, sum(n.values())))

    # CC4a: one of the 22 refused: a record "trap", B not run for it, nothing else changed.
    m_ref = merged('CC4a', os.path.join(out, 'sim', 'ref'), words)
    if m_ref and m_emu:
        rc, table, err = dec(['compare', m_ref, REF, words])
        s = summary(table)
        a, b = records(open(m_ref).read())
        ea, eb = records(open(m_emu).read())
        r = REFUSED
        rec = a[r][1] == 1 and a[r][2] == 0x1C and all(x[2] == 3 for x in b[r * NSETS:(r + 1) * NSETS])
        rest = all(a[i] == ea[i] and b[i * NSETS:(i + 1) * NSETS] == eb[i * NSETS:(i + 1) * NSETS]
                   for i in range(NWORDS) if i != r)
        n = execs(os.path.join(out, 'sim', 'ref'))
        say('CC4a', s == {'emulated': 21, 'traps': 1, 'works': 153} and rec and rest and n.get(r) == 2,
            'word %d refused: table %s; its A record "trap" 0x1C and its 4 B records "notrun": %s; '
            'every other record as in CC3: %s; executed %s times (A in G08 and G12)' % (r, s, rec, rest, n.get(r)))

    # CC4b: the hook function on the host.
    ht = open(os.path.join(on, 'hooktest.txt')).read()
    cases = ht.count('\npass ') + ht.startswith('pass ')
    say('CC4b', 'hooktest bad=0' in ht and 'FAIL' not in ht, '%d cases pass, %s' % (cases, ht.strip().splitlines()[-1]))

    # CC5: the cost group on the G5 twin.
    rc, cost, err = dec(['cost', os.path.join(on, 'twin', 'G13-1.txt')])
    lines = cost.strip().splitlines()
    mx = re.search(r'longest window ([0-9.]+) us \(limit', cost)
    say('CC5', rc == 0 and 'cost done' in cost and mx is not None and float(mx.group(1)) < 1000,
        ' | '.join(lines) if lines else err.strip())

    if g14:
        g14_checks(out, off, on, btxt)
    print('chain check: %s' % ('PASS' if not fails else 'FAIL ' + ' '.join(fails)))
    sys.exit(1 if fails else 0)


if __name__ == '__main__':
    main()
