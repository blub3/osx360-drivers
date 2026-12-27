; fastcopy-ppc.s: the inner loops of fastcopy.c, written by gen-kern.py (altivec/copybench); do not edit by
; hand. Darwin PowerPC, 32-bit ABI; 64-bit ld/std in a 32-bit process on a 64-bit processor, as Tiger's own
; commpage bcopy_64 does. Assemble with -force_cpusubtype_ALL. Every routine moves whole 128-byte blocks:
;   fc_X(char *d, const char *s, unsigned blocks, unsigned pf)   pf = touch distance in bytes (t and r only)
;   fc_s64(char *d, const char *unused, unsigned blocks, unsigned pattern32)
; Only volatile registers are used (r0, r2 to r12, CTR, CR0).
	.text

; fc_w32: lwz/stw, 128 bytes a loop; s at any alignment, d 4-aligned
	.align 5
	.globl _fc_w32
_fc_w32:
	cmpwi r5,0
	beqlr
	mtctr r5
1:	lwz r0,0(r4)
	lwz r2,4(r4)
	lwz r6,8(r4)
	lwz r7,12(r4)
	lwz r8,16(r4)
	lwz r9,20(r4)
	lwz r10,24(r4)
	lwz r11,28(r4)
	stw r0,0(r3)
	stw r2,4(r3)
	stw r6,8(r3)
	stw r7,12(r3)
	stw r8,16(r3)
	stw r9,20(r3)
	stw r10,24(r3)
	stw r11,28(r3)
	lwz r0,32(r4)
	lwz r2,36(r4)
	lwz r6,40(r4)
	lwz r7,44(r4)
	lwz r8,48(r4)
	lwz r9,52(r4)
	lwz r10,56(r4)
	lwz r11,60(r4)
	stw r0,32(r3)
	stw r2,36(r3)
	stw r6,40(r3)
	stw r7,44(r3)
	stw r8,48(r3)
	stw r9,52(r3)
	stw r10,56(r3)
	stw r11,60(r3)
	lwz r0,64(r4)
	lwz r2,68(r4)
	lwz r6,72(r4)
	lwz r7,76(r4)
	lwz r8,80(r4)
	lwz r9,84(r4)
	lwz r10,88(r4)
	lwz r11,92(r4)
	stw r0,64(r3)
	stw r2,68(r3)
	stw r6,72(r3)
	stw r7,76(r3)
	stw r8,80(r3)
	stw r9,84(r3)
	stw r10,88(r3)
	stw r11,92(r3)
	lwz r0,96(r4)
	lwz r2,100(r4)
	lwz r6,104(r4)
	lwz r7,108(r4)
	lwz r8,112(r4)
	lwz r9,116(r4)
	lwz r10,120(r4)
	lwz r11,124(r4)
	stw r0,96(r3)
	stw r2,100(r3)
	stw r6,104(r3)
	stw r7,108(r3)
	stw r8,112(r3)
	stw r9,116(r3)
	stw r10,120(r3)
	stw r11,124(r3)
	addi r4,r4,128
	addi r3,r3,128
	bdnz 1b
	blr

; fc_w32t: lwz/stw, 128 bytes a loop, dcbt s+pf and dcbtst d+pf; s at any alignment, d 4-aligned
	.align 5
	.globl _fc_w32t
_fc_w32t:
	cmpwi r5,0
	beqlr
	mtctr r5
1:	dcbt r4,r6
	dcbtst r3,r6
	lwz r0,0(r4)
	lwz r2,4(r4)
	lwz r5,8(r4)
	lwz r7,12(r4)
	lwz r8,16(r4)
	lwz r9,20(r4)
	lwz r10,24(r4)
	lwz r11,28(r4)
	stw r0,0(r3)
	stw r2,4(r3)
	stw r5,8(r3)
	stw r7,12(r3)
	stw r8,16(r3)
	stw r9,20(r3)
	stw r10,24(r3)
	stw r11,28(r3)
	lwz r0,32(r4)
	lwz r2,36(r4)
	lwz r5,40(r4)
	lwz r7,44(r4)
	lwz r8,48(r4)
	lwz r9,52(r4)
	lwz r10,56(r4)
	lwz r11,60(r4)
	stw r0,32(r3)
	stw r2,36(r3)
	stw r5,40(r3)
	stw r7,44(r3)
	stw r8,48(r3)
	stw r9,52(r3)
	stw r10,56(r3)
	stw r11,60(r3)
	lwz r0,64(r4)
	lwz r2,68(r4)
	lwz r5,72(r4)
	lwz r7,76(r4)
	lwz r8,80(r4)
	lwz r9,84(r4)
	lwz r10,88(r4)
	lwz r11,92(r4)
	stw r0,64(r3)
	stw r2,68(r3)
	stw r5,72(r3)
	stw r7,76(r3)
	stw r8,80(r3)
	stw r9,84(r3)
	stw r10,88(r3)
	stw r11,92(r3)
	lwz r0,96(r4)
	lwz r2,100(r4)
	lwz r5,104(r4)
	lwz r7,108(r4)
	lwz r8,112(r4)
	lwz r9,116(r4)
	lwz r10,120(r4)
	lwz r11,124(r4)
	stw r0,96(r3)
	stw r2,100(r3)
	stw r5,104(r3)
	stw r7,108(r3)
	stw r8,112(r3)
	stw r9,116(r3)
	stw r10,120(r3)
	stw r11,124(r3)
	addi r4,r4,128
	addi r3,r3,128
	bdnz 1b
	blr

; fc_w32r: lwz/stw, 128 bytes a loop, dcbt s+pf only; s at any alignment, d 4-aligned
	.align 5
	.globl _fc_w32r
_fc_w32r:
	cmpwi r5,0
	beqlr
	mtctr r5
1:	dcbt r4,r6
	lwz r0,0(r4)
	lwz r2,4(r4)
	lwz r5,8(r4)
	lwz r7,12(r4)
	lwz r8,16(r4)
	lwz r9,20(r4)
	lwz r10,24(r4)
	lwz r11,28(r4)
	stw r0,0(r3)
	stw r2,4(r3)
	stw r5,8(r3)
	stw r7,12(r3)
	stw r8,16(r3)
	stw r9,20(r3)
	stw r10,24(r3)
	stw r11,28(r3)
	lwz r0,32(r4)
	lwz r2,36(r4)
	lwz r5,40(r4)
	lwz r7,44(r4)
	lwz r8,48(r4)
	lwz r9,52(r4)
	lwz r10,56(r4)
	lwz r11,60(r4)
	stw r0,32(r3)
	stw r2,36(r3)
	stw r5,40(r3)
	stw r7,44(r3)
	stw r8,48(r3)
	stw r9,52(r3)
	stw r10,56(r3)
	stw r11,60(r3)
	lwz r0,64(r4)
	lwz r2,68(r4)
	lwz r5,72(r4)
	lwz r7,76(r4)
	lwz r8,80(r4)
	lwz r9,84(r4)
	lwz r10,88(r4)
	lwz r11,92(r4)
	stw r0,64(r3)
	stw r2,68(r3)
	stw r5,72(r3)
	stw r7,76(r3)
	stw r8,80(r3)
	stw r9,84(r3)
	stw r10,88(r3)
	stw r11,92(r3)
	lwz r0,96(r4)
	lwz r2,100(r4)
	lwz r5,104(r4)
	lwz r7,108(r4)
	lwz r8,112(r4)
	lwz r9,116(r4)
	lwz r10,120(r4)
	lwz r11,124(r4)
	stw r0,96(r3)
	stw r2,100(r3)
	stw r5,104(r3)
	stw r7,108(r3)
	stw r8,112(r3)
	stw r9,116(r3)
	stw r10,120(r3)
	stw r11,124(r3)
	addi r4,r4,128
	addi r3,r3,128
	bdnz 1b
	blr

; fc_d64: ld/std, 128 bytes a loop; s at any alignment, d 8-aligned
	.align 5
	.globl _fc_d64
_fc_d64:
	cmpwi r5,0
	beqlr
	mtctr r5
1:	ld r0,0(r4)
	ld r2,8(r4)
	ld r6,16(r4)
	ld r7,24(r4)
	ld r8,32(r4)
	ld r9,40(r4)
	ld r10,48(r4)
	ld r11,56(r4)
	std r0,0(r3)
	std r2,8(r3)
	std r6,16(r3)
	std r7,24(r3)
	std r8,32(r3)
	std r9,40(r3)
	std r10,48(r3)
	std r11,56(r3)
	ld r0,64(r4)
	ld r2,72(r4)
	ld r6,80(r4)
	ld r7,88(r4)
	ld r8,96(r4)
	ld r9,104(r4)
	ld r10,112(r4)
	ld r11,120(r4)
	std r0,64(r3)
	std r2,72(r3)
	std r6,80(r3)
	std r7,88(r3)
	std r8,96(r3)
	std r9,104(r3)
	std r10,112(r3)
	std r11,120(r3)
	addi r4,r4,128
	addi r3,r3,128
	bdnz 1b
	blr

; fc_d64t: ld/std, 128 bytes a loop, dcbt s+pf and dcbtst d+pf; s at any alignment, d 8-aligned
	.align 5
	.globl _fc_d64t
_fc_d64t:
	cmpwi r5,0
	beqlr
	mtctr r5
1:	dcbt r4,r6
	dcbtst r3,r6
	ld r0,0(r4)
	ld r2,8(r4)
	ld r5,16(r4)
	ld r7,24(r4)
	ld r8,32(r4)
	ld r9,40(r4)
	ld r10,48(r4)
	ld r11,56(r4)
	std r0,0(r3)
	std r2,8(r3)
	std r5,16(r3)
	std r7,24(r3)
	std r8,32(r3)
	std r9,40(r3)
	std r10,48(r3)
	std r11,56(r3)
	ld r0,64(r4)
	ld r2,72(r4)
	ld r5,80(r4)
	ld r7,88(r4)
	ld r8,96(r4)
	ld r9,104(r4)
	ld r10,112(r4)
	ld r11,120(r4)
	std r0,64(r3)
	std r2,72(r3)
	std r5,80(r3)
	std r7,88(r3)
	std r8,96(r3)
	std r9,104(r3)
	std r10,112(r3)
	std r11,120(r3)
	addi r4,r4,128
	addi r3,r3,128
	bdnz 1b
	blr

; fc_d64r: ld/std, 128 bytes a loop, dcbt s+pf only; s at any alignment, d 8-aligned
	.align 5
	.globl _fc_d64r
_fc_d64r:
	cmpwi r5,0
	beqlr
	mtctr r5
1:	dcbt r4,r6
	ld r0,0(r4)
	ld r2,8(r4)
	ld r5,16(r4)
	ld r7,24(r4)
	ld r8,32(r4)
	ld r9,40(r4)
	ld r10,48(r4)
	ld r11,56(r4)
	std r0,0(r3)
	std r2,8(r3)
	std r5,16(r3)
	std r7,24(r3)
	std r8,32(r3)
	std r9,40(r3)
	std r10,48(r3)
	std r11,56(r3)
	ld r0,64(r4)
	ld r2,72(r4)
	ld r5,80(r4)
	ld r7,88(r4)
	ld r8,96(r4)
	ld r9,104(r4)
	ld r10,112(r4)
	ld r11,120(r4)
	std r0,64(r3)
	std r2,72(r3)
	std r5,80(r3)
	std r7,88(r3)
	std r8,96(r3)
	std r9,104(r3)
	std r10,112(r3)
	std r11,120(r3)
	addi r4,r4,128
	addi r3,r3,128
	bdnz 1b
	blr

; fc_s64: std of a 64-bit pattern, 16 per block; d 8-aligned
	.align 5
	.globl _fc_s64
_fc_s64:
	cmpwi r5,0
	beqlr
	mtctr r5
	rldimi r6,r6,32,0
1:	std r6,0(r3)
	std r6,8(r3)
	std r6,16(r3)
	std r6,24(r3)
	std r6,32(r3)
	std r6,40(r3)
	std r6,48(r3)
	std r6,56(r3)
	std r6,64(r3)
	std r6,72(r3)
	std r6,80(r3)
	std r6,88(r3)
	std r6,96(r3)
	std r6,104(r3)
	std r6,112(r3)
	std r6,120(r3)
	addi r3,r3,128
	bdnz 1b
	blr
