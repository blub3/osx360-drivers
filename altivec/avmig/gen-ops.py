#!/usr/bin/env python3
"""Writes avmig_ops.s: the assembly half of avmig (see avmig.c).

    gen-ops.py > avmig_ops.s

mig_load(in):  VRSAVE = all ones; v20, v21, v22 = in[0..2] (the operands), v23 = in[3] (a poison the form must
               overwrite), VSCR = in[4] through mtvscr. v20 to v31 are non-volatile in the Darwin PowerPC ABI, so
               they live across the C code between mig_load and mig_op.
mig_touch():   one native vector word (vor v24,v24,v24): makes the thread's vector context live before the form.
mig_clobber(): v21 = 0, for the self test that the register check can fail.
mig_op_X(out): the FIRST word is form X (vD v23, vA v20, vB v21, vC v22), then out[0] = v23, out[1] = VSCR (mfvscr),
               out[2..4] = v20, v21, v22 as they are after the form.

The 22 forms are the ones that trap on the Xenon (the census of 2026-12-07). Their operand order is the manual's
(instructions.tsv): VA forms vD,vA,vB,vC; VX forms vD,vA,vB.
"""
VA = ["vmhaddshs", "vmhraddshs", "vmladduhm", "vmsumubm", "vmsummbm", "vmsumuhm", "vmsumuhs", "vmsumshm",
      "vmsumshs"]
VX = ["vmuleub", "vmulesb", "vmuleuh", "vmulesh", "vmuloub", "vmulosb", "vmulouh", "vmulosh", "vsum4ubs",
      "vsum4sbs", "vsum4shs", "vsum2sws", "vsumsws"]
FORMS = VA + VX
assert len(FORMS) == 22 and len(set(FORMS)) == 22

o = []
w = o.append
w("; avmig_ops.s: written by gen-ops.py; do not edit. Assemble with -force_cpusubtype_ALL.")
w("\t.text")
w("\t.align 2")
w("\t.globl _mig_load")
w("_mig_load:")
w("\tli r0,-1")
w("\tmtspr 256,r0\t\t; VRSAVE: every register kept across a switch")
w("\tli r5,16")
w("\tli r6,32")
w("\tli r7,48")
w("\tli r8,64")
w("\tlvx v20,0,r3")
w("\tlvx v21,r5,r3")
w("\tlvx v22,r6,r3")
w("\tlvx v24,r8,r3")
w("\tmtvscr v24")
w("\tlvx v23,r7,r3\t\t; the poison, last")
w("\tblr")
w("")
w("\t.globl _mig_touch")
w("_mig_touch:")
w("\tvor v24,v24,v24")
w("\tblr")
w("")
w("\t.globl _mig_clobber")
w("_mig_clobber:\t\t; for the self test (-R): v21 lost, as a broken switch would lose it")
w("\tvxor v21,v21,v21")
w("\tblr")
for f in FORMS:
    ops = "v23,v20,v21,v22" if f in VA else "v23,v20,v21"
    w("")
    w("\t.globl _mig_op_%s" % f)
    w("\t.align 2")
    w("_mig_op_%s:" % f)
    w("\t%s %s" % (f, ops))
    w("\tli r5,16")
    w("\tli r6,32")
    w("\tli r7,48")
    w("\tli r8,64")
    w("\tstvx v23,0,r3")
    w("\tmfvscr v24")
    w("\tstvx v24,r5,r3")
    w("\tstvx v20,r6,r3")
    w("\tstvx v21,r7,r3")
    w("\tstvx v22,r8,r3")
    w("\tblr")
w("")
w("\t.data")
w("\t.align 2")
w("\t.globl _mig_ops")
w("_mig_ops:")
for f in FORMS:
    w("\t.long _mig_op_%s" % f)
w("\t.globl _mig_names")
w("_mig_names:")
for f in FORMS:
    w("\t.long L_n_%s" % f)
w("\t.cstring")
for f in FORMS:
    w("L_n_%s:" % f)
    w("\t.asciz \"%s\"" % f)
print("\n".join(o))
