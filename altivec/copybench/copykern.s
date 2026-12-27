; copykern.s: written by gen-kern.py (altivec/copybench); do not edit by hand.
	.text

; k_w32(d, s, blocks): lwz/stw, 128 bytes a loop; s at any alignment, d 8-aligned
	.align 5
	.globl _k_w32
_k_w32:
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

; k_w32t(d, s, blocks, pf in r6): lwz/stw, 128 bytes a loop, dcbt s+pf and dcbtst d+pf; s at any alignment, d 8-aligned
	.align 5
	.globl _k_w32t
_k_w32t:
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

; k_d64(d, s, blocks): ld/std, 128 bytes a loop; s at any alignment, d 8-aligned
	.align 5
	.globl _k_d64
_k_d64:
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

; k_d64t(d, s, blocks, pf in r6): ld/std, 128 bytes a loop, dcbt s+pf and dcbtst d+pf; s at any alignment, d 8-aligned
	.align 5
	.globl _k_d64t
_k_d64t:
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

; k_d64s(d, s_down8, blocks, L in r6): aligned ld, sld/srd/or, std; d 8-aligned
	.align 5
	.globl _k_d64s
_k_d64s:
	cmpwi r5,0
	beqlr
	mtctr r5
	subfic r5,r6,64
	ld r8,0(r4)
1:	ld r9,8(r4)
	ld r10,16(r4)
	ld r11,24(r4)
	ld r12,32(r4)
	srd r0,r9,r5
	sld r8,r8,r6
	or r8,r8,r0
	std r8,0(r3)
	srd r2,r10,r5
	sld r9,r9,r6
	or r9,r9,r2
	std r9,8(r3)
	srd r0,r11,r5
	sld r10,r10,r6
	or r10,r10,r0
	std r10,16(r3)
	srd r2,r12,r5
	sld r11,r11,r6
	or r11,r11,r2
	std r11,24(r3)
	mr r8,r12
	ld r9,40(r4)
	ld r10,48(r4)
	ld r11,56(r4)
	ld r12,64(r4)
	srd r0,r9,r5
	sld r8,r8,r6
	or r8,r8,r0
	std r8,32(r3)
	srd r2,r10,r5
	sld r9,r9,r6
	or r9,r9,r2
	std r9,40(r3)
	srd r0,r11,r5
	sld r10,r10,r6
	or r10,r10,r0
	std r10,48(r3)
	srd r2,r12,r5
	sld r11,r11,r6
	or r11,r11,r2
	std r11,56(r3)
	mr r8,r12
	ld r9,72(r4)
	ld r10,80(r4)
	ld r11,88(r4)
	ld r12,96(r4)
	srd r0,r9,r5
	sld r8,r8,r6
	or r8,r8,r0
	std r8,64(r3)
	srd r2,r10,r5
	sld r9,r9,r6
	or r9,r9,r2
	std r9,72(r3)
	srd r0,r11,r5
	sld r10,r10,r6
	or r10,r10,r0
	std r10,80(r3)
	srd r2,r12,r5
	sld r11,r11,r6
	or r11,r11,r2
	std r11,88(r3)
	mr r8,r12
	ld r9,104(r4)
	ld r10,112(r4)
	ld r11,120(r4)
	ld r12,128(r4)
	srd r0,r9,r5
	sld r8,r8,r6
	or r8,r8,r0
	std r8,96(r3)
	srd r2,r10,r5
	sld r9,r9,r6
	or r9,r9,r2
	std r9,104(r3)
	srd r0,r11,r5
	sld r10,r10,r6
	or r10,r10,r0
	std r10,112(r3)
	srd r2,r12,r5
	sld r11,r11,r6
	or r11,r11,r2
	std r11,120(r3)
	mr r8,r12
	addi r4,r4,128
	addi r3,r3,128
	bdnz 1b
	blr

; k_d64st(d, s_down8, blocks, L in r6, pf in r7): aligned ld, sld/srd/or, std; d 8-aligned
	.align 5
	.globl _k_d64st
_k_d64st:
	cmpwi r5,0
	beqlr
	mtctr r5
	subfic r5,r6,64
	ld r8,0(r4)
1:	dcbt r4,r7
	dcbtst r3,r7
	ld r9,8(r4)
	ld r10,16(r4)
	ld r11,24(r4)
	ld r12,32(r4)
	srd r0,r9,r5
	sld r8,r8,r6
	or r8,r8,r0
	std r8,0(r3)
	srd r2,r10,r5
	sld r9,r9,r6
	or r9,r9,r2
	std r9,8(r3)
	srd r0,r11,r5
	sld r10,r10,r6
	or r10,r10,r0
	std r10,16(r3)
	srd r2,r12,r5
	sld r11,r11,r6
	or r11,r11,r2
	std r11,24(r3)
	mr r8,r12
	ld r9,40(r4)
	ld r10,48(r4)
	ld r11,56(r4)
	ld r12,64(r4)
	srd r0,r9,r5
	sld r8,r8,r6
	or r8,r8,r0
	std r8,32(r3)
	srd r2,r10,r5
	sld r9,r9,r6
	or r9,r9,r2
	std r9,40(r3)
	srd r0,r11,r5
	sld r10,r10,r6
	or r10,r10,r0
	std r10,48(r3)
	srd r2,r12,r5
	sld r11,r11,r6
	or r11,r11,r2
	std r11,56(r3)
	mr r8,r12
	ld r9,72(r4)
	ld r10,80(r4)
	ld r11,88(r4)
	ld r12,96(r4)
	srd r0,r9,r5
	sld r8,r8,r6
	or r8,r8,r0
	std r8,64(r3)
	srd r2,r10,r5
	sld r9,r9,r6
	or r9,r9,r2
	std r9,72(r3)
	srd r0,r11,r5
	sld r10,r10,r6
	or r10,r10,r0
	std r10,80(r3)
	srd r2,r12,r5
	sld r11,r11,r6
	or r11,r11,r2
	std r11,88(r3)
	mr r8,r12
	ld r9,104(r4)
	ld r10,112(r4)
	ld r11,120(r4)
	ld r12,128(r4)
	srd r0,r9,r5
	sld r8,r8,r6
	or r8,r8,r0
	std r8,96(r3)
	srd r2,r10,r5
	sld r9,r9,r6
	or r9,r9,r2
	std r9,104(r3)
	srd r0,r11,r5
	sld r10,r10,r6
	or r10,r10,r0
	std r10,112(r3)
	srd r2,r12,r5
	sld r11,r11,r6
	or r11,r11,r2
	std r11,120(r3)
	mr r8,r12
	addi r4,r4,128
	addi r3,r3,128
	bdnz 1b
	blr

; k_vxa(d, s, blocks): lvx/stvx, 128 bytes a loop; s and d 16-aligned
	.align 5
	.globl _k_vxa
_k_vxa:
	cmpwi r5,0
	beqlr
	mtctr r5
	mfspr r12,256
	stw r12,-8(r1)
	li r12,-1
	mtspr 256,r12
	li r7,16
	li r8,32
	li r9,48
	li r10,64
	li r11,80
	li r0,96
	li r2,112
1:	lvx v0,0,r4
	lvx v1,r4,r7
	lvx v2,r4,r8
	lvx v3,r4,r9
	lvx v4,r4,r10
	lvx v5,r4,r11
	lvx v6,r4,r0
	lvx v7,r4,r2
	stvx v0,0,r3
	stvx v1,r3,r7
	stvx v2,r3,r8
	stvx v3,r3,r9
	stvx v4,r3,r10
	stvx v5,r3,r11
	stvx v6,r3,r0
	stvx v7,r3,r2
	addi r4,r4,128
	addi r3,r3,128
	bdnz 1b
	lwz r12,-8(r1)
	mtspr 256,r12
	blr

; k_vxat(d, s, blocks, pf in r6): lvx/stvx, 128 bytes a loop; s and d 16-aligned
	.align 5
	.globl _k_vxat
_k_vxat:
	cmpwi r5,0
	beqlr
	mtctr r5
	mfspr r12,256
	stw r12,-8(r1)
	li r12,-1
	mtspr 256,r12
	li r7,16
	li r8,32
	li r9,48
	li r10,64
	li r11,80
	li r0,96
	li r2,112
1:	dcbt r4,r6
	dcbtst r3,r6
	lvx v0,0,r4
	lvx v1,r4,r7
	lvx v2,r4,r8
	lvx v3,r4,r9
	lvx v4,r4,r10
	lvx v5,r4,r11
	lvx v6,r4,r0
	lvx v7,r4,r2
	stvx v0,0,r3
	stvx v1,r3,r7
	stvx v2,r3,r8
	stvx v3,r3,r9
	stvx v4,r3,r10
	stvx v5,r3,r11
	stvx v6,r3,r0
	stvx v7,r3,r2
	addi r4,r4,128
	addi r3,r3,128
	bdnz 1b
	lwz r12,-8(r1)
	mtspr 256,r12
	blr

; k_vxu(d, s, blocks): lvsl, lvx, vperm, stvx; s not 16-aligned, d 16-aligned
	.align 5
	.globl _k_vxu
_k_vxu:
	cmpwi r5,0
	beqlr
	mtctr r5
	mfspr r12,256
	stw r12,-8(r1)
	li r12,-1
	mtspr 256,r12
	lvsl v8,0,r4
	rlwinm r4,r4,0,0,27
	lvx v9,0,r4
	li r7,16
	li r8,32
	li r9,48
	li r10,64
	li r11,80
	li r0,96
	li r2,112
	li r5,128
1:	lvx v0,r4,r7
	lvx v1,r4,r8
	lvx v2,r4,r9
	lvx v3,r4,r10
	lvx v4,r4,r11
	lvx v5,r4,r0
	lvx v6,r4,r2
	lvx v7,r4,r5
	vperm v10,v9,v0,v8
	vperm v11,v0,v1,v8
	vperm v12,v1,v2,v8
	vperm v13,v2,v3,v8
	vperm v14,v3,v4,v8
	vperm v15,v4,v5,v8
	vperm v16,v5,v6,v8
	vperm v17,v6,v7,v8
	stvx v10,0,r3
	stvx v11,r3,r7
	stvx v12,r3,r8
	stvx v13,r3,r9
	stvx v14,r3,r10
	stvx v15,r3,r11
	stvx v16,r3,r0
	stvx v17,r3,r2
	vor v9,v7,v7
	addi r4,r4,128
	addi r3,r3,128
	bdnz 1b
	lwz r12,-8(r1)
	mtspr 256,r12
	blr

; k_vxut(d, s, blocks, pf in r6): lvsl, lvx, vperm, stvx; s not 16-aligned, d 16-aligned
	.align 5
	.globl _k_vxut
_k_vxut:
	cmpwi r5,0
	beqlr
	mtctr r5
	mfspr r12,256
	stw r12,-8(r1)
	li r12,-1
	mtspr 256,r12
	lvsl v8,0,r4
	rlwinm r4,r4,0,0,27
	lvx v9,0,r4
	li r7,16
	li r8,32
	li r9,48
	li r10,64
	li r11,80
	li r0,96
	li r2,112
	li r5,128
1:	dcbt r4,r6
	dcbtst r3,r6
	lvx v0,r4,r7
	lvx v1,r4,r8
	lvx v2,r4,r9
	lvx v3,r4,r10
	lvx v4,r4,r11
	lvx v5,r4,r0
	lvx v6,r4,r2
	lvx v7,r4,r5
	vperm v10,v9,v0,v8
	vperm v11,v0,v1,v8
	vperm v12,v1,v2,v8
	vperm v13,v2,v3,v8
	vperm v14,v3,v4,v8
	vperm v15,v4,v5,v8
	vperm v16,v5,v6,v8
	vperm v17,v6,v7,v8
	stvx v10,0,r3
	stvx v11,r3,r7
	stvx v12,r3,r8
	stvx v13,r3,r9
	stvx v14,r3,r10
	stvx v15,r3,r11
	stvx v16,r3,r0
	stvx v17,r3,r2
	vor v9,v7,v7
	addi r4,r4,128
	addi r3,r3,128
	bdnz 1b
	lwz r12,-8(r1)
	mtspr 256,r12
	blr

; k_s32(d, -, blocks, pattern32 in r6): stw, 32 per block; d 8-aligned
	.align 5
	.globl _k_s32
_k_s32:
	cmpwi r5,0
	beqlr
	mtctr r5
1:	stw r6,0(r3)
	stw r6,4(r3)
	stw r6,8(r3)
	stw r6,12(r3)
	stw r6,16(r3)
	stw r6,20(r3)
	stw r6,24(r3)
	stw r6,28(r3)
	stw r6,32(r3)
	stw r6,36(r3)
	stw r6,40(r3)
	stw r6,44(r3)
	stw r6,48(r3)
	stw r6,52(r3)
	stw r6,56(r3)
	stw r6,60(r3)
	stw r6,64(r3)
	stw r6,68(r3)
	stw r6,72(r3)
	stw r6,76(r3)
	stw r6,80(r3)
	stw r6,84(r3)
	stw r6,88(r3)
	stw r6,92(r3)
	stw r6,96(r3)
	stw r6,100(r3)
	stw r6,104(r3)
	stw r6,108(r3)
	stw r6,112(r3)
	stw r6,116(r3)
	stw r6,120(r3)
	stw r6,124(r3)
	addi r3,r3,128
	bdnz 1b
	blr

; k_s64(d, -, blocks, pattern32 in r6): std, 16 per block; d 8-aligned
	.align 5
	.globl _k_s64
_k_s64:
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

; k_s64t(d, -, blocks, pattern32 in r6, pf in r7): std, 16 per block; d 8-aligned
	.align 5
	.globl _k_s64t
_k_s64t:
	cmpwi r5,0
	beqlr
	mtctr r5
	rldimi r6,r6,32,0
1:	dcbtst r3,r7
	std r6,0(r3)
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

; k_vs(d, -, blocks, -, pattern16 address in r7): stvx, 8 per block; d 16-aligned
	.align 5
	.globl _k_vs
_k_vs:
	cmpwi r5,0
	beqlr
	mtctr r5
	mfspr r12,256
	stw r12,-8(r1)
	li r12,-1
	mtspr 256,r12
	lvx v0,0,r7
	li r7,16
	li r8,32
	li r9,48
	li r10,64
	li r11,80
	li r0,96
	li r2,112
1:	stvx v0,0,r3
	stvx v0,r3,r7
	stvx v0,r3,r8
	stvx v0,r3,r9
	stvx v0,r3,r10
	stvx v0,r3,r11
	stvx v0,r3,r0
	stvx v0,r3,r2
	addi r3,r3,128
	bdnz 1b
	lwz r12,-8(r1)
	mtspr 256,r12
	blr

; k_vst(d, -, blocks, -, pattern16 address in r7, pf in r6): stvx, 8 per block; d 16-aligned
	.align 5
	.globl _k_vst
_k_vst:
	cmpwi r5,0
	beqlr
	mtctr r5
	mfspr r12,256
	stw r12,-8(r1)
	li r12,-1
	mtspr 256,r12
	lvx v0,0,r7
	li r7,16
	li r8,32
	li r9,48
	li r10,64
	li r11,80
	li r0,96
	li r2,112
1:	dcbtst r3,r6
	stvx v0,0,r3
	stvx v0,r3,r7
	stvx v0,r3,r8
	stvx v0,r3,r9
	stvx v0,r3,r10
	stvx v0,r3,r11
	stvx v0,r3,r0
	stvx v0,r3,r2
	addi r3,r3,128
	bdnz 1b
	lwz r12,-8(r1)
	mtspr 256,r12
	blr
