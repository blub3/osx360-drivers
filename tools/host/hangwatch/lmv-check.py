#!/usr/bin/env python3
"""lmv-check.py VALUE LMV_FILE STATE_FILE: the lock marks' words on the Xbox against a parts value's (d23, d24).

LMV_FILE: the host test's LMV lines ("LMV value place address word", four per place: the take's li, tlbsync, the
sync stub's store before tlbsync, the one before ptesync). STATE_FILE: XenonHangWatchLockMarksState as read
("value V (boot B, sets N, last: WHY): 3 9d974=482c2a0c 9d98c=... ; 4 ..."). PASS only if the value is VALUE, the
last set's result is "set" (or "none" with the boot's value VALUE), and all 16 words are the value's, in order.
d24: if LMV_FILE has LMW lines ("LMW value place address word": per place the four, then the wait loop's first
word (A) and the word after the take (B); then the group lock's word, place 0), all 25 words are checked.
"""
import re
import sys

value = int(sys.argv[1])
lines = [l.split() for l in open(sys.argv[2])]
tag, count = ('LMW', 25) if any(t and t[0] == 'LMW' for t in lines) else ('LMV', 16)
want = [(int(t[3], 16), int(t[4], 16)) for t in lines if len(t) == 5 and t[0] == tag and int(t[1]) == value]
state = open(sys.argv[3]).read().strip()
m = re.match(r'value (\d+) \(boot (\d+), sets (\d+), last: ([^)]*)\):(.*)$', state)
bad = []
if len(want) != count:
    bad.append('%d expected words for value %d (want %d)' % (len(want), value, count))
if not m:
    bad.append('the state does not parse: %r' % state[:120])
    got = []
else:
    v, boot, sets, last, rest = int(m.group(1)), int(m.group(2)), int(m.group(3)), m.group(4), m.group(5)
    got = [(int(a, 16), int(w, 16)) for a, w in re.findall(r'([0-9a-f]+)=([0-9a-f]{8})', rest)]
    if v != value:
        bad.append('value %d' % v)
    if not (last == 'set' or (last == 'none' and boot == value)):
        bad.append('last set: %s' % last)
    if got != want:
        diff = [('%x=%08x' % g, '%08x' % w[1]) for g, w in zip(got, want) if g != w]
        bad.append('words differ: %s%s' % (diff[:4], '' if len(got) == len(want) else ' (%d words)' % len(got)))
print('%s value %d: %d words%s' % ('FAIL' if bad else 'PASS', value, len(got),
      ('; bad: ' + '; '.join(bad)) if bad else ' as the value\'s (' + ' '.join('%x=%08x' % g for g in got[:4]) + ' ...)'))
sys.exit(1 if bad else 0)
