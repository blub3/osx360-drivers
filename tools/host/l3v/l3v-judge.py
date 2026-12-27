#!/usr/bin/env python3
"""l3v-judge.py (platform, 2026-12-27): judges l3v-probe.pl's output by the criteria written before the run
(coordination/xbox/queue.md rows 224 and 226; docs/platform-log.md, 2026-12-27 "AltiVec towards the default").

    l3v-judge.py v1 PROBE                          V1 on a fresh l3v boot (and V3's clean start)
    l3v-judge.py q1 PROBE                          Q1 on a fresh l3q boot: V1's checks with hw.vectorunit 0 by
                                                   XenonPlatform 0.0.5d32's key, and what a program can ask as on l3t
    l3v-judge.py v3 BASE NOW [--claimed] [--limits] [--nocrash]   V3 from BASE to NOW on the same boot
        --claimed: XenonAltiVecColdClaimed must have risen (a step with avmig)
        --limits:  SC-1's stop limits on the temperatures (row 105: CPU 80.00, GPU 76.00, eDRAM 71.00,
                   chassis 50.00 degrees C), and a temperature must be there
        --nocrash: no new crash report of any kind (row 226), not only none with EXC_BAD_INSTRUCTION

Prints one PASS or FAIL line per criterion, REC lines for what is only recorded, and a RESULT line.
Exit 0 when every criterion passes, 1 when one fails, 2 when a file cannot be read. Run it with python3 -I.
"""
import sys

KERNEL_MD5 = 'def99c6ef0231ea3c2a627dd26201371'   # Tiger 10.4.11's mach_kernel, whose addresses the probe reads
PERF_TRAP_HOOK = 0x003639cc                       # _perfTrapHook (nm, the G5's mach_kernel.tiger)
PER_PROC_TABLE = 0x00365000                       # _PerProcTable
PF_ALTIVEC, PF_VALID, PF_WILLNAP = 0x40000000, 0x00000001, 0x00000800   # exception.h, xnu-792.24.17
ZERO = ['Mismatch', 'RefusedIntsOn', 'RefusedNoVec'] + ['ColdRefused' + r for r in
        ('LiveHere', 'Level', 'NoContext', 'NoSave', 'OtherCPU', 'LockBusy', 'BadCPU', 'NoFeature')]
RECORD = ['ColdClaimed', 'ColdOwnerCleared', 'ColdLockWaits', 'EmulatedUser', 'EmulatedCold', 'EmulatedKernel',
          'ProgramTraps', 'RefusedNotIllegal', 'RefusedNotPassed', 'RefusedVM', 'RefusedCaseB', 'RefusedNotMine']
LIMITS = (('cpu', 8000), ('gpu', 7600), ('edram', 7100), ('chassis', 5000))   # hundredths of a degree C
# l3q (XenonPlatform 0.0.5d32 on L3Q.ELF, the l3q row): what a program can ask, as l3t answers it: read at 13:54:58
# on 2026-12-27 on the boot of 13:45:59 (kboot.conf default l3t, three processors, a cache boot) by asked.pl's reads
L3T_ASKED = {'optaltivec': 'absent', 'commpage': '0x00030812', 'commpageav': '0x00', 'gestalt': '0x00000141'}
VU_OID, VU_HANDLER = 0x00382c60, 0x0027aa88      # _sysctl__hw_vectorunit and sysctl_hw_generic (nm, mach_kernel.tiger)
STAGES = ('Decide', 'Save', 'Emu', 'Back', 'ColdTake', 'ColdEmu')
SMP_KEYS = {'XenonSMPThread1': 'No', 'XenonSMPThread2': 'Yes', 'XenonSMPThread3': 'No', 'XenonSMPThread4': 'Yes',
            'XenonSMPThread5': 'No', 'XenonSMPDeferStart': 'No'}


def read(path):
    p = {'AV': {}, 'KEY': {}, 'PPE': {}, 'LOG': {}, 'lines': []}
    try:
        text = open(path, errors='replace').read()
    except OSError as e:
        print('FAIL cannot read %s: %s' % (path, e))
        sys.exit(2)
    for line in text.splitlines():
        f = line.split()
        if not f:
            continue
        k = f[0]
        if k == 'AV' and len(f) == 3 and f[2].isdigit():
            p['AV'][f[1].replace('XenonAltiVec', '', 1)] = int(f[2])
        elif k == 'KEY' and len(f) == 3:
            p['KEY'][f[1]] = f[2]
        elif k == 'PPE' and len(f) >= 2:
            p['PPE'][f[1]] = f[2:]
        elif k == 'LOG' and len(f) == 8:
            p['LOG'][f[1]] = {'installed': f[3], 'notinst': f[5], 'coldoff': f[7]}
        elif k in ('LOGLINE', 'KEXT', 'PROBE'):
            p[k] = line[len(k) + 1:]
        elif k not in ('AV', 'KEY', 'PPE', 'LOG'):
            p[k] = ' '.join(f[1:])
    p['complete'] = 'END' in p
    return p


class Judge:
    def __init__(self, name):
        self.name, self.ok, self.n, self.bad = name, True, 0, []

    def check(self, tag, good, text):
        self.n += 1
        print('%s %s %s' % ('PASS' if good else 'FAIL', tag, text))
        if not good:
            self.ok = False
            self.bad.append(tag)

    def rec(self, text):
        print('REC ' + text)

    def result(self):
        print('RESULT %s %s (%d criteria%s)' % (self.name, 'PASS' if self.ok else 'FAIL', self.n,
                                                '; failed: ' + ', '.join(self.bad) if self.bad else ''))
        return 0 if self.ok else 1


def av(p, name):
    return p['AV'].get(name)


def hexv(v):
    return '0x%08x' % v if isinstance(v, int) else 'missing'


def crash(p):
    f = p.get('CRASH', '').split()
    try:
        return {f[i]: int(f[i + 1]) for i in range(0, len(f) - 1, 2)}
    except ValueError:
        return {}


def zero_counters(j, p, tag):
    vals = {n: av(p, n) for n in ZERO}
    missing = [n for n, v in vals.items() if v is None]
    nonzero = ['%s=%d' % (n, v) for n, v in vals.items() if v]
    j.check(tag, not missing and not nonzero,
            'the %d refusal and mismatch counters all 0%s%s' % (len(ZERO),
            '; missing: ' + ', '.join(missing) if missing else '', '; not 0: ' + ', '.join(nonzero) if nonzero else ''))


def gui_panic(j, p, tag):
    g = p.get('GUI', '')
    gone = [x.split('=')[0] for x in g.split() if x.endswith('=none')]
    j.check(tag, bool(g) and not gone and p.get('PANIC') == '0',
            'WindowServer, loginwindow, Dock and Finder run (%s); panic.log %s' % (g or 'no GUI line',
            'absent' if p.get('PANIC') == '0' else 'PRESENT or unread'))


def asked(p):
    f = p.get('ASKED', '').split()
    return {f[i]: f[i + 1] for i in range(0, len(f) - 1, 2)}


def forms(p):
    return {k: int(v) for k, v in (x.split('=', 1) for x in p.get('FORMS', '').split() if '=' in x) if v.isdigit()}


def v1(path, q=False):
    T = 'Q1' if q else 'V1'
    p, j = read(path), Judge(T)
    j.check(T + '.0', p['complete'], 'the probe ran to its END line')
    logs = p['LOG']
    srcs = ['%s: installed %s, not installed %s, cold path off %s' % (s, d['installed'], d['notinst'], d['coldoff'])
            for s, d in sorted(logs.items())]
    bad = [s for s, d in logs.items() if int(d['installed']) > 1 or int(d['notinst']) or int(d['coldoff'])]
    seen = [s for s, d in logs.items() if int(d['installed']) == 1]
    j.check(T + 'a', len(logs) == 2 and not bad,
            'kernel lines of this boot (%s): %s' % ('; '.join(srcs) or 'none read',
            'the install line seen in ' + ' and '.join(sorted(seen)) if seen else
            'the install line is in neither (the buffer\'s start is lost on these boots), so V1b decides'))
    want = {'Enabled': 1, 'Installed': 1, 'ColdEnabled': 1, 'HookAddress': PERF_TRAP_HOOK,
            'ActPerProc': 0x200, 'ActCurctx': 0x1B0, 'PerProcTable': PER_PROC_TABLE}
    wrong = ['%s %s (want %s)' % (n, hexv(av(p, n)), hexv(w)) for n, w in want.items() if av(p, n) != w]
    hw, hf = av(p, 'HookWord'), av(p, 'HookFunction')
    if hw is None or hf is None or hw == 0 or hw != hf:
        wrong.append('HookWord %s against HookFunction %s (want equal, not 0)' % (hexv(hw), hexv(hf)))
    j.check(T + 'b', not wrong, 'the registry: Enabled, Installed and ColdEnabled 1, the hook at %s holding %s, '
            'offsets 0x200/0x1B0, PerProcTable %s%s' % (hexv(PERF_TRAP_HOOK), hexv(hf), hexv(PER_PROC_TABLE),
            '; wrong: ' + '; '.join(wrong) if wrong else ''))
    vu = '0' if q else '1'
    j.check(T + 'c', p.get('VECTORUNIT') == vu and p.get('NCPU') == '3 3',
            'hw.vectorunit %s (want %s%s); hw.ncpu and hw.availcpu %s (want 3 3)' % (p.get('VECTORUNIT'), vu,
            ', the answer hidden' if q else '', p.get('NCPU')))
    trust = p.get('KERNEL') == KERNEL_MD5 and p.get('SIG') == "'Hagfish '"
    pp, probs, words = p['PPE'], [], []
    if not trust:
        probs.append('kernel %s, lowGlo %s: the addresses do not apply' % (p.get('KERNEL'), p.get('SIG')))
    if p.get('RNCPUS') != '3':
        probs.append('real_ncpus %s (want 3)' % p.get('RNCPUS'))
    for i in range(3):
        e = pp.get(str(i), [])
        try:
            va, cpu, pf = int(e[0], 16), int(e[1]), int(e[2], 16)
        except (ValueError, IndexError):
            probs.append('per_proc %d unread (%s)' % (i, ' '.join(e) or 'no line'))
            continue
        words.append(pf)
        if va == 0 or cpu != i:
            probs.append('per_proc %d at %s has cpu_number %d' % (i, hexv(va), cpu))
        if not pf & PF_ALTIVEC or not pf & PF_VALID:
            probs.append('per_proc %d features %s lack %s' % (i, hexv(pf),
                         'pfAltivec' if not pf & PF_ALTIVEC else 'pfValid'))
    if pp.get('3', ['?'])[0] != '0x00000000':
        probs.append('a fourth PerProcTable entry: %s' % ' '.join(pp.get('3', ['no line'])))
    j.check(T + 'd', not probs, 'by /dev/kmem: real_ncpus %s; features %s%s' % (p.get('RNCPUS'),
            ' '.join(hexv(w) for w in words), '; ' + '; '.join(probs) if probs else ' (pfAltivec and pfValid in all three)'))
    if len(words) == 3:
        j.rec('the three feature words %s apart from pfWillNap' %
              ('are equal' if len({w & ~PF_WILLNAP for w in words}) == 1 else 'DIFFER'))
    keys = dict(SMP_KEYS, XenonAltiVecEmulate='Yes', XenonAltiVecColdEmulate='Yes')
    if q:
        keys.update(XenonAltiVecHideVectorUnit='Yes', XenonAltiVecStageTicks='Yes')
    wrongk = ['%s=%s (want %s)' % (k, p['KEY'].get(k, 'missing'), v) for k, v in keys.items() if p['KEY'].get(k) != v]
    j.check(T + 'e', not wrongk, "the personality keys: the %s AltiVec keys Yes, the SMP keys a3p's (PIR 0, 2, 4)%s" %
            ('four' if q else 'two', '; wrong: ' + ', '.join(wrongk) if wrongk else ''))
    gui_panic(j, p, T + 'f')
    zero_counters(j, p, T + 'g')
    if q:
        want = {'HideVectorUnitEnabled': 1, 'VectorUnitHidden': 1, 'VectorUnitOID': VU_OID,
                'VectorUnitHandlerBefore': VU_HANDLER, 'UnitOn': 1, 'StageTicksEnabled': 1}
        wrong = ['%s %s (want %s)' % (n, hexv(av(p, n)), hexv(w)) for n, w in want.items() if av(p, n) != w]
        fw = av(p, 'FeatureWord')
        if not isinstance(fw, int) or not fw & PF_ALTIVEC:
            wrong.append('FeatureWord %s without pfAltivec' % hexv(fw))
        j.check('Q1i', not wrong, 'the hidden answer: hw.vectorunit\'s handler word at %s was %s and is XenonPlatform\'s; '
                'pfAltivec in SPRG2 (%s); the stage ticks on%s' % (hexv(VU_OID), hexv(VU_HANDLER), hexv(fw),
                '; wrong: ' + '; '.join(wrong) if wrong else ''))
        a = asked(p)
        diff = ['%s %s (l3t %s)' % (k, a.get(k, 'missing'), w) for k, w in L3T_ASKED.items() if a.get(k) != w]
        cw = a.get('commpage', '')
        if not cw.startswith('0x') or int(cw, 16) & 1:
            diff.append('kHasAltivec set or unread in %s' % (cw or 'no commpage word'))
        j.check('Q1j', not diff, 'what a program can ask, as on l3t: hw.optional.altivec %s, the commpage word %s and byte '
                '%s, Gestalt ppcf %s%s' % (a.get('optaltivec'), a.get('commpage'), a.get('commpageav'), a.get('gestalt'),
                '; differs: ' + '; '.join(diff) if diff else ''))
        j.rec('FORMS at the start: %s' % p.get('FORMS', 'missing'))
    for k in ('BOOT', 'KEXT', 'VM', 'TEMP', 'LOGLINE', 'CRASH', 'ILLEGAL', 'ASKED'):
        j.rec('%s %s' % (k, p.get(k, 'missing')))
    j.rec('counters at the start: ' + ' '.join('%s=%s' % (n, av(p, n)) for n in RECORD))
    return j.result()


def v3(base, now, claimed, limits, nocrash=False):
    b, p, j = read(base), read(now), Judge('V3')
    j.check('V3.0', p['complete'] and b['complete'] and b.get('BOOT') == p.get('BOOT') and bool(p.get('BOOT')),
            'both probes complete and of the same boot (%s, %s)' % (b.get('BOOT'), p.get('BOOT')))
    zero_counters(j, p, 'V3a')
    u0, u1 = av(b, 'EmulatedUser'), av(p, 'EmulatedUser')
    j.check('V3b', isinstance(u0, int) and isinstance(u1, int) and u1 > u0,
            'XenonAltiVecEmulatedUser rose: %s to %s' % (u0, u1))
    if claimed:
        c0, c1 = av(b, 'ColdClaimed'), av(p, 'ColdClaimed')
        j.check('V3c', isinstance(c0, int) and isinstance(c1, int) and c1 > c0,
                'XenonAltiVecColdClaimed rose: %s to %s (avmig made threads move)' % (c0, c1))
    cb, cn = crash(b), crash(p)
    j.check('V3d', 'badinstr' in cb and 'badinstr' in cn and cn['badinstr'] == cb['badinstr'],
            'no new EXC_BAD_INSTRUCTION in the crash reports (%s to %s); crash reports %s to %s files, %s to %s bytes' %
            (cb.get('badinstr'), cn.get('badinstr'), cb.get('files'), cn.get('files'), cb.get('bytes'), cn.get('bytes')))
    gui_panic(j, p, 'V3e')
    il = p.get('ILLEGAL')
    j.check('V3f', il == '0', '"Illegal instruction" lines in this boot\'s system.log and dmesg: %s (want 0)' % il)
    if limits:
        t = p.get('TEMP', '').split()
        over = ['%s %s' % (n, v) for (n, lim), v in zip(LIMITS, t) if not v.isdigit() or int(v) > lim]
        j.check('V3g', len(t) == 4 and not over, "SC-1's limits (CPU 80.00, GPU 76.00, eDRAM 71.00, chassis 50.00 "
                'degrees C): %s%s' % (' '.join(t) or 'no TEMP line', '; over or unread: ' + ', '.join(over) if over else ''))
    if nocrash:
        j.check('V3h', 'files' in cb and 'files' in cn and cn['files'] == cb['files'] and cn['bytes'] == cb['bytes'],
                'no new crash report: %s to %s files, %s to %s bytes' % (cb.get('files'), cn.get('files'),
                                                                      cb.get('bytes'), cn.get('bytes')))
    if av(p, 'StageTicksEnabled') == 1:
        parts = [av(p, 'Stage' + n) for n in STAGES]
        ht = av(p, 'HookTicks')
        ok = all(isinstance(x, int) for x in parts) and isinstance(ht, int) and ht > 0
        off = abs(sum(parts) - ht) / ht if ok else 1
        j.check('V3i', ok and off <= 0.001, "the hook's parts add up to HookTicks: %s against %s (%.3f %% off, limit 0.1 %%; "
                'other processors may finish a word between the reads)' % (sum(parts) if ok else parts, ht, 100 * off))
        fb, fn = forms(b), forms(p)
        j.rec('forms emulated since the base: ' + (' '.join('%s +%d' % (k, fn[k] - fb.get(k, 0)) for k in sorted(fn)
              if fn[k] != fb.get(k, 0)) or 'none'))
    j.rec('counters: ' + ' '.join('%s %s>%s' % (n, av(b, n), av(p, n)) for n in RECORD))
    j.rec('TEMP %s; VM %s' % (p.get('TEMP', 'missing'), p.get('VM', 'missing')))
    return j.result()


def main(a):
    if len(a) >= 2 and a[0] in ('v1', 'q1'):
        return v1(a[1], a[0] == 'q1')
    if len(a) >= 3 and a[0] == 'v3':
        return v3(a[1], a[2], '--claimed' in a[3:], '--limits' in a[3:], '--nocrash' in a[3:])
    print(__doc__)
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
