# xhw-lookup.py KERNEL_NM XP_NM XP_TEXT_BASE ADDR...: the nearest symbol at or below each address (hex).
# KERNEL_NM is `nm -n` of Tiger's /mach_kernel (def99c6e..., the G5 keeps a copy in ~/osx360-build/kernel/), XP_NM is
# `nm -n` of the XenonPlatform executable that booted, XP_TEXT_BASE its __text address on that boot. On hw14
# (12-08 17:38) d14's __text was at 0x1803d000: XenonSMPIdle's first instruction after interrupts are on
# (0xf288) was sampled at 0x1804c288, and six other samples fall on matching functions. Never commit nm output.
import sys, bisect
def load(p):
    t = []
    for l in open(p):
        f = l.split()
        if len(f) == 3 and f[1] in 'TtSsDdBb':
            t.append((int(f[0], 16), f[2], f[1]))
    t.sort(); return t
k = load(sys.argv[1]); x = load(sys.argv[2]); base = int(sys.argv[3], 16)
def near(t, a):
    i = bisect.bisect_right([e[0] for e in t], a) - 1
    return '%s+0x%x (%s)' % (t[i][1], a - t[i][0], t[i][2]) if i >= 0 else '?'
for s in sys.argv[4:]:
    a = int(s, 16)
    if 0 <= a - base < 0x30000: print('%08x XenonPlatform d14 0x%x: %s' % (a, a - base, near(x, a - base)))
    elif a < 0x500000: print('%08x kernel: %s' % (a, near(k, a)))
    else: print('%08x outside the kernel and d14 (another kext, or data)' % a)
