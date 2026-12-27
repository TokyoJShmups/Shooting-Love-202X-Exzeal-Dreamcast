/* Resident shim (0x8c014000): replaces the game's cart DMA routine with GD-ROM reads.
   The cart's ISO9660 volume starts at cart 0x1000000 and sits on the disc at LBA 45000. */
#include <stdint.h>
#include "gd.h"
#define S __attribute__((section(".shim.text")))
#define CART_FS_BASE 0x1000000u
#include "layout.h"
#define FS_LBA EXZ_LBA
static uint8_t bounce[2048] __attribute__((section(".shim.bss"), aligned(32)));

S static void copy(uint8_t *d, const uint8_t *s, uint32_t n) { while (n--) *d++ = *s++; }

/* same arguments as the game's routine at 0x8C1113F6: r4 cart offset, r5 destination (physical),
   r6 length, r7 0 = wait for completion. Returns length rounded down to 32 bytes. */
S uint32_t shim_cart_dma(uint32_t off, uint32_t dst, uint32_t len, uint32_t nowait)
{
	(void)nowait;
	off &= ~31u;
	if ((len >> 5) == 0) return 0;
	uint8_t *d = (uint8_t *)((dst & 0x1fffffffu) | 0xa0000000u);   /* write through the uncached alias, like DMA */
	if (off < CART_FS_BASE) return len & ~31u;
	uint32_t rel = off - CART_FS_BASE, lba = FS_LBA + rel / 2048, skip = rel % 2048, left = len;
	if (skip) {
		gd_read(lba, 1, bounce);
		uint32_t n = 2048 - skip; if (n > left) n = left;
		copy(d, bounce + skip, n); d += n; left -= n; lba++;
	}
	if (left >= 2048) {
		uint32_t secs = left / 2048;
		if (((uint32_t)d & 31) == 0) gd_read(lba, secs, d);
		else for (uint32_t i = 0; i < secs; i++) { gd_read(lba + i, 1, bounce); copy(d + i * 2048, bounce, 2048); }
		d += secs * 2048; left -= secs * 2048; lba += secs;
	}
	if (left) { gd_read(lba, 1, bounce); copy(d, bounce, left); }
	return len & ~31u;
}

/* the second variant of the game's cart DMA routine (0x8C111504) takes destination and offset swapped */
S uint32_t shim_cart_dma_swapped(uint32_t dst, uint32_t off, uint32_t len, uint32_t nowait)
{
	return shim_cart_dma(off, dst, len, nowait);
}

/* The game's GD file system driver (Kunoichi2 for NAOMI) programs the cart DMA registers itself through a
   base pointer (0xA05F7000, returned by 0x8C0249AE). On a Dreamcast those addresses are the GD-ROM's, so the
   loader points it at this RAM block instead, and the transfer it describes is done here with GD-ROM reads. */
#define FAKE 0x8c016000u
#define R16(o) (*(volatile uint16_t *)(FAKE + (o)))
#define R32(o) (*(volatile uint32_t *)(FAKE + (o)))
S static void do_transfer(void)
{
	if (!(R32(0x418) & 1)) return;
	uint32_t off = ((uint32_t)(R16(0x0c) & 0x7fff) << 16) | R16(0x10);
	uint32_t dst = R32(0x404), len = R32(0x408);
	shim_cart_dma(off, dst, len, 0);
	off += len;                                      /* the cart's DMA offset counts on after a transfer */
	R16(0x10) = off & 0xffff; R16(0x0c) = (R16(0x0c) & 0x8000) | ((off >> 16) & 0x7fff);
	R32(0x4f8) = dst + len;                          /* SB_GDSTARD: where the DMA got to */
	R32(0x418) = 0;                                  /* SB_GDST: done */
}
/* replaces 0x8C0338C2: wait for the DMA, optionally record the end address at +92; r5 = driver struct */
S void shim_wait(uint32_t want_end, uint8_t *drv)
{
	do_transfer();
	if (want_end) *(uint32_t *)(drv + 92) = R32(0x4f8);
	*(uint32_t *)(drv + 96) = 0;
}
/* replaces 0x8C0337BA: poll an asynchronous read; returns 1 while busy (with the DMA address in *out) */
S uint32_t shim_poll(uint32_t *out, uint8_t *drv)
{
	do_transfer();
	*out = *(uint32_t *)(drv + 116);
	return 0;
}

/* Byte-exact read of the cart's file-system area into ordinary (cached) memory, any alignment. */
S static void read_bytes(uint32_t off, uint8_t *d, uint32_t len)
{
	if (off < CART_FS_BASE) { while (len--) *d++ = 0; return; }
	uint32_t rel = off - CART_FS_BASE, lba = FS_LBA + rel / 2048, skip = rel % 2048;
	while (len) {
		gd_read(lba++, 1, bounce);
		uint32_t n = 2048 - skip; if (n > len) n = len;
		copy(d, bounce + skip, n); d += n; len -= n; skip = 0;
	}
}
/* replaces 0x8C03393E, the driver's PIO read: r4 buffer, r5 sector count, r6 driver struct. The game set the
   cart PIO offset at base+0 (high, with flags) and base+4 (low) and would read 16-bit words from base+8. */
S uint32_t shim_pio(uint8_t *buf, uint32_t count, uint8_t *drv)
{
	uint32_t secsize = *(uint32_t *)(drv + 0x84), len = secsize * count;
	uint32_t off = ((uint32_t)(R16(0x0) & 0x1fff) << 16) | R16(0x4);
	read_bytes(off, buf, len);
	off += len;
	R16(0x4) = off & 0xffff; R16(0x0) = (R16(0x0) & 0xe000) | ((off >> 16) & 0x1fff);
	*(uint32_t *)(drv + 92) += len;
	return 0;
}
