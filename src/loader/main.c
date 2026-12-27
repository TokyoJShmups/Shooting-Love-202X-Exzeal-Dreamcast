#include <stdint.h>
#include "gd.h"
#include "layout.h"     /* PROG_LBA, BIOS_LBA (written by the mastering script) */
extern void enter_game(uint32_t entry);
extern uint32_t shim_cart_dma(uint32_t, uint32_t, uint32_t, uint32_t);
extern uint32_t shim_cart_dma_swapped(uint32_t, uint32_t, uint32_t, uint32_t);
extern void shim_wait(uint32_t, uint8_t *);
extern uint32_t shim_poll(uint32_t *, uint8_t *);
extern uint32_t shim_pio(uint8_t *, uint32_t, uint8_t *);
extern void jvs_hook(void);
extern void projA_hook(void), projB_hook(void), dma_hook(void);
extern uint32_t yoko_pvr_write(uint32_t, uint32_t);
extern int menu(void);
extern void chain_trizeal(void);
extern char chain_lma[], chain_size[], menubss_start[], menubss_end[];

#define U16(a) (*(volatile uint16_t *)(((a) & 0x1fffffffu) | 0xa0000000u))
#define U32(a) (*(volatile uint32_t *)(((a) & 0x1fffffffu) | 0xa0000000u))

static void jump_to(uint32_t at, uint32_t target)
{   /* mov.l @(disp,pc),r0 ; jmp @r0 ; nop ; [.align 4] .long target */
	uint32_t lit = (at + 4 + 3) & ~3u;            /* first 4-aligned slot after the 3 instructions' start+4 */
	if (lit < at + 6) lit += 4;
	uint32_t disp = (lit - ((at & ~3u) + 4)) / 4;
	U16(at) = 0xD000 | disp; U16(at + 2) = 0x402B; U16(at + 4) = 0x0009;
	if (lit > at + 6) U16(at + 6) = 0x0009;
	U32(lit) = target;
}
static void ret_value(uint32_t at, int v) { U16(at) = 0x000B; U16(at + 2) = 0xE000 | (v & 0xff); }   /* rts ; mov #v,r0 */

int main(void)
{
	for (char *p = menubss_start; p < menubss_end; p++) *p = 0;
	int choice = menu();
	if (choice == 1) {
		gd_init();                                      /* Trizeal: its own 1ST_READ, loaded by a stub below 0x8c010000 */
		for (uint32_t i = 0; i < (uint32_t)chain_size; i += 2)
			*(volatile uint16_t *)(0xac00f800 + i) = *(uint16_t *)(chain_lma + i);
		((void (*)(void))(0xa0000000u | (uint32_t)chain_trizeal))();
	}
	gd_init();
	gd_read(PROG_LBA, PROG_SECS, (void *)0xac020000);     /* the game program, cart 0x0..0x180000 */
	gd_read(BIOS_LBA, BIOS_SECS, (void *)0xac018000);     /* NAOMI BIOS 0x60000..0x67000, as the game would copy it */

	jump_to(0x8c1113f6, (uint32_t)shim_cart_dma);       /* cart DMA (offset, dest, len) -> GD-ROM reads */
	jump_to(0x8c1115d2, (uint32_t)shim_cart_dma);       /* same, second copy */
	jump_to(0x8c111504, (uint32_t)shim_cart_dma_swapped); /* (dest, offset, len) variant */
	U32(0x8c024a7c) = 0x8c016000;                       /* GD file system driver: cart registers -> RAM block */
	for (uint32_t a = 0x8c016000; a < 0x8c016500; a += 4) U32(a) = 0;
	jump_to(0x8c0338c2, (uint32_t)shim_wait);           /* its DMA wait does the transfer */
	jump_to(0x8c0337ba, (uint32_t)shim_poll);           /* and so does its asynchronous poll */
	jump_to(0x8c03393e, (uint32_t)shim_pio);
	jump_to(0x8c113712, (uint32_t)jvs_hook);            /* I/O board stand-in */
	ret_value(0x8c0be69c, 0);                           /* boot-time 'I/O board found?' check passes */            /* its PIO read (unaligned buffers) */
	ret_value(0x8c1116d0, 1);                           /* DMA complete */
	ret_value(0x8c1116ac, 1);                           /* cart ready */
	ret_value(0x8c1110c4, 0);                           /* G1 bus timing for the cart: leave the GD-ROM's alone */
	ret_value(0x8c10e6d0, 0);                           /* M4 key check: no encrypted read ... */
	ret_value(0x8c10e702, 0);                           /* ... and the compare passes */
	U32(0x8c059930) = 0x8cfe0000;                       /* heap end: was 0x8e000000 (32 MB) */
	U32(0x8c11c818) = 0xacfff000; U32(0x8c11c828) = 0x8cfff000;   /* reset stub copied to the top of RAM */
	for (uint32_t a = 0x8c1521b0; a < 0x8c1521b0 + 0x60c; a += 4)
		if ((U32(a) & 0xfffff000u) == 0x8dfff000u) U32(a) -= 0x01000000u;
	if (*(volatile uint8_t *)0xac017f01) {             /* horizontal screen: turn the game's geometry on its way to the PVR */
		jump_to(0x8c02c710, (uint32_t)projA_hook);
		jump_to(0x8c02d194, (uint32_t)projB_hook);
		jump_to(0x8c039980, (uint32_t)dma_hook);
		U16(0x8c039120) = 0xD003; U16(0x8c039122) = 0x402B; U16(0x8c039124) = 0x0009;   /* PVR register writes */
		U32(0x8c039130) = (uint32_t)yoko_pvr_write;
	}
	enter_game(0x8c021000);
	return 0;
}
