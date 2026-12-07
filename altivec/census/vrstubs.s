; G14 (LOG.md, "G14, VRSAVE in supervisor mode"): the two words, each alone
; in a stub (the word, then blr), so that an armed trap names its word.
; cs_vr_r is called with a sentinel in r3: a read that the census catches
; (SRR0 + 4) returns the sentinel.
	.text
	.align	2
	.globl	_cs_vr_w
_cs_vr_w:
	mtspr	256,r3
	blr
	.globl	_cs_vr_r
_cs_vr_r:
	mfspr	r3,256
	blr
