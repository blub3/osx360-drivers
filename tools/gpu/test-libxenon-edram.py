#!/usr/bin/env python3
"""Host test of decision 7 (XenosGPUEdramInit): XenosGPU's port of libxenon's edram_init.

Usage: python3 -I test-libxenon-edram.py LIBXENON_EDRAM_C [XENOSEDRAM_C]

libxenon's drivers/xenos/edram.c (Free60Project/libxenon, commit 6be28d94) is the source. It is read as text and
compiled on this PC only against the mock below; nothing of it is run on any machine but this one.
1. Text: the part of XenosEdram.c between "libxenon-edram begin" and "libxenon-edram end" is edram.c from line 18
   to the end, byte for byte.
2. Walk: libxenon's four training draws (edram_4c, edram_974, edram_9e4, edram_72c) are walked as text: every
   statement must be rput32 of a constant or of reloc[n] (reloc[] from edram_init's own lines). The walked words
   are checked as PM4 packets (lengths end exactly; no write to RBBM_SOFT_RESET or an interrupt mask).
3. Two programs against the same mock GPU (a register file, the indirect EDRAM registers behind 0x3c40/0x3c44/
   0x3c48, CRC values from edram.c's good_crc table): "libxenon" is edram.c as published, with libxenon's own
   definitions (xe_internal.h:14 rput32, xe.c:1284 Xe_pDebugSync, xe.c:1223 Xe_pBlockUntilIdle); "port" is
   XenosEdram.c's text with XenosEdramShim.h and host copies of XenosGPU_Edram.cpp's xeEdram* functions (same
   bounds; the kernel file itself is not compiled here). Every register read and write, ring word, submit and
   delay is traced; the two traces must be identical (the scratch token after 0x578 aside), for a training that
   works at once, one that needs edram.c's fix loop (edram_72c), and one that never works (Xe_Fatal after 4 tries).
   The port's ring words must also equal the walked draws, the buffer the float tables and the PRNG words.
4. Bounded failures (port only): EDRAM busy for ever, a GPU that never finishes a draw, edram_p2's register check
   failing. Each must end, with one failure line, within the source's own loop bounds.
5. Planted faults in a copy of edram.c (a draw word, a dropped draw word, a loop bound, a register value) must
   each make the traces differ.
A host result, not proof for the hardware. Exit 0 and "PASS" on success.
"""
import os
import re
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
PORT = os.path.join(HERE, '..', '..', 'XenosGPU', 'src', 'XenosEdram.c')
SHIM = os.path.join(HERE, '..', '..', 'XenosGPU', 'src', 'XenosEdramShim.h')
BASE = 0x1F100000          # the mock's buffer address (heap base + 1 MiB on this boot profile's layout)
RING_LIMIT = 0x8000 // 4 - 64   # XenosGPU_Edram.cpp: ring words between two submits
FORBIDDEN_REGS = {0x003C: 'RBBM_SOFT_RESET', 0x03B4: 'RBBM_INT_CNTL', 0x01F2: 'CP_INT_CNTL',
                  0x0D34: 'SQ_INT_CNTL', 0x0A42: 'MH_INTERRUPT_MASK'}

MOCK_H = r'''
#include <stdint.h>
typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t u8;
void mock_w32(int reg, u32 value);
u32 mock_r32(int reg);
void mock_put(u32 word);
void mock_submit(void);
void mock_delay(u32 us);
void mock_end(const char *why);
void mock_log(const char *fmt, ...);
extern u32 mock_base;
extern unsigned char mock_buffer[0x4000];
'''

MOCK_C = r'''
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "mock.h"
enum { GOOD, FIXABLE, BAD, STUCK, NOSYNC, P2FAIL };
int mock_mode;
FILE *mock_trace;
u32 mock_base = BASE;
unsigned char mock_buffer[0x4000] __attribute__((aligned(16)));
static u32 regs[0x10000 / 4], ind[0x10000], wlatch, rlatch, crcidx, nsync;
static const u32 good[24] = {
  0xEBBCB7D0, 0xB7599E02, 0x0AEA2A7A, 0x2CABD6B8, 0xA5A5A5A5, 0xA5A5A5A5, 0xE57C27BE, 0x43FA90AA,
  0x9D065F66, 0x360A6AD8, 0xA5A5A5A5, 0xA5A5A5A5, 0xA5A5A5A5, 0xEBBCB7D0, 0xB7599E02, 0x0AEA2A7A,
  0x2CABD6B8, 0xA5A5A5A5, 0xA5A5A5A5, 0xE57C27BE, 0x43FA90AA, 0x9D065F66, 0x360A6AD8, 0xA5A5A5A5 };
static u32 crc(void) {
  u32 i = crcidx++ % 24;
  if (mock_mode == BAD) return 0;
  if (mock_mode == FIXABLE && nsync == 1 && (i == 13 || i == 14)) return 0;   /* determine_broken -> 1 */
  return good[i];
}
void mock_w32(int reg, u32 v) {
  fprintf(mock_trace, "W %04x %08x\n", reg, v);
  regs[(reg & 0xFFFF) / 4] = v;
  if (reg == 0x3c40) wlatch = v;
  if (reg == 0x3c48) ind[wlatch & 0xFFFF] = v;
  if (reg == 0x3c44) rlatch = v;
}
u32 mock_r32(int reg) {
  u32 v = regs[(reg & 0xFFFF) / 4];
  if (reg == 0x3c4c) v = (mock_mode == STUCK) ? 1 : 0;
  else if (reg == 0x3c00) v |= 0x400;
  else if (reg == 0x3c48) {
    if (rlatch == 0x41 || rlatch == 0x1041) v = crc();
    else v = ind[rlatch & 0xFFFF];
    if (mock_mode == P2FAIL && rlatch == 0x5002) v = 0;
  } else if (reg == 0x3ca4 || reg == 0x3ca8) v = crc();
  fprintf(mock_trace, "R %04x %08x\n", reg, v);
  return v;
}
static u32 ringw[1 << 16], nring;
void mock_put(u32 word) { fprintf(mock_trace, "P %08x\n", word); if (nring < (1 << 16)) ringw[nring++] = word; }
void mock_submit(void) {   /* executes the type-0 write to scratch 0 (0x15e0), as a finished GPU would */
  fprintf(mock_trace, "S\n");
  nsync++;
  crcidx = 0;
  if (mock_mode != NOSYNC)
    for (u32 i = 0; i + 1 < nring; i++) if (ringw[i] == 0x00000578) regs[0x15e0 / 4] = ringw[i + 1];
  nring = 0;
}
void mock_delay(u32 us) { fprintf(mock_trace, "D %u\n", us); }
void mock_log(const char *fmt, ...) {
  char line[512]; va_list ap; va_start(ap, fmt); vsnprintf(line, sizeof line, fmt, ap); va_end(ap);
  for (char *p = line; *p; p++) if (*p == '\n') *p = '|';
  fprintf(mock_trace, "L %s\n", line);
}
void mock_end(const char *why) { fprintf(mock_trace, "END %s\n", why); }
void mock_start(int argc, char **argv) {
  static const char *names[] = { "good", "fixable", "bad", "stuck", "nosync", "p2fail" };
  for (int i = 0; i < 6; i++) if (!strcmp(argv[1], names[i])) mock_mode = i;
  mock_trace = fopen(argv[2], "w");
  ind[0x2000] = 0x00000020;   /* EDRAM ID: revision 0x20 */
}
void mock_finish(void) {
  fprintf(mock_trace, "BUF");
  for (int i = 0; i < 0x4000; i += 4) fprintf(mock_trace, " %08x", *(u32 *)(mock_buffer + i));
  fprintf(mock_trace, "\n");
  fclose(mock_trace);
}
'''.replace('BASE', hex(BASE))

# libxenon's side: edram.c as published, with stubs for its headers carrying libxenon's definitions.
REF_STUBS = {
    'xenos/edram.h': 'struct XenosDevice;\nvoid edram_init(struct XenosDevice *xe);\n',
    'xe.h': '#include "mock.h"\nstruct XenosDevice { u32 frameidx; };\n'
            'void Xe_pDebugSync(struct XenosDevice *xe);\n'
            'void *Xe_pAlloc(struct XenosDevice *xe, u32 *base, int size, int align);\n'
            'void Xe_pSyncToDevice(struct XenosDevice *xe, volatile void *data, int len);\n'
            'void Xe_pSyncFromDevice(struct XenosDevice *xe, volatile void *data, int len);\n'
            'void Xe_Fatal(struct XenosDevice *xe, const char *fmt, ...) __attribute__((noreturn));\n',
    'xe_internal.h': '#define rput32(d) mock_put(d)   /* xe_internal.h:14 puts into the ring */\n',
    'time/time.h': '#define udelay(us) mock_delay(us)\n',
    'xetypes.h': '',
}
REF_MAIN = r'''
#include <stdio.h>
#include <setjmp.h>
#include <stdarg.h>
#include "xe.h"
#include "xe_internal.h"
void mock_start(int, char **); void mock_finish(void);
u32 xenos_id = 0x5841;
void xenos_write32(int reg, uint32_t val) { mock_w32(reg, val); }
uint32_t xenos_read32(int reg) { return mock_r32(reg); }
static jmp_buf out;
void Xe_Fatal(struct XenosDevice *xe, const char *fmt, ...) { mock_end(fmt); longjmp(out, 1); }
void *Xe_pAlloc(struct XenosDevice *xe, u32 *base, int size, int align) { *base = mock_base; return mock_buffer; }
void Xe_pSyncToDevice(struct XenosDevice *xe, volatile void *data, int len) {}
void Xe_pSyncFromDevice(struct XenosDevice *xe, volatile void *data, int len) {}
static void Xe_pWriteReg(struct XenosDevice *xe, u32 reg, u32 val) { rput32((reg >> 2) & 0x7FFF); rput32(val); }
void Xe_pDebugSync(struct XenosDevice *xe) {                  /* xe.c:1284, with xe.c:1278 and xe.c:1223 */
  Xe_pWriteReg(xe, 0x15e0, xe->frameidx);
  Xe_pWriteReg(xe, 0x1720, 0x20000);
  mock_submit();
  int timeout = 1 << 24;
  do {
    if (!timeout--) Xe_Fatal(xe, "damn, the GPU seems to hang.");
  } while (mock_r32(0x15e0) != xe->frameidx);
  xe->frameidx++;
}
int main(int argc, char **argv) {
  static struct XenosDevice dev = { 0x100 };
  mock_start(argc, argv);
  if (!setjmp(out)) edram_init(&dev);
  mock_finish();
  return 0;
}
'''
# The port's side: XenosEdram.c's text with XenosEdramShim.h, and host copies of XenosGPU_Edram.cpp's functions.
PORT_HEAD = r'''
typedef unsigned int UInt32;
typedef unsigned char UInt8;
void mock_log(const char *fmt, ...);
#define XE_EDRAM_LOG(...) mock_log(__VA_ARGS__)
UInt32 xeEdramR32(int reg);
void xeEdramW32(int reg, UInt32 value);
void xeEdramPut(UInt32 word);
void xeEdramDebugSync(void);
void *xeEdramAlloc(unsigned int *base, UInt32 size, UInt32 align);
void xeEdramDelay(UInt32 us);
void xeEdramFail(const char *why);
void xeEdramBarrier(void);
void xeEdramMemset(void *p, int value, UInt32 bytes);
void xeEdramMemcpy(void *d, const void *s, UInt32 bytes);
#include "XenosEdramShim.h"
#include "region.inc"
'''
PORT_MAIN = r'''
#include <stddef.h>
#include "mock.h"
void mock_start(int, char **); void mock_finish(void);
struct XenosDevice;
void edram_init(struct XenosDevice *xe);
/* XenosGPU_Edram.cpp's XenosEdramPort, with the mock in place of the GPU (same constants and order). */
static const u32 kSpinLimit = 100000, kSyncPolls = 50000, kTokenBase = 0xED0A0000, kRingLimit = RINGLIMIT;
static const char *failure;
static u32 spinReg = 0xFFFFFFFF, spinCount, batch, token;
void xeEdramFail(const char *why) { if (failure == NULL) { failure = why; mock_end(why); } }
u32 xeEdramR32(int reg) {
  if (failure != NULL) return (reg == 0x3c00) ? 0xFFFFFFFF : 0;
  if ((u32)reg == spinReg) {
    if (++spinCount >= kSpinLimit) { xeEdramFail("a busy wait did not end"); return (reg == 0x3c00) ? 0xFFFFFFFF : 0; }
  } else { spinReg = reg; spinCount = 0; }
  return mock_r32(reg);
}
void xeEdramW32(int reg, u32 v) { if (failure != NULL) return; spinReg = 0xFFFFFFFF; mock_w32(reg, v); }
void xeEdramPut(u32 word) {
  if (failure != NULL) return;
  if (++batch > kRingLimit) { xeEdramFail("more ring words between two syncs than the ring holds"); return; }
  mock_put(word);
}
void xeEdramDebugSync(void) {
  if (failure != NULL) return;
  u32 t = kTokenBase + token++;
  xeEdramPut(0x00000578); xeEdramPut(t); xeEdramPut(0x000005c8); xeEdramPut(0x00020000);
  if (failure != NULL) return;
  mock_submit();
  batch = 0;
  for (u32 i = 0; i < kSyncPolls; i++) if (mock_r32(0x15e0) == t) return;
  xeEdramFail("the GPU did not finish a training draw within 500 ms");
}
void *xeEdramAlloc(unsigned int *base, u32 size, u32 align) { *base = mock_base; return mock_buffer; }
void xeEdramDelay(u32 us) { if (failure == NULL) mock_delay(us); }
void xeEdramBarrier(void) {}
void xeEdramMemset(void *p, int v, u32 n) { volatile u8 *d = p; for (u32 i = 0; i < n; i++) d[i] = (u8)v; }
void xeEdramMemcpy(void *dst, const void *src, u32 n) {
  volatile u8 *d = dst; const u8 *s = src; for (u32 i = 0; i < n; i++) d[i] = s[i];
}
int main(int argc, char **argv) {
  mock_start(argc, argv);
  edram_init(NULL);
  if (failure == NULL) mock_end("trained");
  mock_finish();
  return 0;
}
'''.replace('RINGLIMIT', str(RING_LIMIT))

CFLAGS = ['cc', '-std=gnu99', '-O1', '-w', '-fwrapv']   # -fwrapv: edram.c's PRNG multiplies signed ints


def build(work, name, files):
    exe = os.path.join(work, name)
    subprocess.run(CFLAGS + ['-I', work, '-o', exe] + files, check=True)
    return exe


def run(exe, mode, work):
    out = os.path.join(work, f'{os.path.basename(exe)}-{mode}.trace')
    subprocess.run([exe, mode, out], check=True, timeout=120)
    return open(out).read().splitlines()


def normal(trace):
    """The scratch token after 0x578 differs by design (libxenon: its frame index; XenosGPU: 0xED0A0000 + n)."""
    out, after = [], False
    for line in trace:
        out.append('P token' if after and line.startswith('P ') else line)
        after = (line == 'P 00000578')
    return out


def strip_comments(text):
    text = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
    return re.sub(r'//[^\n]*', ' ', text)


def body(text, name):
    m = re.search(r'\bvoid\s+' + name + r'\s*\(\s*struct\s+XenosDevice\s*\*\s*xe\s*\)\s*\{', text)
    depth, i = 1, m.end()
    while depth:
        depth += {'{': 1, '}': -1}.get(text[i], 0)
        i += 1
    return text[m.end():i - 1]


def walk(edram_c):
    """name -> the ring words libxenon's draw function puts, walked from its text."""
    text = strip_comments(edram_c)
    reloc = {}
    for k, expr in re.findall(r'reloc\[(\d)\]\s*=\s*([^;]+);', body_of_init(text)):
        assert re.fullmatch(r'[\sbase()+|<x0-9a-fA-F]*', expr), expr
        reloc[int(k)] = eval(expr, {'__builtins__': {}}, {'base': BASE}) & 0xFFFFFFFF
    draws = {}
    for name in ('edram_4c', 'edram_974', 'edram_9e4', 'edram_72c'):
        words = []
        for stmt in [s.strip() for s in body(text, name).split(';') if s.strip()]:
            m = re.fullmatch(r'rput32\((0x[0-9a-fA-F]+|reloc\[(\d)\])\)', stmt)
            if not m:
                raise ValueError(f'{name}: statement not understood: {stmt}')
            words.append(reloc[int(m.group(2))] if m.group(2) else int(m.group(1), 16))
        draws[name] = words
    return draws, reloc


def body_of_init(text):
    m = re.search(r'\bvoid\s+edram_init\s*\(', text)
    return text[m.start():]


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
    errors += [f'writes {FORBIDDEN_REGS[r]} (0x{r:04x})' for r in sorted(regs) if r in FORBIDDEN_REGS]
    return errors, opcodes, regs


def segments(trace):
    """The port's ring words, split at each submit."""
    segs, cur = [], []
    for line in trace:
        if line.startswith('P '):
            cur.append(int(line[2:], 16))
        elif line == 'S':
            segs.append(cur)
            cur = []
    return segs


def floats(edram_c):
    """reg_00 ... reg_d0 from edram_init's text: offset in the buffer -> the float values."""
    text = strip_comments(body_of_init(edram_c))
    tables = dict(re.findall(r'float\s+(reg_\w+)\[\]\s*=\s*\{([^}]*)\}', text))
    out = {}
    for name, offset in re.findall(r'memcpy\(ptr \+ 0x2000 \+ (0x[0-9a-f]+), (reg_\w+), sizeof', text):
        out[0x2000 + int(name, 16)] = [float(v) for v in tables[offset].replace('\n', ' ').split(',') if v.strip()]
    return out


def prng():
    seed, words = 0x425a, []
    for _ in range(0x400):
        vals = []
        for _ in range(2):
            seed = (seed * 0x41c64e6d + 12345) & 0xFFFFFFFF
            s = seed - (1 << 32) if seed & 0x80000000 else seed
            vals.append((s >> 16) & 0x7fff)
        words.append(((vals[1] << 16) + vals[0]) & 0xFFFFFFFF)
    return words


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    edram_c = open(sys.argv[1]).read()
    port_c = open(sys.argv[2] if len(sys.argv) == 3 else PORT).read()
    failures = 0

    def fail(msg):
        nonlocal failures
        failures += 1
        print('FAIL:', msg)

    # 1. Text.
    begin = port_c.index('\n', port_c.index('// libxenon-edram begin')) + 1
    region = port_c[begin:port_c.index('// libxenon-edram end')]
    source = ''.join(edram_c.splitlines(keepends=True)[17:])
    if region not in (source, source + '\n'):
        fail('the region between the markers is not edram.c from line 18 to the end')
    else:
        print(f'text: XenosEdram.c carries edram.c lines 18 to {edram_c.count(chr(10))} unchanged ({len(source)} bytes)')

    # 2. Walk.
    draws, reloc = walk(edram_c)
    for name, words in draws.items():
        errors, opcodes, regs = packets(words)
        for e in errors:
            fail(f'{name}: {e}')
        print(f'walk {name}: {len(words)} words, type 3 opcodes {" ".join(f"0x{o:02x}" for o in sorted(opcodes))}, '
              f'{len(regs)} registers')

    with tempfile.TemporaryDirectory() as work:
        open(os.path.join(work, 'mock.h'), 'w').write(MOCK_H)
        open(os.path.join(work, 'mock.c'), 'w').write(MOCK_C)
        for path, text in REF_STUBS.items():
            os.makedirs(os.path.dirname(os.path.join(work, path)), exist_ok=True)
            open(os.path.join(work, path), 'w').write(text)
        open(os.path.join(work, 'ref_main.c'), 'w').write(REF_MAIN)
        open(os.path.join(work, 'region.inc'), 'w').write(region)
        open(os.path.join(work, 'XenosEdramShim.h'), 'w').write(open(SHIM).read())
        open(os.path.join(work, 'port.c'), 'w').write(PORT_HEAD)
        open(os.path.join(work, 'port_main.c'), 'w').write(PORT_MAIN)

        def ref_exe(text, name='libxenon'):
            open(os.path.join(work, 'edram.c'), 'w').write(text)
            return build(work, name, [os.path.join(work, f) for f in ('edram.c', 'ref_main.c', 'mock.c')])

        ref = ref_exe(edram_c)
        port = build(work, 'port', [os.path.join(work, f) for f in ('port.c', 'port_main.c', 'mock.c')])
        mx = 0

        # 3. The two programs, three trainings.
        expect = {'good': [['edram_4c', 'edram_974', 'edram_9e4']],
                  'fixable': [['edram_4c', 'edram_974', 'edram_9e4'], ['edram_72c'], ['edram_974', 'edram_9e4']]}
        for mode in ('good', 'fixable', 'bad'):
            a, b = run(ref, mode, work), run(port, mode, work)
            na, nb = normal(a), [l for l in normal(b) if l != 'END trained']   # libxenon prints no end line
            same = na == nb
            if not same:
                k = next((i for i, (x, y) in enumerate(zip(na, nb)) if x != y), min(len(na), len(nb)))
                fail(f'{mode}: the traces differ from line {k}: libxenon {na[k:k + 1]}, port {nb[k:k + 1]}')
            if mode == 'bad' and [l for l in b if l.startswith('END')] != ['END damnit, EDRAM init failed, again and again.']:
                fail('bad: the port does not end in edram.c\'s Xe_Fatal')
            nb = normal(b)
            segs = segments(b)
            mx = max([mx] + [len(s) for s in segs])
            kinds = {k: sum(1 for l in b if l.startswith(k)) for k in ('R ', 'W ', 'P ', 'S', 'D ')}
            print(f'{mode}: traces {"identical" if same else "DIFFERENT"} ({len(b)} lines: {kinds["R "]} reads, '
                  f'{kinds["W "]} writes, {kinds["P "]} ring words, {kinds["S"]} submits, {kinds["D "]} delays); '
                  f'end: {nb[-2]}')
            if mode in expect:
                if nb[-2] != 'END trained':
                    fail(f'{mode}: the port did not train ({nb[-2]})')
                want = [sum((draws[n] for n in names), []) for names in expect[mode]]
                got = [s[:-4] for s in segs]
                if got != want or any(s[-4] != 0x578 or s[-2:] != [0x5c8, 0x20000] for s in segs):
                    fail(f'{mode}: the port\'s ring words are not the walked draws plus libxenon\'s sync')
                else:
                    print(f'{mode}: ring words = walked {" | ".join("+".join(n) for n in expect[mode])}, each + sync')
                buf = [int(w, 16) for w in nb[-1].split()[1:]]
                if buf[:0x400] != prng():
                    fail(f'{mode}: the buffer\'s first 4 KiB are not edram.c\'s PRNG words')
                for off, vals in floats(edram_c).items():
                    raw = struct.pack(f'<{len(vals)}f', *vals)   # this PC is little-endian, as the trace prints
                    if bytes(struct.pack(f'<{len(raw) // 4}I', *buf[off // 4:off // 4 + len(raw) // 4])) != raw:
                        fail(f'{mode}: the float table at 0x{off:x} differs')
                print(f'{mode}: buffer: PRNG words and {len(floats(edram_c))} float tables as the source says')
        print(f'most ring words between two submits: {mx} (limit {RING_LIMIT})')
        if mx > RING_LIMIT:
            fail('a batch exceeds the ring')

        # 4. Bounded failures.
        for mode, want in (('stuck', 'END a busy wait did not end'),
                           ('nosync', 'END the GPU did not finish a training draw within 500 ms'),
                           ('p2fail', 'END abort (edram_p2 failed)')):
            b = run(port, mode, work)
            ends = [l for l in b if l.startswith('END')]
            if ends != [want]:
                fail(f'{mode}: ends {ends}, want [{want}]')
            else:
                print(f'{mode}: ended once, "{want[4:]}", after {len(b)} trace lines')

        # 5. Planted faults.
        t = strip_comments(edram_c)
        plants = [('draw word', 'rput32(0x00002318);', 'rput32(0x00002319);'),
                  ('dropped draw word', 'rput32(0xc0003601);\n\t\trput32(0x00040086);', 'rput32(0xc0003601);'),
                  ('loop bound', 'for (i = 0; i < 50; ++i) /* outer */', 'for (i = 0; i < 49; ++i) /* outer */'),
                  ('register value', 'xenos_write32(0x3cb4, 0xbbbbbb);', 'xenos_write32(0x3cb4, 0xbbbbba);')]
        good_port = normal(run(port, 'good', work))
        for name, old, new in plants:
            if edram_c.count(old) < 1:
                fail(f'planted fault "{name}": text not found')
                continue
            bad = ref_exe(edram_c.replace(old, new, 1), 'planted')
            if normal(run(bad, 'good', work)) == good_port:
                fail(f'planted fault "{name}" not found')
            else:
                print(f'planted fault "{name}": found')
    print(f'{"FAIL" if failures else "PASS"}: {failures} failures')
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main())
