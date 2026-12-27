; avmig_ops.s: written by gen-ops.py; do not edit. Assemble with -force_cpusubtype_ALL.
	.text
	.align 2
	.globl _mig_load
_mig_load:
	li r0,-1
	mtspr 256,r0		; VRSAVE: every register kept across a switch
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	lvx v20,0,r3
	lvx v21,r5,r3
	lvx v22,r6,r3
	lvx v24,r8,r3
	mtvscr v24
	lvx v23,r7,r3		; the poison, last
	blr

	.globl _mig_touch
_mig_touch:
	vor v24,v24,v24
	blr

	.globl _mig_clobber
_mig_clobber:		; for the self test (-R): v21 lost, as a broken switch would lose it
	vxor v21,v21,v21
	blr

	.globl _mig_op_vmhaddshs
	.align 2
_mig_op_vmhaddshs:
	vmhaddshs v23,v20,v21,v22
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vmhraddshs
	.align 2
_mig_op_vmhraddshs:
	vmhraddshs v23,v20,v21,v22
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vmladduhm
	.align 2
_mig_op_vmladduhm:
	vmladduhm v23,v20,v21,v22
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vmsumubm
	.align 2
_mig_op_vmsumubm:
	vmsumubm v23,v20,v21,v22
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vmsummbm
	.align 2
_mig_op_vmsummbm:
	vmsummbm v23,v20,v21,v22
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vmsumuhm
	.align 2
_mig_op_vmsumuhm:
	vmsumuhm v23,v20,v21,v22
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vmsumuhs
	.align 2
_mig_op_vmsumuhs:
	vmsumuhs v23,v20,v21,v22
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vmsumshm
	.align 2
_mig_op_vmsumshm:
	vmsumshm v23,v20,v21,v22
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vmsumshs
	.align 2
_mig_op_vmsumshs:
	vmsumshs v23,v20,v21,v22
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vmuleub
	.align 2
_mig_op_vmuleub:
	vmuleub v23,v20,v21
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vmulesb
	.align 2
_mig_op_vmulesb:
	vmulesb v23,v20,v21
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vmuleuh
	.align 2
_mig_op_vmuleuh:
	vmuleuh v23,v20,v21
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vmulesh
	.align 2
_mig_op_vmulesh:
	vmulesh v23,v20,v21
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vmuloub
	.align 2
_mig_op_vmuloub:
	vmuloub v23,v20,v21
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vmulosb
	.align 2
_mig_op_vmulosb:
	vmulosb v23,v20,v21
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vmulouh
	.align 2
_mig_op_vmulouh:
	vmulouh v23,v20,v21
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vmulosh
	.align 2
_mig_op_vmulosh:
	vmulosh v23,v20,v21
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vsum4ubs
	.align 2
_mig_op_vsum4ubs:
	vsum4ubs v23,v20,v21
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vsum4sbs
	.align 2
_mig_op_vsum4sbs:
	vsum4sbs v23,v20,v21
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vsum4shs
	.align 2
_mig_op_vsum4shs:
	vsum4shs v23,v20,v21
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vsum2sws
	.align 2
_mig_op_vsum2sws:
	vsum2sws v23,v20,v21
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.globl _mig_op_vsumsws
	.align 2
_mig_op_vsumsws:
	vsumsws v23,v20,v21
	li r5,16
	li r6,32
	li r7,48
	li r8,64
	stvx v23,0,r3
	mfvscr v24
	stvx v24,r5,r3
	stvx v20,r6,r3
	stvx v21,r7,r3
	stvx v22,r8,r3
	blr

	.data
	.align 2
	.globl _mig_ops
_mig_ops:
	.long _mig_op_vmhaddshs
	.long _mig_op_vmhraddshs
	.long _mig_op_vmladduhm
	.long _mig_op_vmsumubm
	.long _mig_op_vmsummbm
	.long _mig_op_vmsumuhm
	.long _mig_op_vmsumuhs
	.long _mig_op_vmsumshm
	.long _mig_op_vmsumshs
	.long _mig_op_vmuleub
	.long _mig_op_vmulesb
	.long _mig_op_vmuleuh
	.long _mig_op_vmulesh
	.long _mig_op_vmuloub
	.long _mig_op_vmulosb
	.long _mig_op_vmulouh
	.long _mig_op_vmulosh
	.long _mig_op_vsum4ubs
	.long _mig_op_vsum4sbs
	.long _mig_op_vsum4shs
	.long _mig_op_vsum2sws
	.long _mig_op_vsumsws
	.globl _mig_names
_mig_names:
	.long L_n_vmhaddshs
	.long L_n_vmhraddshs
	.long L_n_vmladduhm
	.long L_n_vmsumubm
	.long L_n_vmsummbm
	.long L_n_vmsumuhm
	.long L_n_vmsumuhs
	.long L_n_vmsumshm
	.long L_n_vmsumshs
	.long L_n_vmuleub
	.long L_n_vmulesb
	.long L_n_vmuleuh
	.long L_n_vmulesh
	.long L_n_vmuloub
	.long L_n_vmulosb
	.long L_n_vmulouh
	.long L_n_vmulosh
	.long L_n_vsum4ubs
	.long L_n_vsum4sbs
	.long L_n_vsum4shs
	.long L_n_vsum2sws
	.long L_n_vsumsws
	.cstring
L_n_vmhaddshs:
	.asciz "vmhaddshs"
L_n_vmhraddshs:
	.asciz "vmhraddshs"
L_n_vmladduhm:
	.asciz "vmladduhm"
L_n_vmsumubm:
	.asciz "vmsumubm"
L_n_vmsummbm:
	.asciz "vmsummbm"
L_n_vmsumuhm:
	.asciz "vmsumuhm"
L_n_vmsumuhs:
	.asciz "vmsumuhs"
L_n_vmsumshm:
	.asciz "vmsumshm"
L_n_vmsumshs:
	.asciz "vmsumshs"
L_n_vmuleub:
	.asciz "vmuleub"
L_n_vmulesb:
	.asciz "vmulesb"
L_n_vmuleuh:
	.asciz "vmuleuh"
L_n_vmulesh:
	.asciz "vmulesh"
L_n_vmuloub:
	.asciz "vmuloub"
L_n_vmulosb:
	.asciz "vmulosb"
L_n_vmulouh:
	.asciz "vmulouh"
L_n_vmulosh:
	.asciz "vmulosh"
L_n_vsum4ubs:
	.asciz "vsum4ubs"
L_n_vsum4sbs:
	.asciz "vsum4sbs"
L_n_vsum4shs:
	.asciz "vsum4shs"
L_n_vsum2sws:
	.asciz "vsum2sws"
L_n_vsumsws:
	.asciz "vsumsws"
