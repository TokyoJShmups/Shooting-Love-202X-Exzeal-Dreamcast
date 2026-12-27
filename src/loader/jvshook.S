! Hook for the JVS library's per-frame update (0x8C113712): jvs_frame before and after the library's own update,
! so the stand-in values are what the game reads. _tramp replays the five pushes the patch displaced.
	.section .shim.text
	.global _jvs_hook
	.align 2
_jvs_hook:
	sts.l	pr, @-r15
	mov.l	k_fn, r0
	jsr	@r0
	nop
	bsr	_tramp
	nop
	mov.l	k_fn, r0
	jsr	@r0
	nop
	lds.l	@r15+, pr
	rts
	nop
_tramp:
	mov.l	r14, @-r15
	mov.l	r13, @-r15
	mov.l	r12, @-r15
	mov.l	r11, @-r15
	mov.l	r10, @-r15
	mov.l	k_back, r0
	jmp	@r0
	nop
	.align 2
k_fn:	.long _jvs_frame
k_back:	.long 0x8c11371c
