; B0b (LOG.md, "B0b, VRSAVE timed"): the write, the read back and the
; timebase reads as consecutive instructions in one stub, so that nothing
; is called and no system call can run between them. Only an interrupt or
; a fault of the words themselves can. r3 = the pattern, r4 = a 24-byte
; record: pattern, tb0, tb1, value read, tb2, the value r7 held before.
; r7 is set to a sentinel first, so a read that does not write rD shows.
	.text
	.align	5
	.globl	_b0b_probe
_b0b_probe:
	stw	r3,0(r4)	; touch the record (its line and page are in)
	lis	r7,0x1357
	ori	r7,r7,0x9BDF	; sentinel 0x13579BDF
	stw	r7,20(r4)
	mftb	r5
	mtspr	256,r3		; write VRSAVE
	mftb	r6
	mfspr	r7,256		; read it back
	mftb	r8
	stw	r5,4(r4)
	stw	r6,8(r4)
	stw	r7,12(r4)
	stw	r8,16(r4)
	blr

; The control: the same stub with mr in place of mtspr and mfspr.
	.align	5
	.globl	_b0b_ctrl
_b0b_ctrl:
	stw	r3,0(r4)
	lis	r7,0x1357
	ori	r7,r7,0x9BDF
	stw	r7,20(r4)
	mftb	r5
	mr	r9,r3		; in place of mtspr 256,r3
	mftb	r6
	mr	r7,r9		; in place of mfspr r7,256
	mftb	r8
	stw	r5,4(r4)
	stw	r6,8(r4)
	stw	r7,12(r4)
	stw	r8,16(r4)
	blr

; The timebase (lower word), and VRSAVE alone, for the start and the restore.
	.align	2
	.globl	_b0b_tb
_b0b_tb:
	mftb	r3
	blr
	.globl	_b0b_mfvrsave
_b0b_mfvrsave:
	mfspr	r3,256
	blr
	.globl	_b0b_mtvrsave
_b0b_mtvrsave:
	mtspr	256,r3
	blr
