; B0 (LOG.md, "B0: VRSAVE in user mode"): the two words of the probe, each
; alone in a stub (the word, then blr), so that a signal names its word and
; the program can print the words as they are in memory.
	.text
	.align	2
	.globl	_b0_mfvrsave
_b0_mfvrsave:
	mfspr	r3,256		; read VRSAVE
	blr
	.globl	_b0_mtvrsave
_b0_mtvrsave:
	mtspr	256,r3		; write VRSAVE
	blr
