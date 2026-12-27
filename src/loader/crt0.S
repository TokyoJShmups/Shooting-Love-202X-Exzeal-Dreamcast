! 1ST_READ entry at 0x8c010000: set a stack, clear bss, run main()
	.section .text.start
	.global _start
_start:
	mov.l	sr0_k, r0		! mask interrupts while the loader runs
	ldc	r0, sr
	mov.l	stack_k, r15
	mov.l	bss_s, r0
	mov.l	bss_e, r1
	mov	#0, r2
1:	cmp/hs	r1, r0
	bt	2f
	mov.l	r2, @r0
	bra	1b
	add	#4, r0
2:	mov.l	main_k, r0
	jmp	@r0
	nop
	.align 2
stack_k: .long 0x8c00f000
bss_s:	.long __bss_start
bss_e:	.long __bss_end
main_k:	.long _main
sr0_k:	.long 0x600000f0

! jump into the game: r4 = entry. The game's startup sets its own stack/SR.
	.text
	.global _enter_game
_enter_game:
	mov.l	sr_k, r0
	ldc	r0, sr
	jmp	@r4
	nop
	.align 2
sr_k:	.long 0x600000f0
