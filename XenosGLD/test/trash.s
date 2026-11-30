; trash.s
; XenosGLD test: fills every volatile register an argument can be in with junk. In the test builds the
; GLD calls it after logging, so a register the stubs do not restore is seen.

.globl _xenos_gld_trash
.text
.align 2
_xenos_gld_trash:
    li r0,-1
    stw r0,-16(r1)
    stw r0,-12(r1)
    lfd f0,-16(r1)
    lfd f1,-16(r1)
    lfd f2,-16(r1)
    lfd f3,-16(r1)
    lfd f4,-16(r1)
    lfd f5,-16(r1)
    lfd f6,-16(r1)
    lfd f7,-16(r1)
    lfd f8,-16(r1)
    lfd f9,-16(r1)
    lfd f10,-16(r1)
    lfd f11,-16(r1)
    lfd f12,-16(r1)
    lfd f13,-16(r1)
    vspltisw v0,-7
    vspltisw v1,-7
    vspltisw v2,-7
    vspltisw v3,-7
    vspltisw v4,-7
    vspltisw v5,-7
    vspltisw v6,-7
    vspltisw v7,-7
    vspltisw v8,-7
    vspltisw v9,-7
    vspltisw v10,-7
    vspltisw v11,-7
    vspltisw v12,-7
    vspltisw v13,-7
    li r3,-1
    li r4,-1
    li r5,-1
    li r6,-1
    li r7,-1
    li r8,-1
    li r9,-1
    li r10,-1
    li r11,-1
    li r12,-1
    mtctr r0
    blr
