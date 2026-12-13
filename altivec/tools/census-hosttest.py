#!/usr/bin/env python3
"""Host test of the sitting's PC side (LOG.md, "The sitting's terms of
2026-12-07"): the G5 twin's records of each load, wrapped as Tiger's
`ioreg -w0 -c AVCensus` prints them (the whole tree, the class's node with
its properties in braces), go through `census-decode.py check` (T1), `merge`
and `logcheck` (C4), with planted faults. Run from altivec/:
    python3 -I tools/census-hosttest.py OUTDIR
OUTDIR is a scratch folder; out/census/ must hold the build and the twin."""
import os
import re
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(HERE, 'out', 'census')
DEC = [sys.executable, '-I', os.path.join(HERE, 'tools', 'census-decode.py')]
WORDS = os.path.join(OUT, 'words.txt')
fails = []


def run(args):
    p = subprocess.run(DEC + args, capture_output=True, text=True)
    return p.returncode, p.stdout + p.stderr


def expect(name, ok, detail=''):
    print('%s %s%s' % ('pass' if ok else 'FAIL', name, (': ' + detail) if detail else ''))
    if not ok:
        fails.append(name)


def tree(props):
    """A tree as Tiger's ioreg -w0 -c CLASS prints it: every node, properties only for CLASS."""
    lines = ['+-o Root  <class IORegistryEntry, retain count 12>',
             '  +-o Xenon  <class IOPlatformExpertDevice, registered, matched, active, busy 0, retain count 30>']
    for k in range(90):
        lines.append('  | +-o node%d  <class IOService, registered, matched, active, busy 0, retain count 7>' % k)
    lines.append('  | +-o AVCensus  <class AVCensus, !registered, !matched, active, busy 0, retain count 4>')
    lines.append('  | |   {')
    lines.append('  | |     "IOClass" = "AVCensus"')
    lines.append('  | |     "CFBundleIdentifier" = "fish.goldfish64.osx360.AVCensus"')
    for p in props:
        lines.append('  | |     ' + p.strip())
    lines.append('  | |   }')
    lines.append('  | |   ')
    for k in range(100):
        lines.append('  | +-o other%d  <class IOService, registered, matched, active, busy 0, retain count 5>' % k)
    return '\n'.join(lines) + '\n'


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    d = sys.argv[1]
    os.makedirs(d, exist_ok=True)
    loads = [l.split(None, 4) for l in open(os.path.join(OUT, 'run', 'loads.txt'))]
    wrapped = []
    for g, first, count, phb, _ in loads:
        props = [l for l in open(os.path.join(OUT, 'twin', '%s-1.txt' % g)) if l.strip().startswith('"')]
        path = os.path.join(d, '%s.ioreg' % g)
        open(path, 'w').write(tree(props))
        wrapped.append(path)
        rc, o = run(['check', path, first, count, phb])
        expect('T1 %s whole tree' % g, rc == 0 and o.startswith('T1 pass'), o.strip())
    # merge of the wrapped loads equals merge of the twin's own files
    p1 = subprocess.run(DEC + ['merge', WORDS] + wrapped, capture_output=True, text=True)
    p2 = subprocess.run(DEC + ['merge', WORDS] + [os.path.join(OUT, 'twin', '%s-1.txt' % l[0]) for l in loads],
                        capture_output=True, text=True)
    expect('merge of 13 whole trees equals merge of the twin', p1.returncode == 0 and p1.stdout == p2.stdout,
           p1.stderr.strip().splitlines()[0] if p1.stderr else '')

    # T1 must refuse: a cut CensusB, no file content, the wrong range, two nodes, a load without its keys
    g05 = open(os.path.join(d, 'G05.ioreg')).read()
    cut = re.sub(r'("CensusB" = <[0-9a-f]{1000})[0-9a-f]*>', r'\1', g05)
    neg = {
        'CensusB cut off (no closing >)': cut,
        'CensusB 2 bytes short': re.sub(r'("CensusB" = <[0-9a-f]*)[0-9a-f]{4}>', r'\1>', g05),
        'empty ioreg output': '',
        'tree without AVCensus properties': tree([]),
        'two AVCensus nodes': g05 + g05,
    }
    for name, text in neg.items():
        path = os.path.join(d, 'neg.ioreg')
        open(path, 'w').write(text)
        rc, o = run(['check', path, '22', '20', '0'])
        expect('T1 refuses: %s' % name, rc != 0 and 'T1 FAIL' in o, o.strip()[:110])
    rc, o = run(['check', os.path.join(d, 'G05.ioreg'), '42', '18', '0'])
    expect('T1 refuses: the record of another load', rc != 0 and 'range' in o, o.strip()[:110])

    # C4: a record with two trapped words, and the kernel's lines
    w = [l.split() for l in open(WORDS)]
    text = open(os.path.join(d, 'G11.ioreg')).read()
    hexa = re.search(r'"CensusA" = <([0-9a-f]*)>', text).group(1)
    a = bytearray.fromhex(hexa)
    for i in (149, 150):
        r = list(struct.unpack('>6I', a[i * 24:i * 24 + 24]))
        r[1], r[2], r[3] = 1, 0x700, 0x00080000
        a[i * 24:i * 24 + 24] = struct.pack('>6I', *r)
    rec = os.path.join(d, 'G11t.ioreg')
    open(rec, 'w').write(text.replace(hexa, a.hex()))
    t = ['AVCensus: trap %s 0x%08x trapno 0x700 srr1 0x00080000' % (w[i][1], int(w[i][2], 16)) for i in (149, 150)]
    old = ['AVCensus: group 10: start, hook at 0x003639cc, phase A, words 133 to 148',
           'AVCensus: group 10: phase A ran 16 trapped 1 vecoff 0; phase B not run, 0 records',
           'AVCensus: trap %s 0x%08x trapno 0x700 srr1 0x00080000' % (w[133][1], int(w[133][2], 16))]
    start = ['AVCensus: group 11: start, hook at 0x003639cc, phase A, words 149 to 174',
             'AVCensus: group 11: phase A ran 24 trapped 2 vecoff 0; phase B not run, 0 records']
    syslog_pre = ['Dec  7 09:30:00 xbox AVCensus-sitting: census G10 (A, words 133 to 148: shift and rotate): loading now',
                  'Dec  7 09:30:01 xbox kernel[0]: ' + old[2],
                  'Dec  7 09:31:00 xbox AVCensus-sitting: census G11 (A, words 149 to 174: floating point): loading now',
                  'Dec  7 09:31:01 xbox sudo:   user : TTY=unknown ; COMMAND=/usr/bin/grep kernel\\[0\\]: AVCensus: trap']
    cases = {
        'all lines there': (old + start + t, [], 'C4 pass:'),
        'one trap line lost': (old + start + t[:1], [], 'C4 pass with lost lines:'),
        'dmesg lost all, syslog has them': ([], ['Dec  7 09:31:02 xbox kernel[0]: ' + l for l in start + t], 'C4 pass:'),
        'start line lost: older lines are not this load\'s': (old + t, [], 'C4 pass with lost lines:'),
        'a line with another srr1': (old + start + [t[0], t[1].replace('00080000', '00040000')], [], 'C4 FAIL:'),
        'a line for a word that ran': (start + t + [old[2].replace(w[133][1], w[160][1]).replace(
            '%08x' % int(w[133][2], 16), '%08x' % int(w[160][2], 16))], [], 'C4 FAIL:'),
    }
    for name, (dm, sl, want) in cases.items():
        dp, sp = os.path.join(d, 'c4.dmesg'), os.path.join(d, 'c4.syslog')
        open(dp, 'w').write('\n'.join(['kmod_create: ...'] + dm) + '\n')
        open(sp, 'w').write('\n'.join(syslog_pre + sl) + '\n')
        # the sitting script cuts system.log at this load's logger line (since_marker); here by hand
        lines = open(sp).read().splitlines()
        k = max(i for i, l in enumerate(lines) if 'AVCensus-sitting' in l and 'census G11 (' in l)
        open(sp, 'w').write('\n'.join(lines[k:]) + '\n')
        rc, o = run(['logcheck', rec, WORDS, '11', dp, sp])
        expect('C4 %s' % name, o.startswith(want) and (rc != 0) == (want == 'C4 FAIL:'), o.strip().splitlines()[0])
    print('host test: %d failed' % len(fails))
    sys.exit(1 if fails else 0)


if __name__ == '__main__':
    main()
