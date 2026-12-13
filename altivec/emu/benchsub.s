; Small routines for emubench.c (AV-5, host part).
;
;   unsigned int eb_vrsave(unsigned int v)   sets VRSAVE, returns the old value
;   void eb_setall(const unsigned int *p)    v0 to v31 and VSCR from p: 33
;                                            quadwords, 16-byte aligned, VSCR
;                                            in word 3 of the last
	.text
	.align 4
	.globl _eb_vrsave
_eb_vrsave:
	mfspr	r4,256
	mtspr	256,r3
	mr	r3,r4
	blr

	.globl _eb_setall
_eb_setall:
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
