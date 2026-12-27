#!/usr/bin/env python3
"""What WindowServer's GLD for GPU alone did in one run of ws-g3.sh (GPU plan step 4.3, g3a to g3d).

  g3-log.py [--require-comparison|--g3c|--g3d SCENE_STEPS SCENE_DIR|--g3d-lazy CAP SCENE_STEPS SCENE_DIR|--g3d-cached CAP SCENE_STEPS SCENE_DIR|
             --g3d-direct CAP SCENE_STEPS SCENE_DIR|--g3d-direct-lazy CAP SCENE_STEPS SCENE_DIR] MODE GLD_LOG... DISPLAY_LOG
  g3-log.py --selftest
Facts, one line each, "<- not as MODE must leave it" where one fails; exit 0 if all hold:
  the GLD log is WindowServer's; CoreGraphics' format request answered (a format that fits, result 0) and 32 MB reported;
  the rectangle limit raised (limits-after, rectangle 0 to the 2D limit); no E line; the surface attaches (0x50): refuse:
  every one answered 0x2715, at least one; check and show: answers 0 to 4 or 0x2715; the display log: the limits taken with
  one start left before; refuse: nothing taken; check (g3b): exactly 20 accepted, the CPU picture shown for each, and zero
  wrong pixels for every GPU comparison; --g3c: exactly 20 accepted and shown, with at least one GPU presentation and
  no differences beyond tolerance in any GPU comparison; --g3d: unlimited count, 4,400-pixel cap, all accepted updates
  shown and timed, at least one GPU presentation, no differences beyond tolerance, and all tiny scene updates accepted.
  --g3d-lazy CAP (h4, the lazy CPU path): as --g3d with a CAP-pixel cap; an update the GPU shows has no CPU picture to compare
  with, so instead of a covered pixel compared it must have a GPU path time, no CPU path time and no catch-up.
  --g3d-cached CAP (h8): as --g3d-lazy, and every update the GPU shows must have been read through the cached target
  ("(cached)"); the slow-CPU latch may fire (then no update may be taken after it, its refusals are allowed, and the tiny
  scene's attaches are written down instead of required).
  --g3d-direct CAP (B-03, mode direct): as --g3d with a CAP-pixel cap; the CPU picture of every update goes to Tiger's
  framebuffer and the GPU draws into the screen surface, so there are no comparison lines; instead: the surface attached at
  least once and no attach failed, at least one update drawn by the GPU, an update the GPU refused shown from the CPU picture
  (uploaded), and the direct checks (the whole surface read back against the framebuffer): at least one, none that failed to
  read back, and in each the pixels differing by more than 2 (D-01: faded within 2) either none or inside one 64 x 64 box
  (the pointer, which only the framebuffer has before B-02).
  --g3d-direct-lazy CAP (B-03's next form, limits word "lazy"; b07 loaded): as --g3d-direct, and: lazy switched on (and not
  "no lazy CPU path"); a direct check asked while the framebuffer is stale compares the next GPU-drawn update's CPU picture
  with the surface inside its rectangles, with XenosGPU's pointer lifted out first, so no pixel may differ by more than 2 at
  all and none may fail to read (at least one direct check of either kind); every write-back at a give-up held the pointer
  (b07); the lazy direct counts (the last line, at a give-up or at the end): at least one update without a CPU picture, the
  kernel never refused "stale", no surface read and no write-back failed; the pointer holds' counts: there, 0 odd, still asked.
  A display log cut at its limit fails on its own fact, and the counts compare only what is in it.
"""
import os, re, sys
from pathlib import Path


def parse(text):
    """(pid, program, entries); an entry is (seq, us, thread, kind, name, words). The lines of xenos_gld_log.c, also the
    rectangle limit's 'L limits-before' and 'L limits-after' (which xenos-gld-log.py does not know)."""
    lines = text.split('\n')
    if not lines or not lines[0].startswith('XGLD 1 '):
        raise ValueError('no GLD log header')
    head = lines[0].split(' ', 4)
    entries = []
    for n, l in enumerate(lines[1:], 2):
        if not l: continue
        f = l.split(' ')
        if len(f) < 5 or len(f[0]) != 1:
            raise ValueError('line %d: %s' % (n, l))
        entries.append((int(f[1]), int(f[2]), int(f[3], 16), f[0], f[4], [int(w, 16) for w in f[5:]]))
    return int(head[2]), head[4], sorted(entries)

MODES = {'refuse': 0, 'check': 1, 'show': 2, 'direct': 3}
DIRECT_CHECK = r'^display: direct check: (\d+) pixels differ, (\d+) by more than 2, worst (\d+), box \((\d+), (\d+)\) (\d+) x (\d+)(?:; over 2 in \((\d+), (\d+)\) (\d+) x (\d+))?$'
POINTER_BOX = 64
BOUNDED_UPDATES = 20
BOUNDED_PIXELS = 32768
UNLIMITED_UPDATES = 2147483647
G3D_PIXELS = 4400
SHAPE = r'^display: attach .*?: ([^;]+); shape \d+: \((-?\d+), (-?\d+)\) (\d+) x (\d+),'


SLOW = 'the CPU path was too slow before'
SLOW_REGION = 'a region the CPU path was too slow for before'
REGION = r'^display: update (\d+): CPU work (\d+\.\d+) ms, over \d+ ms: its region \((-?\d+), (-?\d+)\) (\d+) x (\d+) left to WindowServer \(slow region (\d+) of (\d+)\)$'
CHECK_BANDS = r'^display: direct check bands: (\d+) of (\d+) rows each, (\d+) pixels moving \(not judged\), (\d+) bands measured again$'
STALE_CHECK = r"^display: direct check \(stale framebuffer: the update's CPU picture against the surface\): (read failed; )?(\d+) pixels differ, (\d+) by more than 2, worst (\d+)$"
STALE_ASKED = r'^display: direct check: the framebuffer is stale; the next update drawn by the GPU is checked against its CPU picture$'
# b17: a stale check dropped because a give-up wrote the framebuffer back before it (a plain check follows in its place)
STALE_DROPPED = r'^display: direct check: the stale check was dropped, the framebuffer written back at a give-up before it \((\d+) so far\); a check in its place at the next attached update$'
WRITE_BACK_TIME = r'^display: direct: write-back took ([\d.]+) ms \(surface read ([\d.]+) ms, framebuffer written ([\d.]+) ms\)$'
WRITE_BACK = r'^display: direct: framebuffer written back from the surface \((pointer held|pointer not held); pointer box \((-?\d+), (-?\d+)\) (\d+) x (\d+) left alone\)$'
LAZY_ON = r"^display: lazy \(B-03's next form, b06\): no CPU picture for GPU-drawn updates once XenosGPU agrees; pointer drawn by XenosGPU$"
LAZY_OFF = r'^display: lazy asked, but this build has no lazy CPU path: off$'
# b12: one line per paced direct update; a shown surface must get the whole update within one refresh after the wait
PACED_UPDATE = (r'^display: paced update: rows \d+ to \d+, drawn (\d+) us after the wait, staged (\d+) us before it, (\d+) batches'
                r'( \(surface not shown yet\))?$')
REFRESH_US = 16700
LAZY_COUNTS = r'^display: lazy direct(?: at a give-up)?: (\d+) updates without a CPU picture, stale refused (\d+), later (\d+); (\d+) surface reads \((\d+) failed\), (\d+) write-backs \((\d+) failed\)(?:; (\d+) asked early)?$'
HOLDS = r'^display: pointer holds \(b07\)(?: at a give-up)?: (\d+) holds, (\d+) taken, (\d+) drawn again, (\d+) at its next move, (\d+) still hidden, (\d+) odd, (\d+) raced; (\d+) refused \((\d+) busy, last 0x([0-9a-f]{8})\)(, no longer asked)?$'
LATCH = r'^display: update (\d+): CPU work (\d+\.\d+) ms, over \d+ ms: no more updates taken \(slow-CPU latch\)$'
# 2026-12-05 (after b09-6), lazy direct only: a slow region tried again after its wait; dropped if under the limit
RETRY = (r'^display: update (\d+): slow region \((-?\d+), (-?\d+)\) (\d+) x (\d+) tried again after (\d+) refusals: '
         r'CPU work (\d+\.\d+) ms, (under|over) \d+ ms: region (dropped|kept)(?: \(next try after (\d+)\))?$')


CUT = r'^display: log cut at (\d+) bytes$'
CUT_LIMITS = (2 << 20, 16 << 20)


def log_cut(display_text):
    """Where the display log was cut: (description, position) or None. From b07 the GLD writes one line at the cut; an older
    log that ends within a line's length (600 bytes) of a limit was cut without a mark (b06-4: 2,097,142 bytes)."""
    m = re.search(CUT, display_text, re.M)
    if m: return 'at %s bytes' % m.group(1), m.start()
    size = len(display_text.encode('utf-8', 'replace'))
    if any(limit - 600 < size <= limit for limit in CUT_LIMITS):
        return 'at %d bytes (no mark: a build before b07)' % size, len(display_text)
    return None


def latched_at(display_text):
    m = re.search(LATCH, display_text, re.M)
    return (int(m.group(1)), float(m.group(2)), m.start()) if m else None


def facts(mode, gld_texts, display_text, require_comparison=False, g3c=False, g3d=False, lazy_cap=None, cached=False, direct_cap=None,
          direct_lazy=False):
    cap = lazy_cap if lazy_cap is not None else direct_cap if direct_cap is not None else G3D_PIXELS
    if lazy_cap is not None or direct_cap is not None: g3d = True
    direct = direct_cap is not None
    bounded = mode == 'check' or g3c
    show = g3c or g3d
    out = []
    def fact(text, ok): out.append((text, bool(ok)))
    cut = log_cut(display_text)
    if cut:
        # the evidence after the cut is missing: one failing fact says so, and the counts below compare only what is there
        # (the GLD's own log goes on past the cut, so it may have accepted more attaches than the display log shows)
        display_text = display_text[:cut[1]]
        last = re.findall(r'^display: update (\d+): (?:software shown|GPU shown|nothing shown) ', display_text, re.M)
        fact('display log complete: no, cut %s after update %s; the counts below stop there' % (cut[0], last[-1] if last else 'none'), False)
    entries, programs = [], set()
    reached_log_limit = False
    for t in gld_texts:
        pid, program, e = parse(t)
        programs.add(program)
        entries += e
        if g3d:
            reached_log_limit |= bool(e and e[-1][0] >= int(t.split(' ', 4)[3]))
    fact('GLD log of %s' % ', '.join(sorted(p.rsplit('/', 1)[-1] for p in programs)),
         programs and all(p.endswith('/CoreGraphics.framework/Resources/WindowServer') for p in programs))
    chosen = [e[5] for e in entries if e[3] == 'H' and e[4] == 'gldChoosePixelFormat']
    fact('format request answered %d times, fitting %s, results %s' % (len(chosen), [w[1] for w in chosen], [w[2] for w in chosen]),
         chosen and all(w[1] >= 1 and w[2] == 0 for w in chosen))
    memory = [e[5][1] for e in entries if e[3] == 'H' and e[4] == 'gldGetRendererInfo']
    fact('video memory reported %s' % sorted(set(memory)), memory and set(memory) == {32 << 20})
    after = [e[5] for e in entries if e[3] == 'L' and e[4] == 'limits-after']
    fact('rectangle limit raised %d times, to %s' % (len(after), sorted(set(w[3] for w in after))), after and all(w[3] == w[1] and w[3] for w in after))
    fact('E lines %d' % sum(e[3] == 'E' for e in entries), not any(e[3] == 'E' for e in entries))
    pending, answers = {}, []
    for e in entries:
        if e[3] == 'C' and e[4] == 'gldAttachDrawable': pending[e[2]] = e[5][2]
        elif e[3] == 'R' and e[4] == 'gldAttachDrawable' and e[2] in pending: answers.append((pending.pop(e[2]), e[5][0]))
    surface = [a for t, a in answers if t == 0x50]
    if mode == 'refuse':
        ok = surface and all(a == 0x2715 for a in surface)
    else:
        ok = surface and all(a <= 4 or a == 0x2715 for a in surface)
    fact('surface attaches %d, answers %s; other attaches %s' % (len(surface), sorted(set('0x%x' % a for a in surface)),
                                                                  sorted(set('0x%x' % t for t, _ in answers if t != 0x50))), ok)
    m = re.search(r'display: limits: ok, mode (\d+), (\d+) updates, (\d+) pixels, (\d+) starts were left', display_text)
    limits_ok = m and int(m.group(1)) == MODES[mode] and m.group(4) == '1'
    if bounded:
        limits_ok = limits_ok and tuple(map(int, m.group(2, 3))) == (BOUNDED_UPDATES, BOUNDED_PIXELS)
    if g3d:
        limits_ok = limits_ok and tuple(map(int, m.group(2, 3))) == (UNLIMITED_UPDATES, cap)
        fact('GLD log stayed within its recording budget', not reached_log_limit)
    fact('limits taken: %s' % (m.group(0)[len('display: limits: '):] if m else 'no such line'), limits_ok)
    taken = len(re.findall(r'^display: attach .*: taken;', display_text, re.M))
    refused = re.findall(r'^display: refused: (.*)$', display_text, re.M)
    given = len(re.findall(r'^display: given up', display_text, re.M))
    reasons = sorted(set(refused))
    if mode == 'refuse':
        ok = taken == 0 and refused and set(refused) == {'mode'}
    elif bounded or g3d:
        expected = taken if g3d else BOUNDED_UPDATES
        accepted = sum(a <= 4 for a in surface)
        fact('GLD accepted %d surface attaches, expected %d%s' % (accepted, expected, ' or more (log cut)' if cut and g3d else ''),
             accepted == expected or (cut and g3d and accepted > expected))
        ok = taken == expected and given == 0
    else:
        ok = m is not None and taken <= int(m.group(2)) and given == 0
    fact('display: %d taken, %d refused (%s), %d given up' % (taken, len(refused), ', '.join(reasons), given), ok)
    if g3d:
        areas = [int(w) * int(h) for reason, _, _, w, h in re.findall(SHAPE, display_text, re.M) if reason == 'taken']
        fact('largest accepted shape: %d pixels (cap %d)' % (max(areas, default=0), cap),
             len(areas) == taken and all(0 < area <= cap for area in areas))
        # b07-6d: in lazy direct runs a slow region is allowed (WindowServer draws it, correctly), the latch is not
        allowed = {'too many pixels', 'no shape', 'off the screen'} | ({SLOW, SLOW_REGION} if cached else {SLOW_REGION} if direct_lazy else set())
        fact('oversize or off-screen updates use the stock path',
             set(refused) <= allowed)
        if cached or direct_lazy:
            # slow regions (B): each over 100 ms, and no update taken inside one after it was recorded; in lazy direct runs
            # (2026-12-05) except its tries: each update taken inside it is a try with its own line, until one drops it, a
            # kept try over 100 ms, the dropping one at most 100 ms
            try_updates = {int(t.group(1)) for t in re.finditer(RETRY, display_text, re.M)} if direct_lazy else set()
            for m in re.finditer(REGION, display_text, re.M):
                rx, ry, rw, rh = (int(m.group(k)) for k in (3, 4, 5, 6))
                end = len(display_text)
                tries = []
                for t in re.finditer(RETRY, display_text[m.end():], re.M):
                    if direct_lazy and tuple(int(t.group(k)) for k in (2, 3, 4, 5)) == (rx, ry, rw, rh):
                        tries.append(t)
                        if t.group(9) == 'dropped':
                            end = m.end() + t.end()
                            break
                # each update taken inside it, with its number (the next "update N:" line after its attach)
                inside = []
                for t in re.finditer(r'^display: attach .*: taken; shape \d+: \((-?\d+), (-?\d+)\) (\d+) x (\d+),',
                                     display_text[m.end():end], re.M):
                    x, y, w, h = (int(t.group(k)) for k in (1, 2, 3, 4))
                    if x >= rx and y >= ry and x + w <= rx + rw and y + h <= ry + rh:
                        n = re.search(r'^display: update (\d+):', display_text[m.end() + t.end():], re.M)
                        inside.append(int(n.group(1)) if n else -1)
                # 2026-12-06 (b11-6, overlapping Dock regions): an update inside two due regions is the try of the first only
                # (xenos_display.c, insideSlowRegion), so inside the other it is taken as another region's try. Allowed:
                # every update taken inside is a try with its own line, of this region or of another one.
                other = [n for n in inside if n in try_updates and n not in [int(t.group(1)) for t in tries]]
                untried = [n for n in inside if n not in try_updates]
                right = all((float(t.group(7)) > 100.0) == (t.group(9) == 'kept') and (t.group(8) == 'over') == (t.group(9) == 'kept')
                            for t in tries)
                dropped = [t.group(1) for t in tries if t.group(9) == 'dropped']
                fact('slow region %s after update %s: (%d, %d) %d x %d, CPU work %s ms; updates taken inside it afterwards: %d%s%s%s'
                     % (m.group(7), m.group(1), rx, ry, rw, rh, m.group(2), len(inside),
                        ('; tried again %d times, %s' % (len(tries), 'dropped after update ' + dropped[0] if dropped else 'kept'))
                        if tries else '', '; %d as tries of another region' % len(other) if other else '',
                        '; not tries: updates %s' % untried if untried else ''),
                     float(m.group(2)) > 100.0 and not untried and len(inside) == len(tries) + len(other) and right)
            latch = latched_at(display_text)
            if latch is None:
                fact('slow-CPU latch: did not fire', True)
            elif direct_lazy:
                fact('slow-CPU latch: fired after update %d (CPU work %.1f ms); in a lazy direct run it must not' % (latch[0], latch[1]), False)
            else:
                later = re.findall(r'^display: attach .*: taken;', display_text[latch[2]:], re.M)
                fact('slow-CPU latch: fired after update %d (CPU work %.1f ms); updates taken after it: %d' % (latch[0], latch[1], len(later)),
                     latch[1] > 100.0 and not later)
        timings = [(int(n), float(ms)) for n, ms in re.findall(
            r'^display: update (\d+): CPU path (\d+\.\d+) ms$', display_text, re.M)]
        times = sorted(ms for _, ms in timings)
        p95 = times[(95 * len(times) + 99) // 100 - 1] if times else 0
        timed = taken - 1 <= len(timings) <= taken if cut else len(timings) == taken
        fact('CPU rasterizer: %d timings, p95 %.1f ms, max %.1f ms' % (len(times), p95, max(times, default=0)),
             timed and [n for n, _ in timings] == list(range(1, len(timings) + 1)))
    if bounded or g3d:
        expected = taken if g3d else BOUNDED_UPDATES
        updates = re.findall(r'^display: update (\d+): (software shown|GPU shown|nothing shown) \((.*)\)$', display_text, re.M)
        shown, checked, gpu_shown = [], [], 0
        for n, result, why in updates:
            if show and result == 'GPU shown' and why == 'ok':
                gpu_shown += 1
                shown.append(int(n))
                if not direct: checked.append(int(n))
            elif direct and result == 'software shown' and why == 'the GPU refused':
                shown.append(int(n))                # uploaded into the surface as one copy
            elif result == 'software shown':
                if why == 'check mode' and not show:
                    checked.append(int(n))
                    shown.append(int(n))
                elif why == 'ok' or why.startswith('not understood: '):
                    shown.append(int(n))
        description = 'CPU or GPU picture shown (%d GPU)' % gpu_shown if show else 'CPU picture shown'
        if cut and g3d and len(updates) == expected - 1:
            expected -= 1                           # the last update taken has no result line before the cut
        fact('%s for %d updates, expected %d' % (description, len(shown), expected),
             len(updates) == expected and shown == list(range(1, expected + 1)))
        comparisons = [tuple(map(int, row)) for row in re.findall(
            r'^display: comparison (\d+): (\d+) pixels, (\d+) wrong, (\d+) outside$', display_text, re.M)]
        fact('GPU comparisons: %d updates, %d pixels, %d wrong, %d outside' %
             (len(comparisons), sum(c[1] for c in comparisons), sum(c[2] for c in comparisons), sum(c[3] for c in comparisons)),
             [c[0] for c in comparisons] == checked and all(c[2:] == (0, 0) for c in comparisons))
        if direct:
            attached = len(re.findall(r'^display: direct: screen surface attached$', display_text, re.M))
            failed = len(re.findall(r'^display: direct: screen surface attach failed', display_text, re.M))
            given = len(re.findall(r'^display: direct: screen surface given up$', display_text, re.M))
            fact('direct: screen surface attached %d times, given up %d times, attach failures %d' % (attached, given, failed),
                 attached > 0 and failed == 0 and given <= attached)
            fact('direct: %d updates drawn by the GPU' % gpu_shown, gpu_shown > 0)
            # b12 (b11-6: the Dock seen half drawn): every paced update the shown surface gets is drawn within one refresh from the
            # wait's return to its fence. Builds before b12 write no such lines and are not judged on it.
            paced = re.findall(PACED_UPDATE, display_text, re.M)
            if paced:
                drawn = sorted(int(d) for d, staged, batches, hidden in paced if not hidden)
                staged = sorted(int(t[1]) for t in paced)
                over = [d for d in drawn if d > REFRESH_US]
                fact('paced updates (b12): %d on the shown surface, %d drawn over one refresh (%d us) after the wait, median %d us, max %d us; '
                     'staged before the wait: median %d us, max %d us' % (len(drawn), len(over), REFRESH_US, drawn[len(drawn) // 2] if drawn else 0,
                                                                         drawn[-1] if drawn else 0, staged[len(staged) // 2], staged[-1]),
                     not over)
            # (over0, over2, worst, box of all differing pixels, and from b07-4 on the box of those over 2 alone, else None)
            checks = [tuple(map(int, row[:7])) + ((tuple(map(int, row[7:])),) if row[7] else (None,))
                      for row in re.findall(DIRECT_CHECK, display_text, re.M)]
            unread = len(re.findall(r'^display: direct check: read back failed', display_text, re.M))
            missed = len(re.findall(r'^display: direct check: not possible', display_text, re.M))
            # the criterion: pixels over 2 only inside one 64 x 64 box; judged on their own box where the log has it (b07-4 on),
            # else on the box of all differing pixels (stricter: it also holds those off by 1 or 2)
            over2box = lambda c: c[7] if c[7] is not None else c[3:7]
            bad = [c for c in checks if c[1] and (over2box(c)[2] > POINTER_BOX or over2box(c)[3] > POINTER_BOX)]
            stale = [(bool(f), int(n), int(o), int(w)) for f, n, o, w in re.findall(STALE_CHECK, display_text, re.M)]
            fact('direct checks: %d read back (%d not possible while detached, %d failed); pixels differing: %s; by more than 2: %s; worst %d'
                 % (len(checks), missed, unread, [c[0] for c in checks], [c[1] for c in checks], max((c[2] for c in checks), default=0)),
                 (checks or (direct_lazy and stale)) and not unread)
            if direct_lazy:
                asked = len(re.findall(STALE_ASKED, display_text, re.M))
                dropped = len(re.findall(STALE_DROPPED, display_text, re.M))
                fact('lazy direct switched on: %s' % ('yes' if re.search(LAZY_ON, display_text, re.M) else 'no') +
                     (', but "no lazy CPU path"' if re.search(LAZY_OFF, display_text, re.M) else ''),
                     re.search(LAZY_ON, display_text, re.M) and not re.search(LAZY_OFF, display_text, re.M))
                fact('stale checks (CPU picture against the surface, pointer lifted): %d asked, %d done, %d dropped at a give-up (b17), %d failed '
                     'to read; pixels differing: %s; by more than 2: %s; worst %d' % (asked, len(stale), dropped, sum(c[0] for c in stale),
                                                       [c[1] for c in stale], [c[2] for c in stale], max((c[3] for c in stale), default=0)),
                     not any(c[0] or c[2] for c in stale) and (asked == 0 or stale or dropped))
                backs = re.findall(WRITE_BACK, display_text, re.M)
                fact('write-backs at a give-up: %d, the pointer held in %d' % (len(backs), sum(b[0] == 'pointer held' for b in backs)),
                     all(b[0] == 'pointer held' for b in backs))
                times = sorted(float(t[0]) for t in re.findall(WRITE_BACK_TIME, display_text, re.M))
                if times:                  # written down, not judged (b07-6b: to measure the write-back's cost)
                    fact('write-back times: %d, median %.1f ms, max %.1f ms' % (len(times), times[len(times) // 2], times[-1]), True)
                counts = re.findall(LAZY_COUNTS, display_text, re.M)
                last = tuple(int(v) if v else 0 for v in counts[-1]) if counts else None   # b10: '; N asked early' (0 before)
                fact('lazy direct counts: %s' % ('%d updates without a CPU picture, stale refused %d, later %d; %d surface reads (%d failed), '
                                                 '%d write-backs (%d failed); %d asked early' % last if last else 'no such line'),
                     last and last[0] > 0 and last[1] == 0 and last[4] == 0 and last[6] == 0)
                holds = re.findall(HOLDS, display_text, re.M)
                h = holds[-1] if holds else None
                fact('pointer holds (b07): %s' % ('%s holds, %s taken, %s drawn again, %s at its next move, %s still hidden, %s odd, %s raced; '
                                                  '%s refused (%s busy, last 0x%s)%s' % h if h else 'no such line'),
                     h and h[5] == '0' and not h[10])
            fact('direct checks: differences over 2 only inside a %d x %d box (the pointer): %s' % (POINTER_BOX, POINTER_BOX,
                 ', '.join(('(%d, %d) %d x %d' % over2box(c)) + ('' if c[7] is not None else ' (all differing pixels: no over-2 box in this log)')
                           for c in checks if c[1]) or 'none'), not bad)
            # b07-4b on: each check in bands from one moment; pixels moving during it are not judged, so a check that judged
            # less than half the screen proves too little
            bands = [tuple(map(int, row)) for row in re.findall(CHECK_BANDS, display_text, re.M)]
            if bands:
                fact('direct check bands: pixels moving (not judged) %s, bands measured again %s' % ([b[2] for b in bands], [b[3] for b in bands]),
                     len(bands) == len(checks) and all(b[2] < 1920 * 1080 // 2 for b in bands))
            fact('no comparison lines in direct mode', not comparisons)
        elif lazy_cap is not None:
            gpu_times = {int(k): (float(ms), int(px), bool(up), bool(c)) for k, ms, px, c, up in re.findall(
                r'^display: update (\d+): GPU path (\d+\.\d+) ms for (\d+) pixels( \(cached\))?(, CPU caught up)?$', display_text, re.M)}
            cpu_times = {int(k): float(ms) for k, ms in re.findall(r'^display: update (\d+): CPU path (\d+\.\d+) ms$', display_text, re.M)}
            gpu_updates = [int(n) for n, result, why in updates if result == 'GPU shown' and why == 'ok']
            lazy_ok = all(k in gpu_times and not gpu_times[k][2] and cpu_times.get(k, -1) == 0.0 for k in gpu_updates)
            if cached:
                fact('every update the GPU showed was read through the cached target (%d of %d)'
                     % (sum(1 for k in gpu_updates if k in gpu_times and gpu_times[k][3]), len(gpu_updates)),
                     gpu_updates and all(k in gpu_times and gpu_times[k][3] for k in gpu_updates))
            ms = sorted(gpu_times[k][0] for k in gpu_updates if k in gpu_times)
            p95 = ms[(95 * len(ms) + 99) // 100 - 1] if ms else 0
            fact('lazy CPU path: %d updates shown by the GPU, each with a GPU time and no CPU work (GPU path p95 %.1f ms, max %.1f ms)'
                 % (len(gpu_updates), p95, max(ms, default=0)), gpu_updates and lazy_ok)
            fact('no comparison pixels in lazy show mode (there is no CPU picture)', all(c[1] == 0 for c in comparisons))
        elif require_comparison or show:
            fact('at least one covered pixel %s' % ('shown from the GPU' if show else 'compared on the GPU'),
                 any(c[1] > 0 for c in comparisons))
    return out


def scene_facts(display, steps, content, cut_byte=None):
    """Each step must have an accepted attach, and no refusal affecting its old or new window. cut_byte: where the display
    log was cut (log_cut), if it was: steps that end after it cannot be judged."""
    marks = [(int(step), int(at)) for step, at in re.findall(r'^display log after step (-?\d+): (\d+) bytes$', steps, re.M)]
    if [step for step, _ in marks] != list(range(-1, 5)):
        return [('five tiny scene steps marked in the display log', False)]
    offsets = [at for _, at in marks]
    if cut_byte is not None and offsets[-1] >= cut_byte:
        step = next(step for step, at in marks if at >= cut_byte)
        return [('tiny scene not judged: the display log was cut at %d bytes, %s' % (cut_byte, 'before the scene began' if step < 0
                 else 'before its step %d ended' % step), False)]
    if offsets != sorted(offsets) or not 0 < offsets[0] < offsets[-1] <= len(display):
        return [('tiny scene byte positions are within the display log', False)]
    out = []
    for step, (start, end) in enumerate(zip(offsets, offsets[1:])):
        windows = content[max(0, step - 1):step + 1]
        relevant = []
        for reason, x, y, w, h in re.findall(SHAPE, display[start:end].decode('ascii'), re.M):
            x, y, w, h = map(int, (x, y, w, h))
            if any(x < sx + sw and sx < x + w and y < sy + sh and sy < y + h for sx, sy, sw, sh in windows):
                relevant.append(reason)
        accepted = relevant.count('taken')
        out.append(('tiny scene step %d: %d accepted and %d refused' % (step, accepted, len(relevant) - accepted),
                    accepted > 0 and accepted == len(relevant)))
    return out


def main(argv):
    if argv == ['--selftest']:
        return selftest()
    require_comparison = argv[:1] == ['--require-comparison']
    g3c = argv[:1] == ['--g3c']
    g3d = argv[:1] == ['--g3d']
    lazy_cap = None
    cached = argv[:1] == ['--g3d-cached']
    direct_cap = None
    direct_lazy = argv[:1] == ['--g3d-direct-lazy']
    if direct_lazy: argv = ['--g3d-direct'] + argv[1:]
    if argv[:1] == ['--g3d-direct']:
        if len(argv) < 7 or not argv[1].isdigit():
            print(__doc__); return 2
        direct_cap = int(argv[1])
        argv = ['--g3d'] + argv[2:]
        g3d = True
    if cached:
        argv = ['--g3d-lazy'] + argv[1:]
    if argv[:1] == ['--g3d-lazy']:
        if len(argv) < 7 or not argv[1].isdigit():
            print(__doc__); return 2
        lazy_cap = int(argv[1])
        argv = ['--g3d'] + argv[2:]
        g3d = True
    if g3d:
        if len(argv) < 6:
            print(__doc__); return 2
        steps, scene_dir = map(Path, argv[1:3])
        argv = argv[3:]
    if require_comparison or g3c:
        argv = argv[1:]
    if len(argv) < 3 or argv[0] not in MODES:
        print(__doc__); return 2
    if require_comparison and argv[0] != 'check':
        print('--require-comparison needs check mode'); return 2
    if direct_cap is not None and argv[0] != 'direct':
        print('--g3d-direct needs direct mode'); return 2
    if (g3c or (g3d and direct_cap is None)) and argv[0] != 'show':
        print('g3c and g3d need show mode'); return 2
    gld = [open(p).read() for p in argv[1:-1]]
    display = open(argv[-1]).read() if os.path.exists(argv[-1]) else ''
    f = facts(argv[0], gld, display, require_comparison=require_comparison, g3c=g3c, g3d=g3d, lazy_cap=lazy_cap, cached=cached,
              direct_cap=direct_cap, direct_lazy=direct_lazy)
    if g3d:
        raw_log = Path(argv[-1]).read_bytes()
        content = []
        for i in range(4):
            with (scene_dir / ('step%d' % i)).open('rb') as frame:
                content.append(tuple(map(int, frame.readline().split()[4:])))
        cut = log_cut(display)
        scene = scene_facts(raw_log, steps.read_text(), content, len(display[:cut[1]].encode('utf-8', 'replace')) if cut else None)
        if cached and latched_at(display) is not None:
            # h8: after the latch WindowServer draws the scene itself; its attaches are written down, not required
            scene = [(text + ' (latched: written down only)', True) for text, _ in scene]
        f += scene
    for text, ok in f: print(text + ('' if ok else '   <- not as %s must leave it' % argv[0]))
    good = all(ok for _, ok in f)
    print(('as ' if good else 'NOT as ') + '%s must leave it' % argv[0])
    return 0 if good else 1


def selftest():
    ws = '/System/Library/Frameworks/ApplicationServices.framework/Frameworks/CoreGraphics.framework/Resources/WindowServer'
    n = [0]
    def line(kind, name, *words):
        n[0] += 1
        return '%s %d %d a000 %s%s' % (kind, n[0], n[0] * 10, name, ''.join(' %x' % w for w in words))
    def log(attach_answer=0x2715, fits=1, raised=True, extra=(), attachments=3):
        n[0] = 0
        lines = ['XGLD 1 77 20000 ' + ws, line('C', 'gldChoosePixelFormat', 1, 2, 3, 0, 0, 0, 0, 0, 0), line('H', 'gldChoosePixelFormat', 3, fits, 0),
                 line('H', 'gldGetRendererInfo', 0, 32 << 20), line('L', 'limits-before', 5, 0x1000, 0, 0, 0, 0)]
        if raised: lines.append(line('L', 'limits-after', 5, 0x1000, 0, 0x1000, 0, 0))
        for _ in range(attachments):
            lines += [line('C', 'gldAttachDrawable', 9, 1, 0x50, 0, 0, 0, 0, 0, 0), line('R', 'gldAttachDrawable', attach_answer)]
        lines += list(extra)
        return '\n'.join(lines) + '\n'
    refuse_display = 'display: limits: ok, mode 0, 0 updates, 0 pixels, 1 starts were left\n' + 'display: refused: mode\n' * 3
    show_display = 'display: limits: ok, mode 2, 20 updates, 32768 pixels, 1 starts were left\n' + 'display: attach (0, 0, 1), screen 0x0: taken; shape\n' * 3
    def check_display(count):
        text = 'display: limits: ok, mode 1, 20 updates, 32768 pixels, 1 starts were left\n'
        for i in range(1, count + 1):
            text += 'display: attach (0, 0, 1), screen 0x0: taken; shape\n'
            text += 'display: update %d: software shown (%s)\n' % (i, 'check mode' if i == 1 else 'not understood: texture')
            if i == 1:
                text += 'display: comparison 1: 200 pixels, 0 wrong, 0 outside\n'
        return text + 'display: refused: limit of updates\n'
    check_log = log(attach_answer=2, attachments=20)
    check = check_display(20)
    cases = [
        ('refuse as it must', 'refuse', log(), refuse_display, True),
        ('refuse, an attach answered 2', 'refuse', log(attach_answer=2), refuse_display, False),
        ('refuse, nothing fits', 'refuse', log(fits=0), refuse_display, False),
        ('refuse, limit not raised', 'refuse', log(raised=False), refuse_display, False),
        ('refuse, an E line', 'refuse', log(extra=[line('E', 'stock-not-loaded')]), refuse_display, False),
        ('refuse, one taken', 'refuse', log(), refuse_display + 'display: attach (0, 0, 1), screen 0x0: taken; shape\n', False),
        ('refuse, no limits line', 'refuse', log(), 'display: refused: mode\n', False),
        ('refuse, two starts were left', 'refuse', log(), refuse_display.replace('1 starts', '2 starts'), False),
        ('show as it must', 'show', log(attach_answer=2), show_display, True),
        ('show, given up', 'show', log(attach_answer=2), show_display + 'display: given up: slot 3\n', False),
        ('show, more taken than allowed', 'show', log(attach_answer=2), show_display.replace('20 updates', '2 updates'), False),
        ('show with refuse\'s limits', 'show', log(attach_answer=2), refuse_display, False),
        ('check, exactly 20 accepted', 'check', check_log, check, True),
        ('check, 19 display accepts', 'check', check_log, check_display(19), False),
        ('check, 21 display accepts', 'check', check_log, check_display(21), False),
        ('check, 19 GLD accepts', 'check', log(attach_answer=2, attachments=19), check, False),
        ('check, wrong configured cap', 'check', check_log, check.replace('20 updates', '21 updates'), False),
        ('check, one given up', 'check', check_log, check + 'display: given up: slot 3\n', False),
        ('check, GPU refused', 'check', check_log, check.replace('not understood: texture', 'the GPU refused'), False),
        ('check, GPU shown', 'check', check_log, check.replace('software shown (check mode)', 'GPU shown (check mode)'), False),
        ('check, missing comparison', 'check', check_log, re.sub(r'^display: comparison .*\n', '', check, flags=re.M), False),
        ('check, wrong pixel', 'check', check_log, check.replace('0 wrong', '1 wrong'), False),
        ('check, changed pixel outside a layer', 'check', check_log, check.replace('0 outside', '1 outside'), False),
        ('check, alpha rejected every pixel', 'check', check_log, check.replace('200 pixels', '0 pixels'), True),
    ]
    cpu_only = re.sub(r'^display: comparison .*\n', '', check, flags=re.M).replace('(check mode)', '(not understood: texture)')
    for name, display, want in [('compared pixels', check, True), ('CPU only', cpu_only, False),
                                ('no covered pixels', check.replace('200 pixels', '0 pixels'), False)]:
        cases.append(('check with required comparison, ' + name, 'check', check_log, display, want, True))
    g3c = check.replace('mode 1', 'mode 2').replace('software shown (check mode)', 'GPU shown (ok)')
    g3c_cases = [
        ('GPU and CPU output', check_log, g3c, True),
        ('too few GLD accepts', log(attach_answer=2, attachments=19), g3c, False),
        ('only CPU output', check_log, cpu_only.replace('mode 1', 'mode 2'), False),
        ('check mode fallback', check_log, check.replace('mode 1', 'mode 2'), False),
        ('GPU lost', check_log, g3c.replace('GPU shown (ok)', 'software shown (the GPU was lost)'), False),
        ('nothing presented', check_log, g3c.replace('GPU shown (ok)', 'nothing shown (ok)'), False),
        ('missing comparison', check_log, re.sub(r'^display: comparison .*\n', '', g3c, flags=re.M), False),
        ('comparison attached to CPU update', check_log, g3c.replace('comparison 1', 'comparison 2'), False),
        ('comparison with no coverage', check_log, g3c.replace('200 pixels', '0 pixels'), False),
        ('wrong pixel', check_log, g3c.replace('0 wrong', '1 wrong'), False),
        ('modified pixel outside the drawing', check_log, g3c.replace('0 outside', '1 outside'), False),
        ('wrong pixel cap', check_log, g3c.replace('32768 pixels', '32769 pixels'), False),
    ]
    for name, gld, display, want in g3c_cases:
        cases.append(('g3c, ' + name, 'show', gld, display, want, False, True))
    attach = 'display: attach (0, 0, 1), screen 0x0: taken; shape 1: (300, 540) 48 x 40, 1 rectangles, options 0xd\n'
    desktop = (check_display(24).replace('mode 1, 20 updates, 32768 pixels', 'mode 2, 2147483647 updates, 4400 pixels')
               .replace('software shown (check mode)', 'GPU shown (ok)').replace('display: refused: limit of updates\n', '')
               .replace('display: attach (0, 0, 1), screen 0x0: taken; shape\n', attach))
    desktop = re.sub(r'^display: update (\d+): ', r'display: update \1: CPU path 12.0 ms\ndisplay: update \1: ', desktop, flags=re.M)
    desktop_gld = log(attach_answer=2, attachments=24)
    g3d_cases = [
        ('24 accepted', desktop_gld, desktop, True),
        ('finite count', desktop_gld, desktop.replace('2147483647 updates', '24 updates'), False),
        ('accepted over the cap', desktop_gld, desktop.replace('48 x 40', '65 x 68', 1), False),
        ('CPU timing absent', desktop_gld, desktop.replace('display: update 20: CPU path 12.0 ms\n', ''), False),
        ('GLD log at the limit', desktop_gld.replace(' 20000 ', ' 53 ', 1), desktop, False),
        ('given up', desktop_gld, desktop + 'display: given up: unsupported drawing\n', False),
    ]
    for name, gld, display, want in g3d_cases:
        cases.append(('g3d, ' + name, 'show', gld, display, want, False, False, True))
    # h4: the lazy CPU path with a 16,000-pixel cap; the GPU-shown update 1 has a GPU time, no CPU time, nothing compared
    lazy = (desktop.replace('4400 pixels', '16000 pixels').replace('display: comparison 1: 200 pixels', 'display: comparison 1: 0 pixels')
            .replace('display: update 1: CPU path 12.0 ms\n', 'display: update 1: CPU path 0.0 ms\ndisplay: update 1: GPU path 3.0 ms for 1920 pixels\n'))
    lazy_cases = [
        ('as it must be', desktop_gld, lazy, True),
        ('an update of 10,000 pixels', desktop_gld, lazy.replace('48 x 40', '100 x 100', 1), True),
        ('accepted over the cap', desktop_gld, lazy.replace('48 x 40', '130 x 130', 1), False),
        ('the old cap in the limits', desktop_gld, lazy.replace('16000 pixels', '4400 pixels'), False),
        ('pixels compared in lazy show mode', desktop_gld, lazy.replace('display: comparison 1: 0 pixels', 'display: comparison 1: 200 pixels'), False),
        ('CPU work for a GPU-shown update', desktop_gld, lazy.replace('update 1: CPU path 0.0 ms', 'update 1: CPU path 12.0 ms'), False),
        ('no GPU time for a GPU-shown update', desktop_gld, lazy.replace('display: update 1: GPU path 3.0 ms for 1920 pixels\n', ''), False),
        ('a catch-up on a GPU-shown update', desktop_gld, lazy.replace('for 1920 pixels\n', 'for 1920 pixels, CPU caught up\n'), False),
        ('given up', desktop_gld, lazy + 'display: given up: unsupported drawing\n', False),
        ('the cached path marked (h6)', desktop_gld, lazy.replace('for 1920 pixels\n', 'for 1920 pixels (cached)\n'), True),
        ('a slow-CPU refusal (not allowed in h4)', desktop_gld, lazy + 'display: refused: the CPU path was too slow before\n', False),
    ]
    for name, gld, display, want in lazy_cases:
        cases.append(('h4 lazy, ' + name, 'show', gld, display, want, False, False, True, 16000))
    # h8: cached target required, the slow-CPU latch allowed
    cached = lazy.replace('16000 pixels', '262144 pixels').replace('for 1920 pixels\n', 'for 1920 pixels (cached)\n')
    latch = 'display: update 24: CPU work 150.0 ms, over 100 ms: no more updates taken (slow-CPU latch)\ndisplay: refused: the CPU path was too slow before\n'
    def region_after_first(text, where):
        # a slow region recorded right after update 1; the 23 later updates are taken at (300, 540) 48 x 40
        mark = text.index('\n', text.index('display: update 1: GPU shown')) + 1
        return text[:mark] + 'display: update 1: CPU work 150.0 ms, over 100 ms: its region %s left to WindowServer (slow region 1 of 8)\n' % where + text[mark:]
    cached_cases = [
        ('as it must be', desktop_gld, cached, True),
        ('a GPU-shown update not cached', desktop_gld, cached.replace('for 1920 pixels (cached)', 'for 1920 pixels'), False),
        ('the latch fired at the end', desktop_gld, cached + latch, True),
        ('a slow-CPU refusal (allowed in h8)', desktop_gld, cached + 'display: refused: the CPU path was too slow before\n', True),
        ('an update taken after the latch', desktop_gld, cached + latch + 'display: attach (0, 0, 1), screen 0x0: taken; shape 99: (300, 540) 48 x 40, 1 rectangles, options 0x5\n', False),
        ('a latch under its limit', desktop_gld, cached + latch.replace('150.0 ms', '50.0 ms'), False),
        ('a slow region', desktop_gld, cached + 'display: update 24: CPU work 270.9 ms, over 100 ms: its region (0, 0) 1920 x 58 left to WindowServer (slow region 1 of 8)\ndisplay: refused: a region the CPU path was too slow for before\n', True),
        ('updates taken inside a slow region later', desktop_gld, region_after_first(cached, '(300, 540) 48 x 40'), False),
        ('updates taken outside a slow region later', desktop_gld, region_after_first(cached, '(0, 0) 1920 x 58'), True),
        ('a slow region under the limit', desktop_gld, cached + 'display: update 24: CPU work 70.9 ms, over 100 ms: its region (0, 0) 1920 x 58 left to WindowServer (slow region 1 of 8)\n', False),
    ]
    for name, gld, display, want in cached_cases:
        cases.append(('h8 cached, ' + name, 'show', gld, display, want, False, False, True, 262144, True))
    # B-03: direct mode, a 4,400-pixel cap; GPU-drawn updates have no comparison line, the checks read the surface back
    direct = (desktop.replace('mode 2,', 'mode 3,').replace('display: comparison 1: 200 pixels, 0 wrong, 0 outside\n', '')
              .replace('display: update 2: software shown (not understood: texture)', 'display: update 2: GPU shown (ok)')
              .replace('display: update 3: software shown (not understood: texture)', 'display: update 3: software shown (the GPU refused)'))
    direct = direct.replace(attach, 'display: direct: screen surface attached\n' + attach, 1)
    direct += 'display: direct check: 0 pixels differ, 0 by more than 2, worst 0, box (0, 0) 0 x 0\n'
    pointer = 'display: direct check: 300 pixels differ, 280 by more than 2, worst 255, box (1900, 1060) 20 x 20\n'
    direct_cases = [
        ('as it must be', desktop_gld, direct, True),
        ('the pointer box', desktop_gld, direct + pointer, True),
        ('differences over 2 in a big box', desktop_gld, direct + pointer.replace('20 x 20', '400 x 20'), False),
        ('differences of 1 or 2 anywhere', desktop_gld, direct + pointer.replace('280 by', '0 by').replace('20 x 20', '1920 x 1080'), True),
        ('b07-4 form: over 2 in the pointer box, 1 or 2 across the screen', desktop_gld,
         direct + pointer.replace('20 x 20\n', '1920 x 1080; over 2 in (1900, 1060) 20 x 20\n'), True),
        ('b07-4 form: over 2 in a big box', desktop_gld, direct + pointer.replace('20 x 20\n', '1920 x 1080; over 2 in (575, 765) 201 x 239\n'), False),
        ('b07-4b form: bands, a few moving', desktop_gld,
         direct.replace('box (0, 0) 0 x 0\n', 'box (0, 0) 0 x 0; over 2 in (0, 0) 0 x 0\ndisplay: direct check bands: 17 of 64 rows each, 120 pixels moving (not judged), 1 bands measured again\n'), True),
        ('b07-4b form: half the screen moving', desktop_gld,
         direct.replace('box (0, 0) 0 x 0\n', 'box (0, 0) 0 x 0; over 2 in (0, 0) 0 x 0\ndisplay: direct check bands: 17 of 64 rows each, 1036800 pixels moving (not judged), 0 bands measured again\n'), False),
        ('b07-4 form: nothing over 2', desktop_gld,
         direct + pointer.replace('280 by', '0 by').replace('20 x 20\n', '1920 x 1080; over 2 in (0, 0) 0 x 0\n'), True),
        ('no check', desktop_gld, re.sub(r'^display: direct check: .*\n', '', direct, flags=re.M), False),
        ('a read back failed', desktop_gld, direct + 'display: direct check: read back failed (1)\n', False),
        ('a check while detached', desktop_gld, direct + 'display: direct check: not possible (attached 0)\n', True),
        ('never attached', desktop_gld, direct.replace('display: direct: screen surface attached\n', ''), False),
        ('an attach failed', desktop_gld, direct + 'display: direct: screen surface attach failed (1)\n', False),
        ('nothing drawn by the GPU', desktop_gld, direct.replace('GPU shown (ok)', 'software shown (the GPU refused)'), False),
        ('a comparison line', desktop_gld, direct + 'display: comparison 2: 10 pixels, 0 wrong, 0 outside\n', False),
        ('show mode limits', desktop_gld, direct.replace('mode 3,', 'mode 2,'), False),
        ('the GPU lost', desktop_gld, direct.replace('(the GPU refused)', '(the GPU was lost)'), False),
    ]
    for name, gld, display, want in direct_cases:
        cases.append(('B-03 direct, ' + name, 'direct', gld, display, want, False, False, True, None, False, 4400))
    # B-03's next form (lazy): a stale check, a write-back holding the pointer, the counts at a give-up and at the end
    lazy_direct = (direct.replace('display: direct: screen surface attached\n', 'display: direct: screen surface attached\n'
                                  "display: lazy (B-03's next form, b06): no CPU picture for GPU-drawn updates once XenosGPU agrees; pointer drawn by XenosGPU\n", 1)
                   + 'display: direct check: the framebuffer is stale; the next update drawn by the GPU is checked against its CPU picture\n'
                   + "display: direct check (stale framebuffer: the update's CPU picture against the surface): 3 pixels differ, 0 by more than 2, worst 1\n"
                   + 'display: direct: framebuffer written back from the surface (pointer held; pointer box (0, 0) 0 x 0 left alone)\n'
                   + 'display: direct: screen surface given up\n'
                   + 'display: lazy direct at a give-up: 20 updates without a CPU picture, stale refused 0, later 0; 2 surface reads (0 failed), 1 write-backs (0 failed)\n'
                   + 'display: pointer holds (b07) at a give-up: 9 holds, 7 taken, 6 drawn again, 1 at its next move, 0 still hidden, 0 odd, 0 raced; 0 refused (0 busy, last 0x00000000)\n')
    slow_region = ('display: update 9: CPU work 129.9 ms, over 100 ms: its region (0, 0) 1920 x 58 left to WindowServer (slow region 1 of 8)\n'
                   'display: attach (0, 0, 1), screen 0x0: a region the CPU path was too slow for before; shape 97: (1785, 0) 85 x 22, 1 rectangles, options 0xd\n'
                   'display: refused: a region the CPU path was too slow for before\n')
    retry_kept = ('display: attach (0, 0, 1), screen 0x0: taken; shape 99: (10, 0) 300 x 22, 1 rectangles, options 0xd\n'
                  'display: update 10: slow region (0, 0) 1920 x 58 tried again after 16 refusals: CPU work 130.2 ms, over 100 ms: region kept (next try after 32)\n')
    retry_dropped = ('display: attach (0, 0, 1), screen 0x0: taken; shape 101: (10, 0) 300 x 22, 1 rectangles, options 0xd\n'
                     'display: update 11: slow region (0, 0) 1920 x 58 tried again after 32 refusals: CPU work 40.5 ms, under 100 ms: region dropped\n')
    def retried(text, drop=True):
        # the sample's updates are taken at (300, 540) 48 x 40: a slow region there after update 21, update 22 a try kept,
        # update 23 a try that drops it, update 24 taken inside afterwards
        def after(text, update, line):
            mark = text.index('\n', text.index('display: update %d: software shown' % update)) + 1
            return text[:mark] + line + text[mark:]
        text = after(text, 21, 'display: update 21: CPU work 150.0 ms, over 100 ms: its region (300, 540) 48 x 40 left to WindowServer (slow region 1 of 8)\n')
        text = after(text, 22, 'display: update 22: slow region (300, 540) 48 x 40 tried again after 16 refusals: CPU work 120.0 ms, over 100 ms: region kept (next try after 32)\n')
        return after(text, 23, 'display: update 23: slow region (300, 540) 48 x 40 tried again after 32 refusals: CPU work 12.0 ms, '
                     + ('under 100 ms: region dropped\n' if drop else 'over 100 ms: region kept (next try after 64)\n'))
    def overlap(text, second_try):
        # region B (290, 530) 100 x 100 recorded with A after update 21; updates 22 and 23 are A's tries (inside B as well),
        # update 24 is B's own try (second_try) or taken inside B without one
        a_line = 'left to WindowServer (slow region 1 of 8)\n'
        mark = text.index(a_line) + len(a_line)
        text = text[:mark] + ('display: update 21: CPU work 140.0 ms, over 100 ms: its region (290, 530) 100 x 100 left to WindowServer '
                              '(slow region 2 of 8)\n') + text[mark:]
        if second_try:
            at = text.index('\n', text.index('display: update 24: ')) + 1
            text = text[:at] + ('display: update 24: slow region (290, 530) 100 x 100 tried again after 16 refusals: CPU work 12.0 ms, '
                                'under 100 ms: region dropped\n') + text[at:]
        return text
    lazy_direct_cases = [
        ('as it must be', lazy_direct, True),
        ('no direct check of the plain kind', re.sub(r'^display: direct check: \d+ pixels.*\n', '', lazy_direct, flags=re.M), True),
        ('lazy not switched on', lazy_direct.replace("display: lazy (B-03's next form", "display: lazy (B-03's other form"), False),
        ('no lazy CPU path', lazy_direct + 'display: lazy asked, but this build has no lazy CPU path: off\n', False),
        ('a stale check over 2', lazy_direct.replace('0 by more than 2, worst 1', '4 by more than 2, worst 9'), False),
        ('a stale check failed to read', lazy_direct.replace('surface): 3 pixels', 'surface): read failed; 0 pixels'), False),
        ('a stale check asked, none done', re.sub(r'^display: direct check \(stale.*\n', '', lazy_direct, flags=re.M), False),
        ('b17: a stale check asked, dropped at a give-up', re.sub(r'^display: direct check \(stale.*\n', '', lazy_direct, flags=re.M)
         + 'display: direct check: the stale check was dropped, the framebuffer written back at a give-up before it (1 so far); '
           'a check in its place at the next attached update\n', True),
        ('a write-back without the pointer held', lazy_direct.replace('(pointer held;', '(pointer not held;'), False),
        ('no lazy counts', re.sub(r'^display: lazy direct at.*\n', '', lazy_direct, flags=re.M), False),
        ('no update without a CPU picture', lazy_direct.replace('20 updates without', '0 updates without'), False),
        ('stale refused', lazy_direct.replace('stale refused 0', 'stale refused 1'), False),
        ('b10: asked early counted', lazy_direct.replace('write-backs (0 failed)\n', 'write-backs (0 failed); 4 asked early\n', 1), True),
        ('b10: asked early, stale refused', lazy_direct.replace('stale refused 0', 'stale refused 1').replace('write-backs (0 failed)\n', 'write-backs (0 failed); 4 asked early\n', 1), False),
        ('a surface read failed', lazy_direct.replace('(0 failed), 1 write', '(1 failed), 1 write'), False),
        ('a write-back failed', lazy_direct.replace('write-backs (0 failed)', 'write-backs (1 failed)'), False),
        ('later counts at the end win', lazy_direct + 'display: lazy direct: 30 updates without a CPU picture, stale refused 0, later 0; 2 surface reads (1 failed), 1 write-backs (0 failed)\n', False),
        ('no pointer holds line', re.sub(r'^display: pointer holds.*\n', '', lazy_direct, flags=re.M), False),
        ('a hold odd', lazy_direct.replace('0 odd', '1 odd'), False),
        ('holds no longer asked', lazy_direct.replace('last 0x00000000)', 'last 0x00000000), no longer asked'), False),
        ('the plain direct pointer box still applies', lazy_direct + pointer.replace('20 x 20', '400 x 20'), False),
        ('a slow region (b07-6d: allowed)', lazy_direct + slow_region, True),
        ('a slow region with an update taken inside it later', lazy_direct + slow_region
         + 'display: attach (0, 0, 1), screen 0x0: taken; shape 99: (10, 10) 5 x 5, 1 rectangles, options 0xd\n', False),
        ('2026-12-05: a slow region tried again, kept, then dropped', retried(lazy_direct), True),
        ('2026-12-05: the same, without the drop (update 24 taken inside)', retried(lazy_direct, drop=False), False),
        ('2026-12-05: tries in a run that is not lazy do not count', retried(lazy_direct).replace("display: lazy (B-03's next form", "display: lazy (B-03's other form"), False),
        ('2026-12-06: inside two regions, the tries of the first count inside the second', overlap(retried(lazy_direct), True), True),
        ('2026-12-06: inside two regions, an update in the second that is no try', overlap(retried(lazy_direct), False), False),
        ('2026-12-05: a try without its line', lazy_direct + slow_region + retry_kept
         + 'display: attach (0, 0, 1), screen 0x0: taken; shape 103: (10, 10) 5 x 5, 1 rectangles, options 0xd\n', False),
        ('2026-12-05: a kept try under the limit', lazy_direct + slow_region + retry_kept.replace('130.2 ms, over', '30.2 ms, over'), False),
        ('2026-12-05: a dropped try over the limit', lazy_direct + slow_region + retry_dropped.replace('40.5 ms, under', '140.5 ms, under'), False),
        ('2026-12-05: a try of another region does not count', lazy_direct + slow_region
         + retry_kept.replace('(0, 0) 1920 x 58 tried', '(0, 0) 1920 x 22 tried'), False),
        ('the slow-CPU latch fired', lazy_direct + 'display: update 9: CPU work 702.2 ms, over 100 ms: no more updates taken (slow-CPU latch)\n'
         'display: attach (0, 0, 1), screen 0x0: the CPU path was too slow before; shape 101: (0, 0) 325 x 342, 2 rectangles, options 0xd\n'
         'display: refused: the CPU path was too slow before\n', False),
        ('b12: paced updates within one refresh', lazy_direct + 'display: paced update: rows 926 to 1080, drawn 4100 us after the wait, '
         'staged 41000 us before it, 3 batches\n' * 3, True),
        ('b12: a paced update over one refresh', lazy_direct + 'display: paced update: rows 926 to 1080, drawn 4100 us after the wait, '
         'staged 41000 us before it, 3 batches\ndisplay: paced update: rows 926 to 1080, drawn 31682 us after the wait, staged 900 us before it, '
         '2 batches\n', False),
        ('b12: over one refresh before the surface was shown is not judged', lazy_direct + 'display: paced update: rows 0 to 4, drawn 31682 us '
         'after the wait, staged 900 us before it, 1 batches (surface not shown yet)\n', True),
        ('a slow write-back is written down, not judged', lazy_direct.replace('left alone)\n', 'left alone)\n'
         'display: direct: write-back took 2410.5 ms (surface read 2300.1 ms, framebuffer written 110.4 ms)\n', 1), True),
    ]
    for name, display, want in lazy_direct_cases:
        cases.append(('B-03 lazy direct, ' + name, 'direct', desktop_gld, display, want, False, False, True, None, False, 4400, True))
    # the plain direct mode is not judged on lazy lines (they are not asked for there)
    cases.append(('B-03 direct, lazy lines ignored', 'direct', desktop_gld, lazy_direct.replace('(pointer held;', '(pointer not held;'), True,
                  False, False, True, None, False, 4400))
    failures = 0
    # the command line itself (b03-1 printed the usage instead of judging: --g3d-direct did not set g3d in main)
    import tempfile, io, contextlib
    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)
        (folder / 'scene').mkdir()
        for i in range(4): (folder / 'scene' / ('step%d' % i)).write_text('P 1 2 3 300 540 48 40\n')
        (folder / 'steps.log').write_text('')
        (folder / 'gld.log').write_text(desktop_gld)
        (folder / 'display.log').write_text(direct)
        for argv in (['--g3d-direct', '4400', str(folder / 'steps.log'), str(folder / 'scene'), 'direct'],
                     ['--g3d-direct-lazy', '4400', str(folder / 'steps.log'), str(folder / 'scene'), 'direct'],
                     ['--g3d-lazy', '16000', str(folder / 'steps.log'), str(folder / 'scene'), 'show']):
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                code = main(argv + [str(folder / 'gld.log'), str(folder / 'display.log')])
            if code == 2 or 'must leave it' not in out.getvalue():
                failures += 1
                print('FAIL selftest: the command line %s was not judged (exit %d)' % (argv[0], code))
    # the display log's cut (b06-4: cut at 2 MiB inside update 957; the counts failed instead of the cut being named)
    check_line = 'display: direct check: 0 pixels differ, 0 by more than 2, worst 0, box (0, 0) 0 x 0\n'
    early = direct.replace(check_line, '')
    early = early.replace('display: update 2: CPU path', check_line + 'display: update 2: CPU path', 1)
    def cut_at(text, update, mark=True):
        at = text.index('display: update %d: CPU path' % update)
        return text[:at] + ('display: log cut at %d bytes\n' % at if mark else '') + text[at:]
    unmarked = cut_at(early, 24, False)
    unmarked = unmarked[:unmarked.index('display: update 24: CPU path')]
    unmarked += '#' * ((2 << 20) - 100 - len(unmarked.encode()))
    cut_cases = [
        ('marked, inside update 24', desktop_gld, cut_at(early, 24), {'display log complete'}),
        ('marked, inside update 10', desktop_gld, cut_at(early, 10), {'display log complete'}),
        ('marked, GLD accepted fewer than taken', log(attach_answer=2, attachments=8), cut_at(early, 10),
         {'display log complete', 'GLD accepted'}),
        ('marked, an update missing before the cut', desktop_gld,
         cut_at(early, 24).replace('display: update 5: GPU shown (ok)\n', '').replace('display: update 5: software shown (not understood: texture)\n', ''),
         {'display log complete', 'CPU or GPU picture'}),
        ('marked, a failure before the cut', desktop_gld, cut_at(early.replace('0 by more than 2, worst 0, box (0, 0) 0 x 0',
         '30 by more than 2, worst 9, box (0, 0) 400 x 400'), 24), {'display log complete', 'direct checks: differences'}),
        ('old build, at 2 MiB without a mark', desktop_gld, unmarked, {'display log complete'}),
    ]
    for name, gld, display, want in cut_cases:
        result = facts('direct', [gld], display, False, False, True, None, False, 4400)
        failed = {t for t, ok in result if not ok}
        if {w for w in want if any(t.startswith(w) for t in failed)} != want or any(not any(t.startswith(w) for w in want) for t in failed):
            failures += 1
            print('FAIL selftest: cut, %s: %s' % (name, sorted(failed)))
    for name, mode, gld, display, want, *options in cases:
        result = facts(mode, [gld], display, *options)
        got = all(ok for _, ok in result)
        if got != want:
            failures += 1
            print('FAIL selftest: %s: %s' % (name, [t for t, ok in result if not ok]))
    content = [(300, 540, 48, 40)] * 4
    scene_cases = [
        ('five accepted phases', [attach] * 5, True),
        ('unrelated refusal', [attach] * 4 + [attach.replace('(300, 540)', '(100, 100)').replace('taken', 'too many pixels') + attach], True),
        ('refusal in scene', [attach] * 4 + [attach + attach.replace('taken', 'too many pixels')], False),
        ('missing close', [attach] * 4 + [''], False),
    ]
    for name, pieces, want in scene_cases:
        raw = b'header\n'
        marks = ['display log after step -1: %d bytes' % len(raw)]
        for i, piece in enumerate(pieces):
            raw += piece.encode('ascii')
            marks.append('display log after step %d: %d bytes' % (i, len(raw)))
        if all(ok for _, ok in scene_facts(raw, '\n'.join(marks), content)) != want:
            failures += 1
            print('FAIL selftest: g3d scene %s' % name)
        if want and all(ok for _, ok in scene_facts(raw, '\n'.join(marks), content, len(raw) - 1)):
            failures += 1
            print('FAIL selftest: g3d scene %s judged although the log was cut inside it' % name)
    print('selftest %s (%d cases)' % ('PASS' if not failures else 'FAIL', len(cases) + len(scene_cases) + len(cut_cases)))
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
