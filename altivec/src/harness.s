; harness.s: runs one stub with inputs from memory and stores what it left.
; Mac OS X PowerPC assembler syntax. Offsets match struct av_ctx in avtest.c.
;
; Everything between loading the inputs and storing the results happens here,
; with no call into a library, so no library code can change a vector
; register on the way.

	.text
	.align 2

; void av_run(struct av_ctx *ctx, const unsigned int *stub)
;
;   in:  v4 = ctx.a   v5 = ctx.b   v6 = ctx.c   v3 = ctx.d_in
;        VSCR = ctx.vscr_in   CR = ctx.cr_in   r6 = ctx.ra   r7 = ctx.rb
;        r0 = 0x5A5A0000 (a value that is no address, for forms with rA = 0)
;   out: ctx.cr_out, ctx.ra_out, ctx.rb_out, ctx.vscr_out,
;        ctx.d_out = v3, ctx.a_out = v4, ctx.b_out = v5, ctx.c_out = v6
;   then VSCR = ctx.vscr_restore
;
; VRSAVE is all ones from the first load to the last store. Mac OS X keeps a
; vector register across a context switch only if its VRSAVE bit is set; a
; register without the bit comes back as 0x7FFFDEAD (seen on the G5,
; LOG.md). The caller's VRSAVE cannot be relied on: after a siglongjmp out of
; a signal handler it is 0x00000FFF (measured on the G5).
	.globl _av_run
_av_run:
	mflr	r0
	stw	r0,8(r1)
	mfcr	r12
	stw	r12,4(r1)
	stw	r31,-4(r1)
	mfspr	r11,256
	stw	r11,-8(r1)
	stwu	r1,-80(r1)
	li	r5,-1
	mtspr	256,r5
	mr	r31,r3
	li	r5,0x40
	lvx	v10,r5,r31
	mtvscr	v10
	li	r5,0x00
	lvx	v4,r5,r31
	li	r5,0x10
	lvx	v5,r5,r31
	li	r5,0x20
	lvx	v6,r5,r31
	li	r5,0x30
	lvx	v3,r5,r31
	lwz	r5,0xA8(r31)
	mtcrf	0xFF,r5
	lwz	r6,0xA0(r31)
	lwz	r7,0xA4(r31)
	mtctr	r4
	lis	r0,0x5A5A
	bctrl
	mfcr	r5
	stw	r5,0xAC(r31)
	stw	r6,0xB0(r31)
	stw	r7,0xB4(r31)
	mfvscr	v10
	li	r5,0x60
	stvx	v10,r5,r31
	li	r5,0x50
	stvx	v3,r5,r31
	li	r5,0x70
	stvx	v4,r5,r31
	li	r5,0x80
	stvx	v5,r5,r31
	li	r5,0x90
	stvx	v6,r5,r31
	li	r5,0xC0
	lvx	v10,r5,r31
	mtvscr	v10
	addi	r1,r1,80
	lwz	r11,-8(r1)
	mtspr	256,r11
	lwz	r31,-4(r1)
	lwz	r12,4(r1)
	mtcrf	0xFF,r12
	lwz	r0,8(r1)
	mtlr	r0
	blr
	.globl _av_run_end
_av_run_end:

; The instructions the harness itself needs, each in a routine of its own,
; so that the program can say which of them the processor refuses.

; unsigned int av_pre_mfvrsave(void)
	.globl _av_pre_mfvrsave
_av_pre_mfvrsave:
	mfspr	r3,256
	blr

; void av_pre_mtvrsave(unsigned int value)
	.globl _av_pre_mtvrsave
_av_pre_mtvrsave:
	mtspr	256,r3
	blr

; void av_pre_lvx(const void *p)
	.globl _av_pre_lvx
_av_pre_lvx:
	lvx	v3,0,r3
	blr

; void av_pre_stvx(void *p)
	.globl _av_pre_stvx
_av_pre_stvx:
	stvx	v3,0,r3
	blr

; void av_pre_copy(const void *from, void *to)
	.globl _av_pre_copy
_av_pre_copy:
	lvx	v3,0,r3
	stvx	v3,0,r4
	blr

; void av_pre_mfvscr(void)
	.globl _av_pre_mfvscr
_av_pre_mfvscr:
	mfvscr	v3
	blr

; void av_pre_rdvscr(void *p)
	.globl _av_pre_rdvscr
_av_pre_rdvscr:
	mfvscr	v3
	stvx	v3,0,r3
	blr

; void av_pre_wrvscr(const void *p)
	.globl _av_pre_wrvscr
_av_pre_wrvscr:
	lvx	v3,0,r3
	mtvscr	v3
	blr

; AV-5, host part (LOG.md): puts an emulated state into the unit.
;   void av_pre_setall(const unsigned int *p)
; p: 33 quadwords, 16-byte aligned: v0 to v31, then VSCR in word 3 of the
; last. Measured on the G5 (Mac OS X 10.5.8): sigreturn does not load the
; vector registers from the signal context, so the SIGILL handler loads them
; here, into the live registers.
	.globl _av_pre_setall
_av_pre_setall:
	li	r4,512
	lvx	v0,r3,r4
	mtvscr	v0
	li	r4,0
	lvx	v0,r3,r4
	li	r4,16
	lvx	v1,r3,r4
	li	r4,32
	lvx	v2,r3,r4
	li	r4,48
	lvx	v3,r3,r4
	li	r4,64
	lvx	v4,r3,r4
	li	r4,80
	lvx	v5,r3,r4
	li	r4,96
	lvx	v6,r3,r4
	li	r4,112
	lvx	v7,r3,r4
	li	r4,128
	lvx	v8,r3,r4
	li	r4,144
	lvx	v9,r3,r4
	li	r4,160
	lvx	v10,r3,r4
	li	r4,176
	lvx	v11,r3,r4
	li	r4,192
	lvx	v12,r3,r4
	li	r4,208
	lvx	v13,r3,r4
	li	r4,224
	lvx	v14,r3,r4
	li	r4,240
	lvx	v15,r3,r4
	li	r4,256
	lvx	v16,r3,r4
	li	r4,272
	lvx	v17,r3,r4
	li	r4,288
	lvx	v18,r3,r4
	li	r4,304
	lvx	v19,r3,r4
	li	r4,320
	lvx	v20,r3,r4
	li	r4,336
	lvx	v21,r3,r4
	li	r4,352
	lvx	v22,r3,r4
	li	r4,368
	lvx	v23,r3,r4
	li	r4,384
	lvx	v24,r3,r4
	li	r4,400
	lvx	v25,r3,r4
	li	r4,416
	lvx	v26,r3,r4
	li	r4,432
	lvx	v27,r3,r4
	li	r4,448
	lvx	v28,r3,r4
	li	r4,464
	lvx	v29,r3,r4
	li	r4,480
	lvx	v30,r3,r4
	li	r4,496
	lvx	v31,r3,r4
	blr
; A stub whose word is no instruction: the all-zero word.
	.globl _av_self_illegal
_av_self_illegal:
	.long	0
	blr
