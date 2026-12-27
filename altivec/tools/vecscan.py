#!/usr/bin/python
# vecscan.py: count AltiVec instruction words in Mach-O files, read in place.
#
# Runs on the G5 (Python 2.5, big-endian). Reads only; writes only into the
# output folder given. Stores counts, file names and symbol names, no
# instruction text.
#
#   vecscan.py ROOT TABLE OUTDIR [--ppc64] [--only PATH | --files LIST] [--noclosure]
#     ROOT   the volume to read ("/" or "/Volumes/<name>")
#     TABLE  instructions.tsv of this folder (the forms and their opcodes)
#     OUTDIR files.tsv, funcs.tsv, mnemonics.tsv, forms22.tsv, list.tsv,
#            missing.txt are written there
#     --noclosure  read only the files named, not the libraries they load
#     --code-only  read only sections marked as pure instructions, and those named
#                  __text, __textcoal_nt or __coalesced_text; without it, every
#                  section marked as holding some instructions is read too
#                  (2026-12-27: QuickTimeComponents' __TEXT,__const has the flag
#                  0x400 and holds data tables that decode as 120 words of the 22)
#
# forms22.tsv (2026-12-27): per file, slice and function, the words of each
# of the 22 forms that trap on the Xenon (TRAP22), one line per form.
#
# The file list: the programs of PROGRAMS below, the programs of the launchd
# jobs in ROOT/System/Library/LaunchDaemons and LaunchAgents that start at
# load (RunAtLoad or KeepAlive true, not Disabled), and every library these
# load through their load commands (LC_LOAD_DYLIB, LC_LOAD_WEAK_DYLIB,
# LC_REEXPORT_DYLIB, LC_LOAD_DYLINKER), closed over the libraries too.
#
# A word is AltiVec when it decodes to one of the 175 forms of the table:
# primary 4 (VA by the low 6 bits, VC by the low 10 bits, VX by the low 11
# bits) or primary 31 with one of the table's X-form extended opcodes and
# bit 31 clear. Reserved fields are not checked. Words with primary 4 and no
# form of the table are counted apart (op4_other: data or not AltiVec).
# Read: sections marked as holding instructions, and every section named __text
# (the kernels' and the kexts' __text carry no flag).
#
# Capability evidence, per function (the symbol before the word):
#   cap_word  lwz rD,-32736(0): the word at 0xFFFF8020, _COMM_PAGE_CPU_CAPABILITIES
#   cap_test  such a lwz followed within 8 words by andi. rX,rD,1 or
#             rlwinm. rX,rD,0,31,31 (kHasAltivec = 0x1)
#   cap_byte  lbz rD,-32732(0): the byte at 0xFFFF8024, _COMM_PAGE_ALTIVEC
#   ppcf      lis rX,0x7070 followed within 4 words by ori/addi 0x6366: Gestalt('ppcf')
# (addresses and bit from cpu_capabilities.h of the 10.3.9 SDK on the G5)
# Per file also: the strings hw.optional.altivec, hw.vectorunit.

import sys, os, struct, array, bisect, re, time, plistlib

PROGRAMS = [
    '/usr/lib/dyld',
    '/sbin/launchd',
    '/bin/launchctl',
    '/System/Library/CoreServices/loginwindow.app/Contents/MacOS/loginwindow',
    '/System/Library/Frameworks/ApplicationServices.framework/Frameworks/CoreGraphics.framework/Resources/WindowServer',
    '/System/Library/CoreServices/Finder.app/Contents/MacOS/Finder',
    '/System/Library/CoreServices/Dock.app/Contents/MacOS/Dock',
    '/System/Library/CoreServices/SystemUIServer.app/Contents/MacOS/SystemUIServer',
    '/System/Library/Frameworks/ApplicationServices.framework/Frameworks/ATS.framework/Support/ATSServer',
    '/System/Library/CoreServices/coreservicesd',
    '/usr/sbin/pboard',
    '/usr/libexec/UserEventAgent',
]

EMU_SET = set('dss dst dstst mfvscr mtvscr vaddcuw vmhaddshs vmhraddshs vmladduhm '
              'vmsummbm vmsumshm vmsumshs vmsumubm vmsumuhm vmsumuhs vmulesb vmulesh '
              'vmuleub vmuleuh vmulosb vmulosh vmuloub vmulouh vpkpx vsubcuw vsum2sws '
              'vsum4sbs vsum4shs vsum4ubs vsumsws vupkhpx vupklpx'.split())
TRAP22 = set('vmhaddshs vmhraddshs vmladduhm vmsumubm vmsummbm vmsumuhm vmsumuhs '
             'vmsumshm vmsumshs vmuleub vmulesb vmuleuh vmulesh vmuloub vmulosb '
             'vmulouh vmulosh vsum4ubs vsum4sbs vsum4shs vsum2sws vsumsws'.split())
STREAM = set('dst dstst dss'.split())
MOVES = set('lvx lvxl stvx stvxl'.split())   # with vxor vD,vA,vA and vor vD,vA,vA: copy and clear

MARK_RE = re.compile(r'(_vec|vec_|^_?vec[A-Z0-9_]|VEC|Vec[A-Z_0-9]|_G4|G4_|7400|7450)')


def marked(name):
    low = name.lower()
    for s in ('altivec', 'vmx', 'simd', 'velocity'):
        if s in low:
            return True
    return MARK_RE.search(name) is not None

CPU_PPC = 18
CPU_PPC64 = 0x01000012
LC_SEGMENT, LC_SYMTAB, LC_LOAD_DYLIB, LC_LOAD_DYLINKER = 0x1, 0x2, 0xc, 0xe
LC_SEGMENT_64, LC_LOAD_WEAK_DYLIB, LC_REEXPORT_DYLIB = 0x19, 0x80000018, 0x8000001f
LC_LAZY_LOAD_DYLIB = 0x20
S_ATTR_PURE_INSTRUCTIONS, S_ATTR_SOME_INSTRUCTIONS = 0x80000000, 0x00000400


def read_table(path):
    va, vc, vx, x31 = {}, {}, {}, {}
    for line in open(path):
        if line.startswith('#') or not line.strip():
            continue
        f = line.rstrip('\n').split('\t')
        mn, form, prim, xo = f[0], f[1], int(f[2]), int(f[3])
        if prim == 31:
            x31[xo] = mn
        elif form == 'VA':
            va[xo] = mn
        elif form == 'VXR':
            vc[xo] = mn
        else:
            vx[xo] = mn
    return va, vc, vx, x31


def slices(data):
    magic = struct.unpack('>I', data[:4])[0]
    if magic == 0xcafebabe:
        n = struct.unpack('>I', data[4:8])[0]
        out = []
        for i in range(n):
            ct, cs, off, size, al = struct.unpack('>iiIII', data[8 + 20 * i:28 + 20 * i])
            out.append((ct, cs & 0xffffff, off, size))
        return out
    if magic in (0xfeedface, 0xfeedfacf):
        ct, cs = struct.unpack('>ii', data[4:12])
        return [(ct, cs & 0xffffff, 0, len(data))]
    return []


def parse(data, off):
    magic = struct.unpack('>I', data[off:off + 4])[0]
    is64 = magic == 0xfeedfacf
    if magic not in (0xfeedface, 0xfeedfacf):
        return None
    ftype, ncmds = struct.unpack('>II', data[off + 12:off + 20])
    p = off + (32 if is64 else 28)
    secs, libs, symtab = [], [], None
    for i in range(ncmds):
        cmd, size = struct.unpack('>II', data[p:p + 8])
        if cmd == LC_SEGMENT or cmd == LC_SEGMENT_64:
            if is64:
                nsects = struct.unpack('>I', data[p + 64:p + 68])[0]
                q = p + 72
                for j in range(nsects):
                    sect = data[q:q + 16].rstrip('\0')
                    addr, sz, soff = struct.unpack('>QQI', data[q + 32:q + 52])
                    flags = struct.unpack('>I', data[q + 64:q + 68])[0]
                    secs.append((sect, addr, sz, soff, flags))
                    q += 80
            else:
                nsects = struct.unpack('>I', data[p + 48:p + 52])[0]
                q = p + 56
                for j in range(nsects):
                    sect = data[q:q + 16].rstrip('\0')
                    addr, sz, soff = struct.unpack('>III', data[q + 32:q + 44])
                    flags = struct.unpack('>I', data[q + 56:q + 60])[0]
                    secs.append((sect, addr, sz, soff, flags))
                    q += 68
        elif cmd == LC_SYMTAB:
            symtab = struct.unpack('>IIII', data[p + 8:p + 24])
        elif cmd in (LC_LOAD_DYLIB, LC_LOAD_WEAK_DYLIB, LC_REEXPORT_DYLIB, LC_LAZY_LOAD_DYLIB, LC_LOAD_DYLINKER):
            so = struct.unpack('>I', data[p + 8:p + 12])[0]
            libs.append(data[p + so:p + size].split('\0')[0])
        p += size
    return is64, secs, libs, symtab, ftype


def symbols(data, off, is64, symtab):
    if not symtab:
        return [], []
    symoff, nsyms, stroff, strsize = symtab
    ent = 16 if is64 else 12
    addrs = {}
    for i in range(nsyms):
        b = off + symoff + ent * i
        strx, ntype, nsect, ndesc = struct.unpack('>IBBH', data[b:b + 8])
        if ntype & 0xe0:      # N_STAB
            continue
        if (ntype & 0x0e) != 0x0e:   # N_SECT
            continue
        if is64:
            val = struct.unpack('>Q', data[b + 8:b + 16])[0]
        else:
            val = struct.unpack('>I', data[b + 8:b + 12])[0]
        s = off + stroff + strx
        name = data[s:data.index('\0', s)]
        if val not in addrs or (addrs[val].startswith('L') and not name.startswith('L')):
            addrs[val] = name
    keys = sorted(addrs)
    return keys, [addrs[k] for k in keys]


CODE_NAMES = ('__text', '__textcoal_nt', '__coalesced_text')
CODE_ONLY = False


def is_code(sect, flags):
    if CODE_ONLY:
        return bool(flags & S_ATTR_PURE_INSTRUCTIONS) or sect in CODE_NAMES
    return bool(flags & (S_ATTR_PURE_INSTRUCTIONS | S_ATTR_SOME_INSTRUCTIONS)) or sect == '__text'


def scan_slice(data, off, size, tbl):
    va, vc, vx, x31 = tbl
    r = parse(data, off)
    if r is None:
        return None
    is64, secs, libs, symtab, ftype = r
    keys, names = symbols(data, off, is64, symtab)
    funcs = {}
    mns = {}
    f22 = {}
    tot = dict(words=0, av=0, moves=0, emu=0, trap22=0, stream=0, vrsave=0, op4_other=0,
               cap_word=0, cap_test=0, cap_byte=0, ppcf=0)

    def fn(addr):
        i = bisect.bisect_right(keys, addr) - 1
        if i < 0:
            return '(none)'
        return names[i]

    for (sect, addr, sz, soff, flags) in secs:
        if not is_code(sect, flags):
            continue            # kernels' and kexts' __text carry no instruction flag
        if soff == 0 or sz == 0:
            continue
        raw = data[off + soff:off + soff + sz - (sz % 4)]
        a = array.array('I')
        a.fromstring(raw)
        if sys.byteorder == 'little':
            a.byteswap()
        tot['words'] += len(a)
        n = len(a)
        for i in xrange(n):
            w = a[i]
            top = w >> 26
            if top == 4:
                mn = va.get(w & 0x3f)
                if mn is None:
                    mn = vc.get(w & 0x3ff)
                    if mn is None:
                        mn = vx.get(w & 0x7ff)
                if mn is None:
                    tot['op4_other'] += 1
                    continue
            elif top == 31:
                if w & 1:
                    continue
                x = (w >> 1) & 0x3ff
                mn = x31.get(x)
                if mn is None:
                    if (x == 339 or x == 467) and ((w >> 11) & 0x3ff) == 8:
                        f = funcs.setdefault(fn(addr + 4 * i), [0] * 9)
                        f[3] += 1
                        tot['vrsave'] += 1
                    continue
            elif top == 32:
                if (w & 0x1fffff) == 0x8020:
                    rd = (w >> 21) & 31
                    f = funcs.setdefault(fn(addr + 4 * i), [0] * 9)
                    f[4] += 1
                    tot['cap_word'] += 1
                    for k in range(i + 1, min(n, i + 9)):
                        v = a[k]
                        if ((v >> 26) == 28 and ((v >> 21) & 31) == rd and (v & 0xffff) == 1) or \
                           ((v >> 26) == 21 and ((v >> 21) & 31) == rd and (v & 0xffff) == 0x07ff):
                            f[5] += 1
                            tot['cap_test'] += 1
                            break
                continue
            elif top == 34:
                if (w & 0x1fffff) == 0x8024:
                    f = funcs.setdefault(fn(addr + 4 * i), [0] * 9)
                    f[6] += 1
                    tot['cap_byte'] += 1
                continue
            elif top == 15:
                if (w & 0x1fffff) == 0x7070:
                    rd = (w >> 21) & 31
                    for k in range(i + 1, min(n, i + 5)):
                        v = a[k]
                        if (v >> 26) in (24, 14) and ((v >> 16) & 31) == rd and (v & 0xffff) == 0x6366:
                            f = funcs.setdefault(fn(addr + 4 * i), [0] * 9)
                            f[7] += 1
                            tot['ppcf'] += 1
                            break
                continue
            else:
                continue
            f = funcs.setdefault(fn(addr + 4 * i), [0] * 9)
            f[0] += 1
            tot['av'] += 1
            mns[mn] = mns.get(mn, 0) + 1
            if mn in EMU_SET:
                f[1] += 1
                tot['emu'] += 1
            if mn in TRAP22:
                f[2] += 1
                tot['trap22'] += 1
                key = (fn(addr + 4 * i), mn)
                f22[key] = f22.get(key, 0) + 1
            if mn in STREAM:
                tot['stream'] += 1
            if mn in MOVES or (mn in ('vxor', 'vor') and ((w >> 16) & 31) == ((w >> 11) & 31)):
                f[8] += 1
                tot['moves'] += 1
    return is64, libs, tot, funcs, len(keys), ftype, mns, f22


def resolve(root, path, loader):
    if path.startswith('@executable_path') or path.startswith('@loader_path'):
        path = os.path.join(os.path.dirname(loader), path.split('/', 1)[1])
    full = os.path.normpath(root.rstrip('/') + '/' + path.lstrip('/'))
    if os.path.isfile(full):
        return path
    return None


def launchd_programs(root, outdir):
    out = []
    for d in ('System/Library/LaunchDaemons', 'System/Library/LaunchAgents'):
        dd = os.path.join(root, d)
        if not os.path.isdir(dd):
            continue
        for name in sorted(os.listdir(dd)):
            if not name.endswith('.plist'):
                continue
            p = os.path.join(dd, name)
            try:
                pl = plistlib.readPlist(p)
            except Exception:
                tmp = os.path.join(outdir, 'plist.tmp')
                os.system("plutil -convert xml1 -o '%s' '%s' >/dev/null 2>&1" % (tmp, p))
                try:
                    pl = plistlib.readPlist(tmp)
                except Exception:
                    print 'unreadable plist', p
                    continue
            if pl.get('Disabled'):
                continue
            ka = pl.get('KeepAlive')
            if not (pl.get('RunAtLoad') or ka is True or (isinstance(ka, dict) and ka) or pl.get('OnDemand') is False):
                continue
            prog = pl.get('Program') or (pl.get('ProgramArguments') or [None])[0]
            if prog:
                out.append((prog, d.split('/')[-1] + '/' + name))
    return out


def main():
    root, table, outdir = sys.argv[1], sys.argv[2], sys.argv[3]
    want64 = '--ppc64' in sys.argv
    closure = '--noclosure' not in sys.argv
    global CODE_ONLY
    CODE_ONLY = '--code-only' in sys.argv
    tbl = read_table(table)
    if '--only' in sys.argv:
        roots = [(sys.argv[sys.argv.index('--only') + 1], 'only')]
    elif '--files' in sys.argv:
        roots = [(l.strip(), 'list') for l in open(sys.argv[sys.argv.index('--files') + 1]) if l.strip()]
    else:
        roots = [(p, 'start list') for p in PROGRAMS] + launchd_programs(root, outdir)
    real = {}
    t0 = time.time()
    todo, seen, why, missing = [], {}, {}, []
    for p, w in roots:
        if p not in why:
            why[p] = w
            todo.append(p)
    files = open(os.path.join(outdir, 'files.tsv'), 'w')
    files.write('#path\tkind\tslice\tsubtype\twords\tav\temu\ttrap22\tstream\tvrsave\top4_other\t'
                'av_funcs\tav_funcs_marked\tcap_word\tcap_test\tcap_byte\tppcf\tsysctl\tsyms\twhy\tmoves\tav_funcs_moves_only\n')
    funcf = open(os.path.join(outdir, 'funcs.tsv'), 'w')
    mnf = open(os.path.join(outdir, 'mnemonics.tsv'), 'w')
    mnf.write('#path\tslice\tmnemonic (base form; record and T variants counted under it)\tcount\n')
    funcf.write('#path\tslice\tfunction\tav\temu\ttrap22\tvrsave\tcap_word\tcap_test\tcap_byte\tppcf\tmarked\tmoves\n')
    f22f = open(os.path.join(outdir, 'forms22.tsv'), 'w')
    f22f.write('#path\tslice\tfunction\tform (one of the 22 that trap on the Xenon)\tcount\n')
    while todo:
        p = todo.pop(0)
        if p in seen:
            continue
        seen[p] = 1
        full = os.path.normpath(root.rstrip('/') + '/' + p.lstrip('/'))
        if not os.path.isfile(full):
            missing.append(p + '\t' + why.get(p, ''))
            continue
        rp = os.path.realpath(full)
        if rp in real:
            continue
        real[rp] = p
        data = open(full, 'rb').read()
        sl = slices(data)
        sysc = []
        for s in ('hw.optional.altivec', 'hw.vectorunit'):
            if s in data:
                sysc.append(s)
        for (ct, cs, so, ssz) in sl:
            if ct == CPU_PPC:
                tag = 'ppc'
            elif ct == CPU_PPC64 and want64:
                tag = 'ppc64'
            else:
                continue
            r = scan_slice(data, so, ssz, tbl)
            if r is None:
                continue
            is64, libs, tot, funcs, nsyms, ftype, mns, f22 = r
            for k in sorted(mns):
                mnf.write('%s\t%s\t%s\t%d\n' % (p, tag, k, mns[k]))
            for k in sorted(f22):
                f22f.write('%s\t%s\t%s\t%s\t%d\n' % (p, tag, k[0], k[1], f22[k]))
            kind = {2: 'prog', 6: 'lib', 7: 'dyld', 8: 'bundle'}.get(ftype, str(ftype))
            if tag == 'ppc' and closure:
                for lib in libs:
                    q = resolve(root, lib, p)
                    if q is None:
                        if lib not in why:
                            why[lib] = 'loaded by ' + p
                            missing.append(lib + '\tloaded by ' + p)
                        continue
                    if q not in why:
                        why[q] = 'loaded by ' + p
                    if q not in seen:
                        todo.append(q)
            avf = [k for k in funcs if funcs[k][0]]
            mk = [k for k in avf if marked(k)]
            files.write('\t'.join(map(str, [p, kind, tag, cs, tot['words'], tot['av'], tot['emu'], tot['trap22'],
                                           tot['stream'], tot['vrsave'], tot['op4_other'], len(avf), len(mk),
                                           tot['cap_word'], tot['cap_test'], tot['cap_byte'], tot['ppcf'],
                                           ','.join(sysc) or '-', nsyms, why.get(p, ''), tot['moves'],
                                           len([k for k in avf if funcs[k][8] == funcs[k][0]])])) + '\n')
            for k in sorted(funcs):
                f = funcs[k]
                funcf.write('\t'.join(map(str, [p, tag, k] + f[:8] + [marked(k) and 'y' or 'n', f[8]])) + '\n')
        files.flush()
    files.close()
    print 'files', len(real), 'seconds', int(time.time() - t0)
    funcf.close()
    f22f.close()
    mnf.close()
    open(os.path.join(outdir, 'missing.txt'), 'w').write('\n'.join(missing) + '\n')
    lst = open(os.path.join(outdir, 'list.tsv'), 'w')
    for p in sorted(seen):
        lst.write(p + '\t' + why.get(p, '') + '\n')
    lst.close()


if __name__ == '__main__':
    main()
