/* Boots Trizeal: copied to 0x8c00f800 and run from there, it reads Trizeal's own 1ST_READ.BIN over the loader at
   0x8c010000 with the boot ROM's GD-ROM calls and jumps to it, the way the IP.BIN bootstrap would. */
#include <stdint.h>
#include "layout.h"
#define S __attribute__((section(".chain.text")))
typedef int (*sc_t)(int, void *, int, int);
S __attribute__((noreturn)) void chain_trizeal(void)
{
	sc_t f = (sc_t)(*(volatile uint32_t *)0x8c0000bc);
	uint32_t p[4] = { TRI_LBA + 150, TRI_SECS, 0xac010000u, 0 };
	int st[4];
	for (;;) {
		int h = f(16, p, 0, 0);
		if (h > 0) {
			int r;
			do { f(0, 0, 0, 2); r = f(h, st, 0, 1); } while (r == 1 || r == 4);
			if (r == 2 || r == 0) break;
		}
	}
	*(volatile uint32_t *)0xff00001cu |= 0x800;        /* CCR.ICI: flush the instruction cache */
	__asm__ volatile ("mov.l 1f, r15\n\tmov.l 2f, r0\n\tjmp @r0\n\tnop\n\t.align 2\n1: .long 0x8c00f400\n2: .long 0x8c010000" ::: "memory");
	for (;;) ;
}
