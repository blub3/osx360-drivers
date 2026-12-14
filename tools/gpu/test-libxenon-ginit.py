#!/usr/bin/env python3
"""Host test of part 1 of decision 5 (XenosGPUXeGInit): XenosGPU's copy of libxenon's Xe_pGInit stream.

Usage: python3 -I test-libxenon-ginit.py LIBXENON_XE_C [XENOSGPU_RING_CPP]

1. Walks libxenon's own source (drivers/xenos/xe.c, read as text, never compiled or run): the functions
   Xe_pGInit and every Xe_pGInit*/Xe_pSetSurfaceClip it calls, with their loops and arguments, and records
   each rput32 word in order. Only the statements those functions use are understood; anything else stops
   the test.
2. Compiles the part of XenosGPU_Ring.cpp between "libxenon-ginit begin" and "libxenon-ginit end" with the
   host's C++ compiler and prints libxenonGInitStream's words (also with a too-small buffer: the count must
   stay the same and nothing may be written past the limit).
3. Compares the two word for word, and walks the stream as PM4 packets: type 0 and type 3 lengths must end
   exactly at the end; type 3 opcodes only ME_INIT, INVALIDATE_STATE, IM_LOAD_IMMEDIATE, REG_RMW,
   DRAW_INDX_2 (no memory write, no interrupt packet); no register write to RBBM_SOFT_RESET or to an
   interrupt mask of the a2xx headers.
4. Planted faults: one changed word, one dropped word and one changed loop bound in a copy of xe.c must
   each make the comparison fail.
A host result, not proof for the hardware. Exit 0 and "PASS" on success.
"""
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
RING = os.path.join(HERE, '..', '..', 'XenosGPU', 'src', 'XenosGPU_Ring.cpp')

# a2xx register indices (dwords) that must never be written by the stream.
FORBIDDEN_REGS = {0x003C: 'RBBM_SOFT_RESET', 0x03B4: 'RBBM_INT_CNTL', 0x01F2: 'CP_INT_CNTL',
                  0x0D34: 'SQ_INT_CNTL', 0x0A42: 'MH_INTERRUPT_MASK'}
ALLOWED_OPCODES = {0x48: 'ME_INIT', 0x3B: 'INVALIDATE_STATE', 0x2B: 'IM_LOAD_IMMEDIATE', 0x21: 'REG_RMW',
                   0x36: 'DRAW_INDX_2'}


def functions(text):
    """name -> (parameter names, body text) for every 'void Name(struct XenosDevice *xe...)' definition."""
    text = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
    text = re.sub(r'//[^\n]*', ' ', text)
    found = {}
    for m in re.finditer(r'\bvoid\s+(\w+)\s*\(\s*struct\s+XenosDevice\s*\*\s*xe\s*((?:,[^)]*)?)\)\s*\{', text):
        params = [p.split()[-1].lstrip('*') for p in m.group(2).split(',')[1:]]
        depth, i = 1, m.end()
        while depth:
            depth += {'{': 1, '}': -1}.get(text[i], 0)
            i += 1
        found[m.group(1)] = (params, text[m.end():i - 1])
    return found


def tokens(body):
    return re.findall(r'0x[0-9a-fA-F]+|\d+|\w+|<<|>>|<=|>=|==|\+\+|--|[-+*/|&^()<>{};,=!]', body)


class Walker:
    def __init__(self, funcs):
        self.funcs = funcs
        self.words = []

    def value(self, expr, env):
        text = ' '.join(expr)
        if not re.fullmatch(r'[\w\s|&^()<>+\-*,]*', text):
            raise ValueError('expression not understood: ' + text)
        return eval(text, {'__builtins__': {}, 'xy32': lambda x, y: x | (y << 16)}, dict(env)) & 0xFFFFFFFF

    def call(self, name, args):
        params, body = self.funcs[name]
        assert len(params) == len(args), name
        self.block(tokens(body), dict(zip(params, args)))

    def split_args(self, toks):
        args, depth, cur = [], 0, []
        for t in toks:
            if t == ',' and depth == 0:
                args.append(cur)
                cur = []
                continue
            depth += {'(': 1, ')': -1}.get(t, 0)
            cur.append(t)
        args.append(cur)
        return args

    def paren(self, toks, i):
        """toks[i] == '(' -> index after the matching ')'."""
        depth = 0
        for j in range(i, len(toks)):
            depth += {'(': 1, ')': -1}.get(toks[j], 0)
            if depth == 0:
                return j + 1
        raise ValueError('unbalanced')

    def block(self, toks, env):
        i = 0
        while i < len(toks):
            i = self.statement(toks, i, env)

    def statement(self, toks, i, env):
        t = toks[i]
        if t == '{':
            depth, j = 0, i
            while True:
                depth += {'{': 1, '}': -1}.get(toks[j], 0)
                j += 1
                if depth == 0:
                    break
            self.block(toks[i + 1:j - 1], env)
            return j
        if t == ';':
            return i + 1
        if t == 'int':                                  # int i;
            assert toks[i + 2] == ';', toks[i:i + 3]
            env[toks[i + 1]] = 0
            return i + 3
        if t == 'for':
            end = self.paren(toks, i + 1)
            head = toks[i + 2:end - 1]
            s1 = head.index(';')
            s2 = head.index(';', s1 + 1)
            init, cond, step = head[:s1], head[s1 + 1:s2], head[s2 + 1:]
            assert len(init) >= 3 and init[1] == '=', init
            var = init[0]
            assert step in (['++', var], [var, '++']), step
            env[var] = self.value(init[2:], env)
            if toks[end] == '{':
                depth, j = 0, end
                while True:
                    depth += {'{': 1, '}': -1}.get(toks[j], 0)
                    j += 1
                    if depth == 0:
                        break
            else:
                j = toks.index(';', end) + 1
            body = toks[end:j]
            ctext = ' '.join(cond)
            assert re.fullmatch(r'\w+ (<|<=) (0x[0-9a-fA-F]+|\d+)', ctext), ctext
            while eval(ctext, {'__builtins__': {}}, dict(env)):
                self.statement(body, 0, env)
                env[var] += 1
            return j
        if re.fullmatch(r'\w+', t) and toks[i + 1] == '(':
            end = self.paren(toks, i + 1)
            assert toks[end] == ';', toks[i:end + 1]
            args = self.split_args(toks[i + 2:end - 1])
            if t == 'rput32':
                assert len(args) == 1
                self.words.append(self.value(args[0], env))
            elif t in self.funcs:
                assert args[0] == ['xe'], args
                self.call(t, [self.value(a, env) for a in args[1:]])
            else:
                raise ValueError('call not understood: ' + t)
            return end + 1
        raise ValueError('statement not understood at: ' + ' '.join(toks[i:i + 6]))


def libxenon_words(xe_c_text):
    walker = Walker(functions(xe_c_text))
    walker.call('Xe_pGInit', [])
    return walker.words


def xenosgpu_words(ring_path, work):
    src = open(ring_path).read()
    begin = src.index('// libxenon-ginit begin')
    end = src.index('// libxenon-ginit end')
    with open(os.path.join(work, 'ginit.inc'), 'w') as f:
        f.write(src[begin:end])
    with open(os.path.join(work, 'test.cpp'), 'w') as f:
        f.write('''#include <cstdio>
#include <stdint.h>
typedef uint32_t UInt32;
#include "ginit.inc"
int main() {
  static UInt32 words[4096], small[64 + 8];
  UInt32 n = libxenonGInitStream(words, 4096);
  for (UInt32 i = 0; i < n; i++) printf("%08x\\n", words[i]);
  for (UInt32 i = 0; i < 72; i++) small[i] = 0xA5A5A5A5u;
  UInt32 m = libxenonGInitStream(small, 64);
  int bad = (m != n);
  for (UInt32 i = 0; i < 64; i++) bad |= (small[i] != words[i]);
  for (UInt32 i = 64; i < 72; i++) bad |= (small[i] != 0xA5A5A5A5u);
  printf("limit %s\\n", bad ? "FAIL" : "ok");
  return 0;
}
''')
    exe = os.path.join(work, 'test')
    subprocess.run(['c++', '-O1', '-Wall', '-Werror', '-Wno-unused-function', '-o', exe,
                    os.path.join(work, 'test.cpp')], check=True)
    out = subprocess.run([exe], check=True, capture_output=True, text=True).stdout.split()
    return [int(w, 16) for w in out[:-2]], out[-1]


def packets(words):
    """Walk the stream as PM4 packets; returns (errors, opcodes, registers written)."""
    errors, opcodes, regs = [], [], set()
    i = 0
    while i < len(words):
        h = words[i]
        kind = h >> 30
        count = ((h >> 16) & 0x3FFF) + 1
        if kind == 0:
            reg = h & 0x7FFF
            one = (h >> 15) & 1
            regs.update([reg] if one else range(reg, reg + count))
        elif kind == 3:
            op = (h >> 8) & 0x7F
            opcodes.append(op)
            if op not in ALLOWED_OPCODES:
                errors.append(f'type 3 opcode 0x{op:02x} at word {i}')
            if op == 0x21:                              # REG_RMW: the register is the first word
                regs.add(words[i + 1] & 0xFFFF)
        else:
            errors.append(f'packet type {kind} at word {i}')
            count = 0
        i += 1 + count
    if i != len(words):
        errors.append(f'the last packet ends at word {i}, the stream at {len(words)}')
    for reg in sorted(regs):
        if reg in FORBIDDEN_REGS:
            errors.append(f'writes {FORBIDDEN_REGS[reg]} (0x{reg:04x})')
    return errors, opcodes, regs


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    xe_c = open(sys.argv[1]).read()
    ring = sys.argv[2] if len(sys.argv) == 3 else RING
    failures = 0
    expected = libxenon_words(xe_c)
    with tempfile.TemporaryDirectory() as work:
        got, limit = xenosgpu_words(ring, work)
    print(f'libxenon Xe_pGInit: {len(expected)} words; XenosGPU libxenonGInitStream: {len(got)} words')
    if got != expected:
        failures += 1
        first = next((k for k, (a, b) in enumerate(zip(got, expected)) if a != b), min(len(got), len(expected)))
        print(f'FAIL: the streams differ from word {first}')
    else:
        print('streams identical word for word')
    if limit != 'ok':
        failures += 1
        print('FAIL: a too-small buffer changed the count or was written past its limit')
    errors, opcodes, regs = packets(got)
    for e in errors:
        print('FAIL:', e)
    failures += len(errors)
    print('type 3 packets:', ', '.join(f'{ALLOWED_OPCODES.get(o, hex(o))} x{opcodes.count(o)}'
                                      for o in sorted(set(opcodes))))
    print('registers written (byte addresses):', ' '.join(f'{r * 4:04x}' for r in sorted(regs)))
    # Planted faults: each must change libxenon's walked stream so that it no longer equals XenosGPU's.
    plants = [('changed word', 'rput32(0x0badf00d);', 'rput32(0x0badf00e);'),
              ('dropped word', 'rput32(0x00001f60);', ''),
              ('loop bound', 'i <= 0x70', 'i <= 0x6f')]
    for name, old, new in plants:
        assert xe_c.count(old) == 1, name
        if libxenon_words(xe_c.replace(old, new)) == got:
            failures += 1
            print(f'FAIL: planted fault "{name}" not found')
        else:
            print(f'planted fault "{name}": found')
    print(f'{"FAIL" if failures else "PASS"}: {failures} failures')
    return 1 if failures else 0


sys.exit(main())
