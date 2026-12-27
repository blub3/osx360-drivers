#!/usr/bin/env python3
"""Compares an avtest output with the reference, line by line.

    avcompare.py [--subset] [--table] REFERENCE CANDIDATE

Every result line of the reference is looked up in the candidate by its key
(the text before " > " or " ~ "). The kinds of difference:

    wrong result   the candidate's result differs
    traps          the candidate's result is a TRAP
    missing        the candidate has no such line (not reported with --subset)
    extra          the candidate has a line the reference does not have
    header         the format, the stubs or the inputs differ: the two files
                   do not come from the same program, or the program's tables
                   were changed in memory

A line with " ~ " is the result of an estimate instruction. The manual allows
its value to differ between processors. If the candidate differs from the
reference there, but by no more than twice the manual's error bound, the line
is counted as "estimate differs" and is not a difference.

--table prints one line per instruction: works, estimate differs, wrong
result, traps, or not run.

Exit status: 0 no difference, 1 differences, 2 a file cannot be used.
"""
import struct
import sys

# The manual's error bounds of the estimate instructions (pages 6-122, 6-131,
# 6-67, 6-69): relative for vrefp, vrsqrtefp and vexptefp, absolute for
# vlogefp. Two estimates that both keep the bound differ by at most twice it.
BOUND = {
    'vrefp': ('rel', 2.0 / 4096), 'vrsqrtefp': ('rel', 2.0 / 4096),
    'vexptefp': ('rel', 2.0 / 16), 'vlogefp': ('abs', 2.0 / 32),
}


class Run:
    def __init__(self, path):
        self.path = path
        self.header = {}        # 'format', 'stubs', 'inputs' -> rest of line
        self.inputs = {}        # 'v000' -> hex
        self.records = {}       # key -> (separator, value, line number)
        self.order = []
        self.end = None
        self.count = 0          # non-comment lines
        with open(path, encoding='ascii', errors='replace') as f:
            for no, line in enumerate(f, 1):
                line = line.rstrip('\n')
                if not line or line.startswith('#'):
                    continue
                self.count += 1
                for sep in (' > ', ' ~ '):
                    if sep in line:
                        key, value = line.split(sep, 1)
                        if key in self.records:
                            sys.exit('%s:%d: the key appears twice: %s' % (path, no, key))
                        self.records[key] = (sep.strip(), value, no)
                        self.order.append(key)
                        break
                else:
                    word, _, rest = line.partition(' ')
                    if word == 'in':
                        name, _, value = rest.partition(' ')
                        self.inputs[name] = value
                    elif word == 'end':
                        self.end = rest
                    elif word in ('format', 'stubs', 'inputs'):
                        self.header[word] = rest
                    else:
                        sys.exit('%s:%d: not understood: %s' % (path, no, line))

    def complete(self):
        """None if the end line is there and counts the file's lines."""
        if self.end is None:
            return 'has no end line: the run did not finish'
        fields = dict(f.split('=') for f in self.end.split())
        if int(fields.get('lines', -1)) != self.count:
            return 'is not complete: its end line counts %s lines, the file has %d' % (fields.get('lines'), self.count)
        return None


def floats(value):
    """The four single-precision elements of the d= field, as (bits, value)."""
    for field in value.split():
        if field.startswith('d='):
            raw = bytes.fromhex(field[2:])
            return [(struct.unpack('>I', raw[i:i + 4])[0], struct.unpack('>f', raw[i:i + 4])[0])
                    for i in range(0, 16, 4)]
    return None


def estimate_within_bound(mnemonic, ref_value, cand_value):
    if mnemonic not in BOUND:
        return False
    rf, cf = floats(ref_value), floats(cand_value)
    if rf is None or cf is None:
        return False
    # Everything but d= must be equal.
    if [f for f in ref_value.split() if not f.startswith('d=')] != \
       [f for f in cand_value.split() if not f.startswith('d=')]:
        return False
    kind, bound = BOUND[mnemonic]
    for (rb, r), (cb, c) in zip(rf, cf):
        if rb == cb:
            continue
        exp_r, exp_c = (rb >> 23) & 0xFF, (cb >> 23) & 0xFF
        if exp_r in (0, 255) or exp_c in (0, 255):
            return False        # zero, denormal, infinity or NaN: must be equal
        if kind == 'rel' and abs(r - c) > bound * abs(r):
            return False
        if kind == 'abs' and abs(r - c) > bound:
            return False
    return True


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    opts = [a for a in sys.argv[1:] if a.startswith('--')]
    if len(args) != 2 or any(o not in ('--subset', '--table') for o in opts):
        sys.stderr.write(__doc__)
        return 2
    ref, cand = Run(args[0]), Run(args[1])
    subset, table = '--subset' in opts, '--table' in opts
    diffs = []          # (kind, key)
    notes = []
    per = {}            # mnemonic -> counts

    def count(key, what):
        m = key.split()[0]
        per.setdefault(m, {'lines': 0, 'same': 0, 'estimate': 0, 'wrong result': 0,
                           'traps': 0, 'missing': 0, 'extra': 0})
        per[m][what] += 1
        if what != 'extra':
            per[m]['lines'] += 1

    def show(kind, key, r, c):
        diffs.append((kind, key))
        print('DIFFERENCE (%s): %s' % (kind, key))
        if r is not None:
            print('    reference line %d: %s' % (r[2], r[1]))
        if c is not None:
            print('    candidate line %d: %s' % (c[2], c[1]))
        ins = [f for f in key.split() if len(f) > 2 and f[1] == '=' and f[2:] in ref.inputs]
        if ins:
            print('    inputs: ' + '  '.join('%s=%s' % (f[0], ref.inputs[f[2:]]) for f in ins))

    problem = ref.complete()
    if problem:
        sys.stderr.write('%s: %s\n' % (ref.path, problem))
        return 2
    for word in ('format', 'stubs', 'inputs'):
        if ref.header.get(word) != cand.header.get(word):
            diffs.append(('header', word))
            print('DIFFERENCE (header): %s' % word)
            print('    reference: %s' % ref.header.get(word))
            print('    candidate: %s' % cand.header.get(word))
    if ref.inputs != cand.inputs:
        bad = sorted(k for k in set(ref.inputs) | set(cand.inputs) if ref.inputs.get(k) != cand.inputs.get(k))
        diffs.append(('header', 'in'))
        print('DIFFERENCE (header): %d input vectors differ, the first is %s' % (len(bad), bad[0]))
    problem = cand.complete()
    if problem:
        notes.append('the candidate %s' % problem)

    for key in ref.order:
        r = ref.records[key]
        c = cand.records.get(key)
        if c is None:
            count(key, 'missing')
            if not subset:
                show('missing', key, r, None)
        elif c[1] == r[1] and c[0] == r[0]:
            count(key, 'same')
        elif c[1].startswith('TRAP'):
            count(key, 'traps')
            show('traps', key, r, c)
        elif r[0] == '~' and c[0] == '~' and estimate_within_bound(key.split()[0], r[1], c[1]):
            count(key, 'estimate')
        else:
            count(key, 'wrong result')
            show('wrong result', key, r, c)
    for key in cand.order:
        if key not in ref.records:
            count(key, 'extra')
            show('extra', key, None, cand.records[key])

    if table:
        print('%-12s %6s %6s %9s %6s %6s %8s  %s' % (
            'instruction', 'lines', 'same', 'estimate', 'wrong', 'traps', 'missing', 'verdict'))
        for m in per:
            p = per[m]
            if p['traps'] and p['traps'] + p['missing'] == p['lines']:
                verdict = 'traps'
            elif p['wrong result'] or p['traps'] or p['extra']:
                verdict = 'wrong result' if not p['traps'] else 'wrong result and traps'
            elif p['missing'] == p['lines']:
                verdict = 'not run'
            elif p['missing']:
                verdict = 'incomplete'
            elif p['estimate']:
                verdict = 'estimate differs'
            else:
                verdict = 'works'
            print('%-12s %6d %6d %9d %6d %6d %8d  %s' % (
                m, p['lines'], p['same'], p['estimate'], p['wrong result'], p['traps'], p['missing'], verdict))

    kinds = {}
    for kind, _ in diffs:
        kinds[kind] = kinds.get(kind, 0) + 1
    same = sum(p['same'] for p in per.values())
    est = sum(p['estimate'] for p in per.values())
    names = set(k.split()[0] for kind, k in diffs if kind != 'header')
    print('%d result lines in the reference, %d equal in the candidate, %d estimate lines differ within the bound'
          % (len(ref.order), same, est))
    if diffs:
        print('%d differences: %s' % (len(diffs), ', '.join('%d %s' % (n, k) for k, n in sorted(kinds.items()))))
        if names:
            print('instructions with differences (%d): %s' % (len(names), ' '.join(sorted(names))))
    else:
        print('0 differences')
    for note in notes:
        print('NOTE: ' + note)
    return 1 if diffs or notes else 0


if __name__ == '__main__':
    sys.exit(main())
