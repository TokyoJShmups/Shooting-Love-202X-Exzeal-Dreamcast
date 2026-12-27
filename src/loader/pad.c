/* Dreamcast controller read for the I/O board stand-in: one GETCONDITION on port A by a software-started
   maple DMA, slipped between the game's own maple transfers (its library starts them at vertical blank).
   The frame layout follows the maple bus spec as used by KallistiOS (and by CaptainKoffski's MIT-licensed
   naomi-dc-port-kit, shims/src/maple.c). */
#include <stdint.h>
#define S __attribute__((section(".shim.text")))
#define REG(o) (*(volatile uint32_t *)(0xa05f6c00u + (o)))
#define MDSTAR 0x04
#define MDTSEL 0x10
#define MDEN   0x14
#define MDST   0x18
#define TX 0x8c017c00u          /* 32-byte aligned scratch in the loader's free area */
#define RX 0x8c017c40u

/* returns the PRESSED button mask (bit 0 C, 1 B, 2 A, 3 Start, 4-7 Up/Down/Left/Right, 8 Z, 9 Y, 10 X; bit 16 R
   trigger, bit 17 L trigger; analog stick folded into the d-pad), or 0 if no controller answered */
S uint32_t pad_read(void)
{
	volatile uint32_t *tx = (volatile uint32_t *)(TX | 0xa0000000u), *rx = (volatile uint32_t *)(RX | 0xa0000000u);
	for (uint32_t n = 0; REG(MDST) & 1; n++) if (n > 2000000) return 0;   /* the game's transfer is still running */
	uint32_t star = REG(MDSTAR), tsel = REG(MDTSEL), en = REG(MDEN);
	rx[0] = 0xffffffffu;
	tx[0] = 0x80000000u | 1u;                       /* last frame, port A, 1 parameter word */
	tx[1] = RX & 0x1fffffffu;                       /* reply goes here */
	tx[2] = (1u << 24) | (0x00u << 16) | (0x20u << 8) | 9u;   /* 1 word, from port A host, to A main device, GETCOND */
	tx[3] = 0x01000000u;                            /* function: controller */
	(void)tx[3];
	REG(MDTSEL) = 0; REG(MDSTAR) = TX & 0x1fffffffu; REG(MDEN) = 1; REG(MDST) = 1;
	for (uint32_t n = 0; REG(MDST) & 1; n++) if (n > 2000000) break;
	REG(MDSTAR) = star; REG(MDEN) = en; REG(MDTSEL) = tsel;
	if ((rx[0] & 0xff) != 8) return 0;              /* not a data-transfer reply */
	uint32_t w2 = rx[2], w3 = rx[3];
	uint32_t p = (~w2) & 0xffffu;                   /* buttons are active low */
	if (((w2 >> 16) & 0xff) >= 128) p |= 1u << 16;  /* R trigger */
	if (((w2 >> 24) & 0xff) >= 128) p |= 1u << 17;  /* L trigger */
	uint32_t x = w3 & 0xff, y = (w3 >> 8) & 0xff;
	if (y < 0x40) p |= 1u << 4;
	if (y > 0xc0) p |= 1u << 5;
	if (x < 0x40) p |= 1u << 6;
	if (x > 0xc0) p |= 1u << 7;
	return p;
}
