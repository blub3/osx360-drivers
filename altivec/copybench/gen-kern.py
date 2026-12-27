#!/usr/bin/env python3
"""Writes copykern.s, the inner loops of copybench, or fastcopy-ppc.s, the deliverable's
(Darwin PowerPC assembler, 32-bit ABI).

    python3 gen-kern.py > copykern.s
    python3 gen-kern.py fast > fastcopy-ppc.s

Every kernel moves whole 128-byte blocks; the C side (copybench.c) does the head and the tail.
Arguments: r3 destination, r4 source, r5 the number of blocks (at least 1 is not assumed: 0 returns),
r6 and r7 as each kernel says. Only volatile registers are used (r0, r2, r3 to r12, v0 to v19, CTR,
XER, CR0); the vector kernels set VRSAVE to all ones and put the caller's value back.

The 64-bit kernels (ld, std, sld, srd, rldimi) run in a 32-bit process on a 64-bit processor, as Tiger's
own commpage bcopy_64 does (xnu-792.24.17 osfmk/ppc/commpage/bcopy_64.s). Assemble with
-force_cpusubtype_ALL so that the object stays "all PowerPC" (Tiger here refuses G4 and G5 programs).
"""

import sys

out = []


def emit(s=""):
    out.append(s)


def head(name, doc):
    emit("")
    emit("; " + doc)
    emit("\t.align 5")
    emit("\t.globl _" + name)
    emit("_" + name + ":")
    emit("\tcmpwi r5,0")
    emit("\tbeqlr")
    emit("\tmtctr r5")


def loop_end(src=True, dst=True):
    if src:
        emit("\taddi r4,r4,128")
    if dst:
        emit("\taddi r3,r3,128")
    emit("\tbdnz 1b")


def touches(pf):
    emit("1:\tdcbt r4,%s" % pf)
    emit("\tdcbtst r3,%s" % pf)


emit("; copykern.s: written by gen-kern.py (altivec/copybench); do not edit by hand.")
emit("\t.text")

# 32-bit words: lwz/stw, 4 groups of 8 per block.
for touch in (False, True):
    name = "k_w32t" if touch else "k_w32"
    regs = ["r0", "r2", "r5", "r7", "r8", "r9", "r10", "r11"] if touch else \
           ["r0", "r2", "r6", "r7", "r8", "r9", "r10", "r11"]
    head(name, "%s(d, s, blocks%s): lwz/stw, 128 bytes a loop%s; s at any alignment, d 8-aligned"
         % (name, ", pf in r6" if touch else "", ", dcbt s+pf and dcbtst d+pf" if touch else ""))
    if touch:
        touches("r6")
    for g in range(4):
        for i, r in enumerate(regs):
            emit(("1:" if (g == 0 and i == 0 and not touch) else "") + "\tlwz %s,%d(r4)" % (r, 32 * g + 4 * i))
        for i, r in enumerate(regs):
            emit("\tstw %s,%d(r3)" % (r, 32 * g + 4 * i))
    loop_end()
    emit("\tblr")

# 64-bit doublewords: ld/std, 2 groups of 8 per block; ld at any alignment (as bcopy_64).
for touch in (False, True):
    name = "k_d64t" if touch else "k_d64"
    regs = ["r0", "r2", "r5", "r7", "r8", "r9", "r10", "r11"] if touch else \
           ["r0", "r2", "r6", "r7", "r8", "r9", "r10", "r11"]
    head(name, "%s(d, s, blocks%s): ld/std, 128 bytes a loop%s; s at any alignment, d 8-aligned"
         % (name, ", pf in r6" if touch else "", ", dcbt s+pf and dcbtst d+pf" if touch else ""))
    if touch:
        touches("r6")
    for g in range(2):
        for i, r in enumerate(regs):
            emit(("1:" if (g == 0 and i == 0 and not touch) else "") + "\tld %s,%d(r4)" % (r, 64 * g + 8 * i))
        for i, r in enumerate(regs):
            emit("\tstd %s,%d(r3)" % (r, 64 * g + 8 * i))
    loop_end()
    emit("\tblr")

# 64-bit shift and merge for a source that is not 8-aligned: only aligned ld.
# r4 = the source rounded down to 8, r6 = 8 * (source & 7) (8 to 56), r7 = pf (touch only).
# out[i] = (w[i] << L) | (w[i+1] >> (64 - L)); reads stay inside the doublewords that hold the source bytes.
for touch in (False, True):
    name = "k_d64st" if touch else "k_d64s"
    head(name, "%s(d, s_down8, blocks, L in r6%s): aligned ld, sld/srd/or, std; d 8-aligned"
         % (name, ", pf in r7" if touch else ""))
    emit("\tsubfic r5,r6,64")
    emit("\tld r8,0(r4)")
    if touch:
        emit("1:\tdcbt r4,r7")
        emit("\tdcbtst r3,r7")
    for g in range(4):
        b = 32 * g
        emit(("1:" if (g == 0 and not touch) else "") + "\tld r9,%d(r4)" % (b + 8))
        emit("\tld r10,%d(r4)" % (b + 16))
        emit("\tld r11,%d(r4)" % (b + 24))
        emit("\tld r12,%d(r4)" % (b + 32))
        for (k, (nx, cur, tmp)) in enumerate([("r9", "r8", "r0"), ("r10", "r9", "r2"),
                                              ("r11", "r10", "r0"), ("r12", "r11", "r2")]):
            emit("\tsrd %s,%s,r5" % (tmp, nx))
            emit("\tsld %s,%s,r6" % (cur, cur))
            emit("\tor %s,%s,%s" % (cur, cur, tmp))
            emit("\tstd %s,%d(r3)" % (cur, b + 8 * k))
        emit("\tmr r8,r12")
    loop_end()
    emit("\tblr")


def vec_save():
    emit("\tmfspr r12,256")
    emit("\tstw r12,-8(r1)")
    emit("\tli r12,-1")
    emit("\tmtspr 256,r12")


def vec_restore():
    emit("\tlwz r12,-8(r1)")
    emit("\tmtspr 256,r12")
    emit("\tblr")


# AltiVec, source 16-aligned: lvx/stvx, 8 vectors per block (offsets in r0, r7 to r11, r2: 0 is rA = 0).
for touch in (False, True):
    name = "k_vxat" if touch else "k_vxa"
    head(name, "%s(d, s, blocks%s): lvx/stvx, 128 bytes a loop; s and d 16-aligned"
         % (name, ", pf in r6" if touch else ""))
    vec_save()
    offs = [("r7", 16), ("r8", 32), ("r9", 48), ("r10", 64), ("r11", 80), ("r0", 96), ("r2", 112)]
    for r, v in offs:
        emit("\tli %s,%d" % (r, v))
    if touch:
        touches("r6")
    emit(("" if touch else "1:") + "\tlvx v0,0,r4")
    for i, (r, _) in enumerate(offs):
        emit("\tlvx v%d,r4,%s" % (i + 1, r))
    emit("\tstvx v0,0,r3")
    for i, (r, _) in enumerate(offs):
        emit("\tstvx v%d,r3,%s" % (i + 1, r))
    loop_end()
    vec_restore()

# AltiVec, source not 16-aligned: lvsl/vperm (r4 = the source itself; rounded down inside).
# Reads stay inside the quadwords that hold the source bytes.
for touch in (False, True):
    name = "k_vxut" if touch else "k_vxu"
    head(name, "%s(d, s, blocks%s): lvsl, lvx, vperm, stvx; s not 16-aligned, d 16-aligned"
         % (name, ", pf in r6" if touch else ""))
    vec_save()
    emit("\tlvsl v8,0,r4")
    emit("\trlwinm r4,r4,0,0,27")
    emit("\tlvx v9,0,r4")
    offs = [("r7", 16), ("r8", 32), ("r9", 48), ("r10", 64), ("r11", 80), ("r0", 96), ("r2", 112), ("r5", 128)]
    for r, v in offs:
        emit("\tli %s,%d" % (r, v))
    if touch:
        touches("r6")
    for i, (r, _) in enumerate(offs):
        emit(("1:" if (i == 0 and not touch) else "") + "\tlvx v%d,r4,%s" % (i, r))
    emit("\tvperm v10,v9,v0,v8")
    for i in range(1, 8):
        emit("\tvperm v%d,v%d,v%d,v8" % (10 + i, i - 1, i))
    emit("\tstvx v10,0,r3")
    for i, (r, _) in enumerate(offs[:7]):
        emit("\tstvx v%d,r3,%s" % (11 + i, r))
    emit("\tvor v9,v7,v7")
    loop_end()
    vec_restore()

# Fills: r3 destination, r4 blocks (moved to r5 by the C side's argument order: k(d, 0, blocks, pattern, pf)),
# r6 = the byte pattern in all four bytes, r7 = pf (touch only) or the 16-byte pattern's address (vector).
for name, doc in (("k_s32", "stw, 32 per block"),):
    head(name, "%s(d, -, blocks, pattern32 in r6): %s; d 8-aligned" % (name, doc))
    for i in range(32):
        emit(("1:" if i == 0 else "") + "\tstw r6,%d(r3)" % (4 * i))
    loop_end(src=False)
    emit("\tblr")

for touch in (False, True):
    name = "k_s64t" if touch else "k_s64"
    head(name, "%s(d, -, blocks, pattern32 in r6%s): std, 16 per block; d 8-aligned"
         % (name, ", pf in r7" if touch else ""))
    emit("\trldimi r6,r6,32,0")
    if touch:
        emit("1:\tdcbtst r3,r7")
    for i in range(16):
        emit(("1:" if (i == 0 and not touch) else "") + "\tstd r6,%d(r3)" % (8 * i))
    loop_end(src=False)
    emit("\tblr")

for touch in (False, True):
    name = "k_vst" if touch else "k_vs"
    head(name, "%s(d, -, blocks, -, pattern16 address in r7%s): stvx, 8 per block; d 16-aligned"
         % (name, ", pf in r6" if touch else ""))
    vec_save()
    emit("\tlvx v0,0,r7")
    offs = [("r7", 16), ("r8", 32), ("r9", 48), ("r10", 64), ("r11", 80), ("r0", 96), ("r2", 112)]
    for r, v in offs:
        emit("\tli %s,%d" % (r, v))
    if touch:
        emit("1:\tdcbtst r3,r6")
    emit(("" if touch else "1:") + "\tstvx v0,0,r3")
    for r, _ in offs:
        emit("\tstvx v0,r3,%s" % r)
    loop_end(src=False)
    vec_restore()


def fast():
    """The deliverable's kernels: fc_w32/fc_d64 plain, with touches on both sides (t), with a touch on the
    source only (r: for a destination that is write-combined or not cached), and fc_s64 (a fill)."""
    global out
    out = []
    emit("; fastcopy-ppc.s: the inner loops of fastcopy.c, written by gen-kern.py (altivec/copybench); do not edit by")
    emit("; hand. Darwin PowerPC, 32-bit ABI; 64-bit ld/std in a 32-bit process on a 64-bit processor, as Tiger's own")
    emit("; commpage bcopy_64 does. Assemble with -force_cpusubtype_ALL. Every routine moves whole 128-byte blocks:")
    emit(";   fc_X(char *d, const char *s, unsigned blocks, unsigned pf)   pf = touch distance in bytes (t and r only)")
    emit(";   fc_s64(char *d, const char *unused, unsigned blocks, unsigned pattern32)")
    emit("; Only volatile registers are used (r0, r2 to r12, CTR, CR0).")
    emit("\t.text")
    for width, ld, st, step in (("w32", "lwz", "stw", 4), ("d64", "ld", "std", 8)):
        for mode in ("", "t", "r"):
            name = "fc_%s%s" % (width, mode)
            regs = ["r0", "r2", "r5", "r7", "r8", "r9", "r10", "r11"] if mode else \
                   ["r0", "r2", "r6", "r7", "r8", "r9", "r10", "r11"]
            what = {"": "", "t": ", dcbt s+pf and dcbtst d+pf", "r": ", dcbt s+pf only"}[mode]
            head(name, "%s: %s/%s, 128 bytes a loop%s; s at any alignment, d %d-aligned" % (name, ld, st, what, step))
            first = "1:"
            if mode:
                emit("1:\tdcbt r4,r6")
                if mode == "t":
                    emit("\tdcbtst r3,r6")
                first = ""
            per = 8 * step
            for g in range(128 // per):
                for i, r in enumerate(regs):
                    emit((first if (g == 0 and i == 0) else "") + "\t%s %s,%d(r4)" % (ld, r, per * g + step * i))
                for i, r in enumerate(regs):
                    emit("\t%s %s,%d(r3)" % (st, r, per * g + step * i))
            loop_end()
            emit("\tblr")
    head("fc_s64", "fc_s64: std of a 64-bit pattern, 16 per block; d 8-aligned")
    emit("\trldimi r6,r6,32,0")
    for i in range(16):
        emit(("1:" if i == 0 else "") + "\tstd r6,%d(r3)" % (8 * i))
    loop_end(src=False)
    emit("\tblr")


if len(sys.argv) > 1 and sys.argv[1] == "fast":
    fast()
print("\n".join(out))
