#!/bin/sh
# gld_slot_stubs.sh: prints gld_slot_stubs.s, the dispatch-slot stubs of xenos_gld_slots.c (G-01), for make-gld.sh:
#   sh gld_slot_stubs.sh CONTEXTS SLOTS > gld_slot_stubs.s      (XGS_CONTEXTS and XGS_SLOTS of xenos_gld_slots.h)
# Stub n (context n / SLOTS, slot n % SLOTS) puts n in r12 and joins L_slot, which saves r3 to r11 and f1 to f13 (as
# gld_stubs.s does), has xenos_gld_slot_enter count the call and return the stock function, restores the registers and
# jumps there. The caller's stack pointer and return address are unchanged, so arguments on the stack and results pass
# through. The table _xenos_gld_slot_stub_table holds the stubs' addresses in order.
contexts=${1:?contexts}; slots=${2:?slots}
cat <<'EOF'
; gld_slot_stubs.s, made by gld_slot_stubs.sh (do not edit)
.set FRAME, 208
.text
.align 2
L_slot:
    mflr r0
    stw r0,8(r1)
    stwu r1,-FRAME(r1)
    stw r3,64(r1)
    stw r4,68(r1)
    stw r5,72(r1)
    stw r6,76(r1)
    stw r7,80(r1)
    stw r8,84(r1)
    stw r9,88(r1)
    stw r10,92(r1)
    stw r11,96(r1)
    stfd f1,104(r1)
    stfd f2,112(r1)
    stfd f3,120(r1)
    stfd f4,128(r1)
    stfd f5,136(r1)
    stfd f6,144(r1)
    stfd f7,152(r1)
    stfd f8,160(r1)
    stfd f9,168(r1)
    stfd f10,176(r1)
    stfd f11,184(r1)
    stfd f12,192(r1)
    stfd f13,200(r1)
    mr r3,r12
    bl _xenos_gld_slot_enter
    mtctr r3
    lfd f1,104(r1)
    lfd f2,112(r1)
    lfd f3,120(r1)
    lfd f4,128(r1)
    lfd f5,136(r1)
    lfd f6,144(r1)
    lfd f7,152(r1)
    lfd f8,160(r1)
    lfd f9,168(r1)
    lfd f10,176(r1)
    lfd f11,184(r1)
    lfd f12,192(r1)
    lfd f13,200(r1)
    lwz r3,64(r1)
    lwz r4,68(r1)
    lwz r5,72(r1)
    lwz r6,76(r1)
    lwz r7,80(r1)
    lwz r8,84(r1)
    lwz r9,88(r1)
    lwz r10,92(r1)
    lwz r11,96(r1)
    addi r1,r1,FRAME
    lwz r0,8(r1)
    mtlr r0
    bctr
EOF
awk -v n=$((contexts * slots)) 'BEGIN {
  for (i = 0; i < n; i++) printf "L_s%d:\n    li r12,%d\n    b L_slot\n", i, i
  print ".data"
  print ".align 2"
  print ".globl _xenos_gld_slot_stub_table"
  print "_xenos_gld_slot_stub_table:"
  for (i = 0; i < n; i++) printf "    .long L_s%d\n", i
}'
