! Hooks for horizontal mode (see yoko.c). Each replaces the first 12 bytes of a game routine; the tramp_* stubs
! replay those (position-independent) instructions and continue in the original.
	.section .shim.text
	.align 2
	.global _projA_hook, _projB_hook, _dma_hook
_projA_hook:
	sts.l	pr, @-r15
	mov.l	r6, @-r15
	mov.l	r5, @-r15
	bsr	tramp_A
	nop
	mov.l	@r15+, r5
	mov.l	@r15+, r4
	cmp/eq	#-1, r0
	bt	1f
	mov.l	r0, @-r15
	mov	#7, r6
	mov	#6, r7
	mov	#5, r1
	mov.l	r1, @-r15
	mov.l	k_turn, r1
	jsr	@r1
	nop
	add	#4, r15
	mov.l	@r15+, r0
1:	lds.l	@r15+, pr
	rts
	nop
tramp_A:
	fmov	fr13, @-r15
	fmov	fr12, @-r15
	mov	#0, r0
	add	#28, r6
	fmov	fr4, fr8
	fmov	fr5, fr9
	mov.l	k_backA, r1
	jmp	@r1
	nop

_projB_hook:
	sts.l	pr, @-r15
	mov.l	r6, @-r15
	mov.l	r5, @-r15
	bsr	tramp_B
	nop
	mov.l	@r15+, r5
	mov.l	@r15+, r4
	cmp/eq	#-1, r0
	bt	1f
	mov.l	r0, @-r15
	mov	#6, r6
	mov	#5, r7
	mov	#4, r1
	mov.l	r1, @-r15
	mov.l	k_turn, r1
	jsr	@r1
	nop
	add	#4, r15
	mov.l	@r15+, r0
1:	lds.l	@r15+, pr
	rts
	nop
tramp_B:
	fmov	fr13, @-r15
	fmov	fr12, @-r15
	mov	#0, r0
	add	#24, r6
	fmov	fr4, fr8
	fmov	fr5, fr9
	mov.l	k_backB, r1
	jmp	@r1
	nop

_dma_hook:
	sts.l	pr, @-r15
	mov.l	r4, @-r15
	mov.l	k_pre, r1
	jsr	@r1
	nop
	mov.l	@r15+, r4
	lds.l	@r15+, pr
	mov.l	r14, @-r15
	mov	r4, r14
	mov.l	r13, @-r15
	mov.l	r12, @-r15
	mov.l	r11, @-r15
	mov	#0, r11
	mov.l	k_backD, r1
	jmp	@r1
	nop
	.align 2
k_turn:	.long _turn_records
k_pre:	.long _ta_dma_pre
k_backA: .long 0x8c02c71c
k_retA:	.long 0x8c02d01c
k_retB:	.long 0x8c02d8d8
k_backB: .long 0x8c02d1a0
k_backD: .long 0x8c03998c
