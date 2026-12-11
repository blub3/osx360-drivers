# g3-cut-drawing.py LOG STEPS OUT_LOG OUT_STEPS: the b16 GLD check (2026-12-07). Writes a display log as GLD b16 would have
# written it (no "display: drawing" line with the reason "ok") and moves the scene byte positions to match, so g3-log.py can
# judge an old log both ways. Run with python3 -I.
# Drop the "display: drawing" lines b16 no longer writes (reason "ok"), and move the byte positions in scene-steps.log to match.
import re, sys
src_log, src_steps, dst_log, dst_steps = sys.argv[1:5]
data = open(src_log, 'rb').read()
drop = re.compile(rb'^display: drawing slot .*: ok(, stretched)?$')
out, mapping, old, new = [], [], 0, 0   # mapping: (old offset at line start, new offset)
for line in data.splitlines(keepends=True):
    mapping.append((old, new))
    if not drop.match(line.rstrip(b'\n')):
        out.append(line); new += len(line)
    old += len(line)
mapping.append((old, new))
open(dst_log, 'wb').write(b''.join(out))
def moved(pos):
    best = 0
    for o, n in mapping:
        if o <= pos: best = n + (pos - o if o == pos else 0)
        else: break
    return best
steps = open(src_steps).read()
steps = re.sub(r'(display log after step -?\d+: )(\d+)( bytes)', lambda m: m.group(1) + str(moved(int(m.group(2)))) + m.group(3), steps)
open(dst_steps, 'w').write(steps)
