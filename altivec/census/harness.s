/*
 * cs_probe(struct cs_ctx *ctx, const unsigned int *stub): runs one probed
 * word (the stub is the word, then blr). DESIGN.md, section 2, step 4.
 * Built with the C preprocessor (-x assembler-with-cpp); CS_KERNEL for the
 * kext. Offsets of struct cs_ctx: census.h.
 *
 * After the word, every register the caller needs is put back from the save
 * area at a fixed address (_cs_save), not from a register: the word may be
 * decoded as something else on the Xenon and change a GPR.
 *
 * Phase A (ctx->phase 0) runs no vector instruction but the probed word.
 * Phase B (1) loads VSCR and v3..v6, and stores v3 and VSCR after the word.
 *
 * Kernel: MSR[VEC] is set before the word and read back; if it is not set,
 * the word is not run (ctx->skipped 1). After the word it is set again: the
 * kernel returns from a trap with VEC off (hw_exception.s, chkfac).
 * Twin: VRSAVE is all ones while vector registers are live, so a context
 * switch keeps them (the kernel saves by VRSAVE).
 */

#define VEC_HI 0x0200

	.data
	.align	4
_cs_save:				/* 0 lr, 4 cr, 8 r1, 12 r2, 16..91 r13-r31, 92 ctx, 96 vrsave */
	.space	128

	.text
	.align	4
	.globl	_cs_probe
_cs_probe:
	lis	r11,ha16(_cs_save)
	la	r11,lo16(_cs_save)(r11)
	mflr	r0
	stw	r0,0(r11)
	mfcr	r0
	stw	r0,4(r11)
	stw	r1,8(r11)
	stw	r2,12(r11)
	stmw	r13,16(r11)
	stw	r3,92(r11)
	mtctr	r4
	li	r0,0
	stw	r0,0x24(r3)
#ifdef CS_KERNEL
	mfmsr	r12
	oris	r12,r12,VEC_HI
	mtmsr	r12
	isync
	mfmsr	r12
	stw	r12,0x18(r3)
	andis.	r0,r12,VEC_HI
	bne+	Lvecok
	li	r0,1
	stw	r0,0x24(r3)
	b	Lout
Lvecok:
#else
	mfspr	r12,256
	stw	r12,96(r11)
	li	r12,-1
	mtspr	256,r12
#endif
	lwz	r0,0x14(r3)
	cmpwi	r0,0
	beq	Lnoin
	li	r0,0x30
	lvx	v0,r3,r0
	mtvscr	v0
	li	r0,0x40
	lvx	v3,r3,r0
	li	r0,0x50
	lvx	v4,r3,r0
	li	r0,0x60
	lvx	v5,r3,r0
	li	r0,0x70
	lvx	v6,r3,r0
Lnoin:
	li	r12,0
	mtcrf	0xFF,r12
	lwz	r2,0x04(r3)
	lwz	r4,0x08(r3)
	lwz	r5,0x0C(r3)
	lwz	r6,0x10(r3)
	lwz	r0,0x00(r3)
	bctrl				/* the probed word, then blr; after a trap the hook moved SRR0 to the blr */
	mfcr	r12
	lis	r11,ha16(_cs_save)
	la	r11,lo16(_cs_save)(r11)
	lwz	r1,8(r11)
	lwz	r2,12(r11)
	lmw	r13,16(r11)
	lwz	r3,92(r11)
	stw	r12,0x20(r3)
#ifdef CS_KERNEL
	mfmsr	r12
	stw	r12,0x1C(r3)
	oris	r12,r12,VEC_HI
	mtmsr	r12
	isync
#endif
	lwz	r0,0x14(r3)
	cmpwi	r0,0
	beq	Lnoout
	li	r0,0x80
	stvx	v3,r3,r0
	mfvscr	v0
	li	r0,0x90
	stvx	v0,r3,r0
Lnoout:
#ifndef CS_KERNEL
	lwz	r12,96(r11)
	mtspr	256,r12
#endif
Lout:
	lwz	r0,4(r11)
	mtcrf	0xFF,r0
	lwz	r0,0(r11)
	mtlr	r0
	blr
