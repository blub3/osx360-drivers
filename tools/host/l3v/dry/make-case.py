#!/usr/bin/env python3
"""make-case.py CASEDIR [FAULT ...] (platform, 2026-12-27): the fake Xbox of the l3v scripts' dry runs. Writes, from a
passing l3v state changed by the named faults, the files the fake tools in dry/fakebin read: state.json, kmem (a sparse
file at the kernel's addresses), system.log, dmesg.txt, ioreg-pe.txt, ioreg-smc.txt, crash/, and nothing else.
    make-case.py CASEDIR add FAULT...  applies faults to the state already in CASEDIR (a fault after V1)
    make-case.py CASEDIR step NAME   changes the counters as a step of the sitting would (after V2, after the
                                     desktop, a soak look) on the state already in CASEDIR, then writes the files again
Faults (each breaks one criterion; run-dry.sh names which): nofeat2 ncpus2 kernel wronghook notinst vec0 keys gui
panic lockbusy mismatch noclaim norise badinstr hot boot fourth one illegal crash mismatchnext warm earlier; btnum (not a fault: kern.boottime as
a bare number, the other form Tiger's sysctl may print).
Profiles (not faults; the base is l3v): l3q (XenonPlatform 0.0.5d32 on L3Q.ELF: pfAltivec on, hw.vectorunit hidden, the
asked answers as l3t's, the stage ticks and forms) and l3t (the default: no pfAltivec, no XenonAltiVec properties).
Faults of l3q: qhide (hw.vectorunit 1, not hidden) qunit (XenonAltiVecUnitOn 0) qopt (hw.optional.altivec 1) qcomm
(kHasAltivec in the commpage word) qgest (Gestalt with the vector bit) qkeys (XenonAltiVecStageTicks No) qstage (the
parts 2 % off HookTicks) qoid (the OID's handler as before). Run with python3 -I.
"""
import json
import os
import struct
import sys
import time

KM = 'def99c6ef0231ea3c2a627dd26201371'


def base():
    boot = int(time.time()) - 3600
    pf = 0xD0088091   # the l3v table entry's features (pfFloat, pfAltivec, ...) with pfValid
    return {
        'boot': boot, 'ncpu': 3, 'avail': 3, 'vectorunit': 1, 'kernel_md5': KM, 'sig': 'Hagfish ', 'real_ncpus': 3,
        'ppe': [[0x00366000, 0, pf], [0x01a3c000, 1, pf | 0x800], [0x01a3d000, 2, pf | 0x800]],
        'av': {'Enabled': 1, 'Installed': 1, 'ColdEnabled': 1, 'HookAddress': 0x003639cc, 'HookWord': 0x1e4c2a10,
               'HookFunction': 0x1e4c2a10, 'ActPerProc': 0x200, 'ActCurctx': 0x1B0, 'PerProcTable': 0x00365000,
               'ProgramTraps': 120, 'EmulatedKernel': 0, 'EmulatedUser': 118, 'EmulatedCold': 4, 'ColdClaimed': 0,
               'ColdOwnerCleared': 0, 'ColdLockWaits': 0, 'Mismatch': 0, 'RefusedIntsOn': 0, 'RefusedNoVec': 0,
               'RefusedNotIllegal': 2, 'RefusedNotPassed': 0, 'RefusedVM': 0, 'RefusedCaseB': 0, 'RefusedNotMine': 0,
               'ColdRefusedLiveHere': 0, 'ColdRefusedLevel': 0, 'ColdRefusedNoContext': 0, 'ColdRefusedNoSave': 0,
               'ColdRefusedOtherCPU': 0, 'ColdRefusedLockBusy': 0, 'ColdRefusedBadCPU': 0, 'ColdRefusedNoFeature': 0,
               'HookTicks': 5000},
        'keys': {'XenonAltiVecEmulate': 'Yes', 'XenonAltiVecColdEmulate': 'Yes', 'XenonSMPThread1': 'No',
                 'XenonSMPThread2': 'Yes', 'XenonSMPThread3': 'No', 'XenonSMPThread4': 'Yes', 'XenonSMPThread5': 'No',
                 'XenonSMPDeferStart': 'No'},
        'dmesg': ['XenosGPU: regs after 100 presents'],   # the buffer's start lost, as on l3s
        'syslog': [[boot - 7200, 'kernel[0]: XenonPE: AltiVec emulation not installed: an older boot'],
                   [boot + 40, 'kernel[0]: XenonPE: AltiVec emulation hook installed at 0x003639cc'],
                   [boot + 60, 'kernel[0]: XenosGPU: regs after 100 presents']],
        'crash': {'Finder.crash.log': 'Exception:  EXC_BAD_ACCESS (0x0001)\n'},
        'panic': False, 'gui': {'WindowServer': 61, 'loginwindow': 52, 'Dock': 140, 'Finder': 142},
        'kext': '   12    0 0x1e4b0000 0x2b000 0x2a000  fish.goldfish64.osx360.XenonPlatform (0.0.5) <7 6 5 4 3 2 1>',
        'vm': {'free': 7340, 'wired': 14102}, 'temp': [7131, 6688, 6201, 4307],
        # what a program can ask (asked.pl): l3v advertises; the fake Gestalt value with bit 4 is made up
        'optaltivec': 1, 'commpage': 0x00030813, 'commpageav': 1, 'gestalt': 0x00000151, 'forms': None}


STAGES = ('Decide', 'Save', 'Emu', 'Back', 'ColdTake', 'ColdEmu')


def stages(s, split=(0.10, 0.15, 0.30, 0.25, 0.05, 0.15)):
    a = s['av']
    parts = [int(a['HookTicks'] * f) for f in split]
    parts[-1] += a['HookTicks'] - sum(parts)
    for n, v in zip(STAGES, parts):
        a['Stage' + n] = v
    a['HookTicksCold'] = parts[4] + parts[5]


def profile_l3q(s):
    # read at 13:54:58 on 2026-12-27 on the boot of 13:45:59 (kboot.conf default l3t): commpage 0x00030812,
    # the byte 0x00, hw.optional.altivec absent, Gestalt 'ppcf' 0x00000141
    s.update(vectorunit=0, optaltivec=None, commpage=0x00030812, commpageav=0, gestalt=0x00000141,
             forms={'vmsumshs': 40, 'vmuleub': 2})
    s['av'].update(HideVectorUnitEnabled=1, VectorUnitHidden=1, VectorUnitOID=0x00382c60,
                   VectorUnitHandlerBefore=0x0027aa88, FeatureWord=0xD0088091, UnitOn=1, StageTicksEnabled=1,
                   FormOther=0)
    s['keys'].update(XenonAltiVecHideVectorUnit='Yes', XenonAltiVecStageTicks='Yes')
    stages(s)


def profile_l3t(s):
    s.update(vectorunit=0, optaltivec=None, commpage=0x00030812, commpageav=0, gestalt=0x00000141, forms=None)
    for e in s['ppe']:
        e[2] &= ~0x40000000
    s['av'] = {}
    s['keys'] = {k: v for k, v in s['keys'].items() if not k.startswith('XenonAltiVec')}


def fault(s, f):
    a = s['av']
    if f == 'nofeat2':  s['ppe'][2][2] &= ~0x40000000          # PIR 4's feature word without pfAltivec
    elif f == 'ncpus2': s['real_ncpus'] = 2
    elif f == 'kernel': s['kernel_md5'] = '0' * 32               # another kernel: the addresses do not apply
    elif f == 'wronghook': a['HookWord'] = 0                     # perfTrapHook empty
    elif f == 'notinst': s['syslog'].append([s['boot'] + 41, 'kernel[0]: XenonPE: AltiVec cold path off: vec_switch'])
    elif f == 'vec0':   s['vectorunit'] = 0
    elif f == 'keys':   s['keys']['XenonSMPThread1'] = 'Yes'
    elif f == 'gui':    del s['gui']['Dock']
    elif f == 'panic':  s['panic'] = True
    elif f == 'lockbusy': a['ColdRefusedLockBusy'] = 1
    elif f == 'mismatch': a['Mismatch'] = 3
    elif f == 'noclaim': s['no_claim'] = True                    # steps leave ColdClaimed as it was
    elif f == 'norise': s['no_rise'] = True                      # steps leave EmulatedUser as it was
    elif f == 'badinstr': s['bad_next'] = True                   # the next step adds an EXC_BAD_INSTRUCTION
    elif f == 'hot':    s['temp'][0] = 8012                      # CPU over SC-1's 80.00
    elif f == 'boot':   s['reboot_next'] = True                  # the next step is on another boot
    elif f == 'illegal': s['syslog'].append([s['boot'] + 900, 'kernel[0]: cgbench: Illegal instruction (core not dumped)'])
    elif f == 'crash':  s['crash']['cgbench.crash.log'] = 'Exception:  EXC_BAD_ACCESS (0x0001)\n'   # a new report, not EXC_BAD_INSTRUCTION
    elif f == 'mismatchnext': s['mismatch_next'] = True             # the next step sets Mismatch to 1
    elif f == 'warm':   s['temp'][0] = 7700                      # CPU 77.00: a rise of 5.69 from 71.31, under the limit
    elif f == 'earlier': s.setdefault('procs', []).append('sh fork-storm.sh load.txt 425')   # an earlier run's load
    elif f == 'one':    s['ncpu'] = s['avail'] = 1                # one processor (av-speed's like-for-like check)
    elif f == 'btnum':  s['btnum'] = True                      # not a fault: kern.boottime as a bare number
    elif f == 'fourth': s['ppe'].append([0x01a3e000, 3, 0xD0088891])
    elif f == 'l3q':    profile_l3q(s)
    elif f == 'l3t':    profile_l3t(s)
    elif f == 'qhide':  s['vectorunit'] = 1; a['VectorUnitHidden'] = 0
    elif f == 'qunit':  a['UnitOn'] = 0
    elif f == 'qopt':   s['optaltivec'] = 1
    elif f == 'qcomm':  s['commpage'] |= 1
    elif f == 'qgest':  s['gestalt'] |= 0x10
    elif f == 'qkeys':  s['keys']['XenonAltiVecStageTicks'] = 'No'
    elif f == 'qstage': s['stage_off'] = True                    # the parts 2 % over HookTicks, kept by later steps
    elif f == 'qoid':   a['VectorUnitHidden'] = 0; s['vectorunit'] = 1; a['VectorUnitHandlerBefore'] = 0
    else: sys.exit('unknown fault ' + f)


def step(s, name):
    a = s['av']
    if not s.get('no_rise') and 'EmulatedUser' in a:
        a['EmulatedUser'] += 250000; a['EmulatedCold'] += 900; a['ProgramTraps'] += 250000; a['HookTicks'] += 600000
        if 'StageDecide' in a:
            stages(s)
            if s.get('stage_off'):
                a['StageEmu'] += a['HookTicks'] // 50
        if s.get('forms') is not None:
            s['forms']['vmsumshs'] = s['forms'].get('vmsumshs', 0) + 250000
    if not s.get('no_claim') and name != 'desktop' and 'ColdClaimed' in a:
        a['ColdClaimed'] += 1400; a['ColdOwnerCleared'] += 300; a['ColdLockWaits'] += 2
    if s.pop('bad_next', False):
        s['crash']['avmig.crash.log'] = 'Exception:  EXC_BAD_INSTRUCTION (0x0002)\n'
    if s.pop('mismatch_next', False):
        a['Mismatch'] = 1
    if s.pop('reboot_next', False):
        s['boot'] += 600
    s['steps'] = s.get('steps', 0) + 1


def put_file(path, data):
    """writes atomically (a probe of a dry soak may read while a step writes), and only when the content changed"""
    mode = 'wb' if isinstance(data, bytes) else 'w'
    try:
        if open(path, 'rb' if mode == 'wb' else 'r').read() == data:
            return
    except OSError:
        pass
    with open(path + '.tmp', mode) as f:
        f.write(data)
    os.replace(path + '.tmp', path)


def write(d, s):
    os.makedirs(os.path.join(d, 'crash'), exist_ok=True)
    put_file(os.path.join(d, 'state.json'), json.dumps(s, indent=1))
    kp = os.path.join(d, 'kmem')
    with open(kp + '.tmp', 'wb') as k:   # sparse: only the words the probe reads
        def put(addr, data):
            k.seek(addr); k.write(data)
        put(0x5000, s['sig'].encode())
        put(0x003622e4, struct.pack('>I', s['real_ncpus']))
        for i in range(4):
            put(0x00365000 + 16 * i, b'\0' * 16)
        for i, (va, cpu, pf) in enumerate(s['ppe']):
            put(0x00365000 + 16 * i + 12, struct.pack('>I', va))
            put(va, struct.pack('>H', cpu)); put(va + 0xA0, struct.pack('>I', pf & 0xffffffff))
        put(0x01b00000, b'\0')
    os.replace(kp + '.tmp', kp)
    put_file(os.path.join(d, 'system.log'), ''.join('%s xbox %s\n' % (time.strftime('%b %e %H:%M:%S', time.localtime(t)), text)
                                                    for t, text in s['syslog']))
    put_file(os.path.join(d, 'dmesg.txt'), '\n'.join(s['dmesg']) + '\n')
    put_file(os.path.join(d, 'ioreg-pe.txt'), '+-o XenonPE  <class XenonPE, registered, matched, active, busy 0, retain 12>\n'
             + ''.join('    | |   "%s" = %s\n' % (n, v) for n, v in sorted(s['keys'].items()))
             + ''.join('    | |   "XenonAltiVec%s" = %d\n' % (n, v) for n, v in sorted(s['av'].items()))
             + ('    | |   "XenonAltiVecForms" = {%s}\n' % ','.join('"%s"=%d' % kv for kv in sorted(s['forms'].items()))
                if s.get('forms') is not None and s['av'] else ''))
    cp = bytearray(256)
    cp[0x20:0x24] = struct.pack('>I', s.get('commpage', 0)); cp[0x24] = s.get('commpageav', 0)
    put_file(os.path.join(d, 'commpage'), bytes(cp))
    put_file(os.path.join(d, 'ioreg-smc.txt'), ''.join('    | |   "SMCTemp%s" = %d\n' % (n, v)
                                                       for n, v in zip(('CPU', 'GPU', 'EDRAM', 'Chassis'), s['temp'])))
    if s['panic']:
        put_file(os.path.join(d, 'panic.log'), 'panic\n')
    elif os.path.exists(os.path.join(d, 'panic.log')):
        os.unlink(os.path.join(d, 'panic.log'))
    put_file(os.path.join(d, 'mach_kernel'), '')
    for name in os.listdir(os.path.join(d, 'crash')):
        if name not in s['crash'] and not name.endswith('.tmp'):
            os.unlink(os.path.join(d, 'crash', name))
    for name, text in s['crash'].items():
        put_file(os.path.join(d, 'crash', name), text)


def main(a):
    d = a[0]
    if len(a) >= 3 and a[1] == 'step':
        s = json.load(open(os.path.join(d, 'state.json')))
        step(s, a[2])
    elif len(a) >= 3 and a[1] == 'add':
        s = json.load(open(os.path.join(d, 'state.json')))
        for f in a[2:]:
            fault(s, f)
    else:
        s = base()
        for f in a[1:]:
            fault(s, f)
    write(d, s)


if __name__ == '__main__':
    main(sys.argv[1:])
