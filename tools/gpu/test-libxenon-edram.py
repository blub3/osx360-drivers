#!/usr/bin/env python3
"""Host test of decision 7 (XenosGPUEdramInit): XenosGPU's port of libxenon's edram_init. Text only.

Usage: python3 -I test-libxenon-edram.py LIBXENON_EDRAM_C LIBXENON_XE_C [XENOSEDRAM_O]

libxenon's drivers/xenos/edram.c and xe.c (Free60Project/libxenon, commit 6be28d94) are read as text; nothing
of them is compiled or run here (CLAUDE.md, section 8). XENOSEDRAM_O is XenosGPU's own object, built on the G5
(XenosGPU/build_tiger/src/XenosEdram.o), read as bytes.
1. Text: the part of XenosEdram.c between "libxenon-edram begin" and "libxenon-edram end" is edram.c from line 18
   to the end, byte for byte. Everything below about edram.c therefore holds for the port's text as well.
2. Names: every libxenon name edram.c uses is mapped by XenosEdramShim.h to the expected xeEdram* function with
   its arguments in the same order, and XenosGPU_Edram.cpp's functions reach the GPU as libxenon's do
   (register read, register write, one ring word).
3. Draws: edram_4c, edram_974, edram_9e4 and edram_72c are walked as text (only rput32 of a constant or of
   reloc[n] is accepted; reloc[] from edram_init's own lines) and checked as PM4 packets: lengths end exactly,
   no write to RBBM_SOFT_RESET or an interrupt mask.
4. Sync: libxenon's Xe_pDebugSync (xe.c: Xe_pWriteReg 0x15e0, Xe_Execute -> Xe_pBlockUntilIdle) walked to its
   ring words, compared word for word with XenosGPU_Edram.cpp's (the token aside).
5. Registers: every MMIO register edram.c reads or writes; none forbidden; every one it reads is in the port's
   before/after dump.
6. Tables (with XENOSEDRAM_O): edram.c's float tables, good_crc and its int tables, as big-endian bytes, must be
   in the compiled object.
7. Compared by reading: every loop, wait and jump in edram.c is listed with its line; these and the values
   computed at run time are not executed here.
8. Planted faults (a draw word, a float, a CRC word, xe.c's idle-wait value, a byte of the port's text) must each
   fail a check.
A host result, not proof for the hardware. Exit 0 and "PASS" on success.
"""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, '..', '..', 'XenosGPU', 'src')
BASE = 0x1F100000   # any 1 MiB aligned address: reloc[] values are base plus constants
# byte addresses (a2xx dword index * 4)
FORBIDDEN = {0x00F0: 'RBBM_SOFT_RESET', 0x0ED0: 'RBBM_INT_CNTL', 0x07C8: 'CP_INT_CNTL', 0x34D0: 'SQ_INT_CNTL',
             0x2908: 'MH_INTERRUPT_MASK'}
SHIM_MAP = {   # libxenon name -> the shim's body, as a regex
    'xenos_write32': r'xeEdramW32\(\(reg\), \(val\)\)', 'xenos_read32': r'xeEdramR32\(reg\)',
    'w32': r'xeEdramW32\(\(reg\), \(val\)\)', 'r32': r'xeEdramR32\(reg\)', 'rput32': r'xeEdramPut\(word\)',
    'udelay': r'xeEdramDelay\(us\)', 'printf': r'XE_EDRAM_LOG\(__VA_ARGS__\)',
    'Xe_pAlloc': r'xeEdramAlloc\(\(base\), \(size\), \(align\)\)', 'Xe_pDebugSync': r'xeEdramDebugSync\(\)',
    'Xe_pSyncToDevice': r'xeEdramBarrier\(\)', 'Xe_pSyncFromDevice': r'xeEdramBarrier\(\)',
    'memset': r'xeEdramMemset\(\(p\), \(v\), \(n\)\)', 'memcpy': r'xeEdramMemcpy\(\(d\), \(s\), \(n\)\)',
    'Xe_Fatal': r'do \{ xeEdramFail\(msg\); return; \} while \(0\)', 'abort': r'xeEdramFail\(.*\)',
    'assert': r'\(\(e\) \? \(void\)0 : xeEdramFail\(.*\)\)', 'float': r'static const XeFloatBits'}
KERNEL_MAP = [   # XenosGPU_Edram.cpp: what each function must do, in order
    ('xeEdramR32', r'XenosEdramPort::r32\(reg\)'), ('xeEdramW32', r'XenosEdramPort::w32\(reg, value\)'),
    ('xeEdramPut', r'XenosEdramPort::put\(word\)'),
    ('XenosEdramPort::r32', r'return P::gpu->readReg\(reg\);'),
    ('XenosEdramPort::w32', r'P::gpu->writeReg\(reg, value\);'), ('XenosEdramPort::put', r'P::gpu->ring\(word\);')]


def strip(text):
    text = re.sub(r'/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m.group(0)), text, flags=re.S)
    return re.sub(r'//[^\n]*', '', text)


def block(text, start):
    """text[start] is '{' -> the text inside the matching braces."""
    depth, i = 0, start
    while True:
        depth += {'{': 1, '}': -1}.get(text[i], 0)
        i += 1
        if depth == 0:
            return text[start + 1:i - 1]


def function(text, name):
    m = re.search(r'\b' + re.escape(name) + r'\s*\([^)]*\)\s*\{', text)
    if not m:
        raise ValueError('no function ' + name)
    return block(text, m.end() - 1)


def walk_draws(edram_c):
    text = strip(edram_c)
    reloc = {}
    for k, expr in re.findall(r'reloc\[(\d)\]\s*=\s*([^;]+);', function(text, 'edram_init')):
        if not re.fullmatch(r'[\sbase()+|<x0-9a-fA-F]*', expr):
            raise ValueError('reloc expression not understood: ' + expr)
        reloc[int(k)] = eval(expr, {'__builtins__': {}}, {'base': BASE}) & 0xFFFFFFFF
    draws = {}
    for name in ('edram_4c', 'edram_974', 'edram_9e4', 'edram_72c'):
        words = []
        for stmt in [s.strip() for s in function(text, name).split(';') if s.strip()]:
            m = re.fullmatch(r'rput32\((0x[0-9a-fA-F]+|reloc\[(\d)\])\)', stmt)
            if not m:
                raise ValueError(f'{name}: statement not understood: {stmt}')
            words.append(reloc[int(m.group(2))] if m.group(2) else int(m.group(1), 16))
        draws[name] = words
    return draws


def packets(words):
    errors, opcodes, regs = [], set(), set()
    i = 0
    while i < len(words):
        h = words[i]
        kind, count = h >> 30, ((h >> 16) & 0x3FFF) + 1
        if kind == 0:
            reg = h & 0x7FFF
            regs.update([reg] if (h >> 15) & 1 else range(reg, reg + count))
        elif kind == 3:
            opcodes.add((h >> 8) & 0x7F)
        else:
            errors.append(f'packet type {kind} at word {i}')
            count = 0
        i += 1 + count
    if i != len(words):
        errors.append(f'the last packet ends at word {i}, the draw at {len(words)}')
    errors += [f'writes {FORBIDDEN[r * 4]} (0x{r * 4:04x})' for r in sorted(regs) if r * 4 in FORBIDDEN]
    return errors, opcodes, regs


def libxenon_sync(xe_c):
    """Xe_pDebugSync's ring words, walked from xe.c's text: Xe_pWriteReg -> CP_PACKET0(reg, 0), value."""
    text = strip(xe_c)
    m = re.search(r'#define\s+CP_PACKET0\(\s*reg,\s*n\s*\)\s*\\\s*\(RADEON_CP_PACKET0 \| \(\(n\) << 16\) \| '
                  r'\(\(reg\) >> 2\)\)', text)
    p0 = int(re.search(r'#define\s+RADEON_CP_PACKET0\s+(0x[0-9a-fA-F]+)', text).group(1), 16)
    if not m or 'rput32(CP_PACKET0(reg, 0));\n\trput32(val);' not in function(text, 'Xe_pWriteReg'):
        raise ValueError('xe.c: CP_PACKET0 or Xe_pWriteReg not as expected')

    def calls(name):
        out = []
        for callee, args in re.findall(r'(\w+)\(xe(?:, ([^;]*))?\);', function(text, 'void ' + name)):
            if callee == 'Xe_pWriteReg':
                reg, val = [a.strip() for a in args.split(',')]
                out += [p0 | (int(reg, 16) >> 2), 'token' if val == 'xe->frameidx' else int(val, 16)]
            elif callee in ('Xe_Execute', 'Xe_pBlockUntilIdle'):
                out += calls(callee)
            elif callee == 'Xe_pRBKick':
                out.append('submit')
        return out
    return calls('Xe_pDebugSync')


def port_sync(cpp):
    body = function(cpp, 'void XenosEdramPort::debugSync')
    out = []
    for m in re.finditer(r'xeEdramPut\((0x[0-9a-fA-F]+|token)\)|P::gpu->submit\(\)', body):
        out.append('submit' if m.group(0).startswith('P::') else 'token' if m.group(1) == 'token'
                   else int(m.group(1), 16))
    return out


def registers(edram_c):
    """MMIO registers edram.c reads and writes, without edram_p2's r8/r9 branches: edram_init_state1 calls
    edram_p2(0, 0, 0, 0x11, 0, 0, 0, 1), so r8 = r9 = 0 and those branches (each starting with assert(0)) never run."""
    text = strip(edram_c)
    if 'edram_p2(0, 0, 0, 0x11, 0, 0, 0, 1)' not in text:
        raise ValueError('edram_p2 is not called as expected')
    dead = set()
    while True:
        m = re.search(r'if \((r8|r9)\)\s*\{', text)
        if not m:
            break
        inner = block(text, m.end() - 1)
        dead |= {int(r, 16) for r in re.findall(r'\b(?:xenos_read32|xenos_write32)\((0x[0-9a-fA-F]+)', inner)}
        text = text[:m.start()] + text[m.end() + len(inner) + 1:]
    registers.dead = dead
    reads = {int(r, 16) for r in re.findall(r'\b(?:xenos_read32|r32)\((0x[0-9a-fA-F]+)\)', text)}
    writes = {int(r, 16) for r in re.findall(r'\b(?:xenos_write32|w32)\((0x[0-9a-fA-F]+),', text)}
    return reads, writes


def tables(edram_c):
    """name -> big-endian bytes, for the initialised arrays in edram.c."""
    text = strip(edram_c)
    out = {}
    for kind, name, values in re.findall(r'\b(float|int|uint32_t)\s+(\w+)\[\d*\]\s*=\s*\{([^}]*)\}', text):
        vals = [v.strip() for v in values.split(',') if v.strip()]
        if kind == 'float':
            out[name] = struct.pack(f'>{len(vals)}f', *[float(v) for v in vals])
        else:
            out[name] = struct.pack(f'>{len(vals)}I', *[int(v, 0) & 0xFFFFFFFF for v in vals])
    return out


def loops(edram_c):
    lines = edram_c.splitlines()
    clean = strip(edram_c).splitlines()
    out, func = [], '?'
    for n, line in enumerate(clean, 1):
        m = re.match(r'^\w[\w\s\*]*\b(\w+)\s*\(', line)
        if m and not line.rstrip().endswith(';'):
            func = m.group(1)
        if re.search(r'\b(for|while|goto)\b|^\s*\w+:\s*;?\s*$', line):
            out.append(f'edram.c:{n} ({func}): {lines[n - 1].strip()}')
    return out


def check(edram_c, xe_c, port_c, shim, cpp, obj, say=print):
    failures = []
    # 1. Text.
    begin = port_c.index('\n', port_c.index('// libxenon-edram begin')) + 1
    region = port_c[begin:port_c.index('// libxenon-edram end')]
    source = ''.join(edram_c.splitlines(keepends=True)[17:])
    if region not in (source, source + '\n'):
        failures.append('text: the region is not edram.c from line 18 to the end')
    else:
        say(f'text: XenosEdram.c carries edram.c lines 18 to {edram_c.count(chr(10))} unchanged ({len(source)} bytes)')
    # 2. Names.
    defines = dict(re.findall(r'^#define\s+(\w+)(?:\([^)]*\))?\s+(.*?)\s*$', shim, flags=re.M))
    for name, want in SHIM_MAP.items():
        if name not in defines or not re.fullmatch(want, defines[name]):
            failures.append(f'shim: {name} -> {defines.get(name)!r}, want {want}')
    if re.search(r'static const u32 xenos_id = 0x5841;', shim) is None:
        failures.append('shim: xenos_id is not 0x5841')
    for name, want in KERNEL_MAP:
        try:
            body = function(cpp, name)
        except ValueError as e:
            failures.append(f'kernel: {e}')
            continue
        if not re.search(want, body):
            failures.append(f'kernel: {name} does not do {want}')
    used = set(re.findall(r'\b(\w+)\s*\(', strip(region))) & (set(SHIM_MAP) | {'Xe_Fatal'})
    say(f'names: {len(SHIM_MAP)} shim mappings and {len(KERNEL_MAP)} kernel functions as expected; '
        f'edram.c uses {", ".join(sorted(used))}')
    # 3. Draws.
    draws = walk_draws(edram_c)
    for name, words in draws.items():
        errors, opcodes, regs = packets(words)
        failures += [f'{name}: {e}' for e in errors]
        say(f'walk {name}: {len(words)} words, type 3 opcodes {" ".join(f"0x{o:02x}" for o in sorted(opcodes))}, '
            f'{len(regs)} registers written, none forbidden' if not errors else f'walk {name}: {errors}')
    most = max(len(draws['edram_4c']) + len(draws['edram_974']) + len(draws['edram_9e4']),
               len(draws['edram_72c'])) + 4
    say(f'most ring words between two syncs: {most} (port limit {0x8000 // 4 - 64})')
    if most > 0x8000 // 4 - 64:
        failures.append('a batch exceeds the ring')
    # 4. Sync.
    want, got = libxenon_sync(xe_c), port_sync(cpp)
    if want != got:
        failures.append(f'sync: libxenon {want}, port {got}')
    else:
        say('sync: ' + ' '.join(w if isinstance(w, str) else f'0x{w:08x}' for w in got) + ' (identical)')
    # 5. Registers.
    reads, writes = registers(edram_c)
    for r in sorted(reads | writes):
        if r in FORBIDDEN:
            failures.append(f'edram.c touches {FORBIDDEN[r]}')
    dumped = {int(r, 16) for r in re.findall(r'0x([0-9a-f]{4})', cpp[cpp.index('kEdramRegisters[]'):
                                                                      cpp.index('};', cpp.index('kEdramRegisters[]'))])}
    missing = reads - dumped
    if missing:
        failures.append('dump: registers read by edram.c but not dumped: ' + ' '.join(f'0x{r:04x}' for r in sorted(missing)))
    say(f'registers: reads {" ".join(f"{r:04x}" for r in sorted(reads))}; writes {" ".join(f"{r:04x}" for r in sorted(writes))}; '
        f'none forbidden; every read one dumped; only written: {" ".join(f"{r:04x}" for r in sorted(writes - reads))}; '
        f'only in the r8/r9 branches: {" ".join(f"{r:04x}" for r in sorted(registers.dead - reads - writes))}')
    # 6. Tables.
    if obj is not None:
        need = {'reg_00', 'reg_40', 'reg_b0', 'reg_80', 'reg_98', 'reg_d0', 'good_crc', 'useful', 'valid'}
        found, absent = [], []
        for name, raw in tables(edram_c).items():
            (found if raw in obj else absent).append(name)
        failures += [f'table {n} is not in XenosEdram.o' for n in sorted(need & set(absent))]
        say(f'tables in XenosEdram.o: {" ".join(sorted(set(found)))} found'
            + (f'; {" ".join(sorted(set(absent)))} not stored as a whole (built by code; compared by reading)'
               if set(absent) - need else ''))
    return failures


def main():
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    edram_c, xe_c = open(sys.argv[1]).read(), open(sys.argv[2]).read()
    obj = open(sys.argv[3], 'rb').read() if len(sys.argv) == 4 else None
    port_c = open(os.path.join(SRC, 'XenosEdram.c')).read()
    shim = open(os.path.join(SRC, 'XenosEdramShim.h')).read()
    cpp = open(os.path.join(SRC, 'XenosGPU_Edram.cpp')).read()
    failures = check(edram_c, xe_c, port_c, shim, cpp, obj)
    # 7. Compared by reading.
    listed = loops(edram_c)
    print(f'compared by reading (not executed here): {len(listed)} loops, waits and jumps, plus the values computed '
          f'at run time (edram_p2/p3/p4 phase results, the PRNG, the CRC verdicts):')
    for line in listed:
        print('  ' + line)
    # 8. Planted faults.
    quiet = lambda *a: None
    plants = [('draw word', 'edram', 'rput32(0x00002318);', 'rput32(0x00002319);'),
              ('float', 'edram', '1599.5,   -0.5', '1599.0,   -0.5'),
              ('CRC word', 'edram', '0x9D065F66, 0x360A6AD8, 0xA5A5A5A5, 0xA5A5A5A5, \n',
               '0x9D065F66, 0x360A6AD9, 0xA5A5A5A5, 0xA5A5A5A5, \n'),
              ('idle-wait value', 'xe', 'Xe_pWriteReg(xe, 0x1720, 0x20000);', 'Xe_pWriteReg(xe, 0x1720, 0x20001);'),
              ('port text', 'port', 'edram_write(0x5001, 7);', 'edram_write(0x5001, 6);')]
    for name, where, old, new in plants:
        e, x, p = edram_c, xe_c, port_c
        if where == 'edram':
            # a changed source with the unchanged port: the text check must fail; the walk/table checks must too
            e = e.replace(old, new, 1)
        elif where == 'xe':
            x = x.replace(old, new, 1)
        else:
            p = p.replace(old, new, 1)
        if (e, x, p) == (edram_c, xe_c, port_c):
            failures.append(f'planted fault "{name}": text not found')
            continue
        got = [f for f in check(e, x, p, shim, cpp, obj, quiet) if f not in failures]
        if not got:
            failures.append(f'planted fault "{name}" not found')
        else:
            print(f'planted fault "{name}": found ({"; ".join(g[:60] for g in got)})')
    for f in failures:
        print('FAIL:', f)
    print(f'{"FAIL" if failures else "PASS"}: {len(failures)} failures')
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main())
