/* Horizontal (yoko) screen for Exzeal. The game draws for a monitor turned on its side; in horizontal mode its
   frames are rendered into a 640x480 RGB565 texture instead of the framebuffer, and before each new frame is
   rendered, a second, tiny PVR pass (one textured quad sent through the tile accelerator with its own buffers)
   draws the previous frame rotated a quarter turn and scaled to 360x480 into the middle of a normal 640x480
   screen, black bars left and right. Works the same on hardware and in emulators that model the TA.
   All of the game's PVR register writes go through one helper (0x8C039120: r4 register offset, r5 value), which
   pvr_write replaces. VRAM: the game's two 24-bit framebuffers (32-bit area 0x29F000 and 0x69F000, the same
   offset in both banks) are 1.84 MB contiguous in the 64-bit area; that space becomes the texture (64-bit
   0x53E000) plus two 16-bit output buffers (32-bit 0x2EA000 and 0x6EA000). The rotation pass's TA buffers and
   region array sit in VRAM the game leaves unused (32-bit 0x388000..0x38D000). */
#include <stdint.h>
#define S __attribute__((section(".shim.text")))
#define PVR(o) (*(volatile uint32_t *)(0xa05f8000u + (o)))
#define V32(a) (*(volatile uint32_t *)(0xa5000000u + (a)))   /* VRAM, 32-bit area */
#define TEX64  0x53e000u
#define OUT_A  0x2ea000u
#define OUT_B  0x6ea000u
#define RGN    0x388000u          /* region array: 300 tiles x 6 words = 7200 bytes */
#define OLB    0x38a000u          /* TA object list blocks: 300 x 32 bytes */
#define ISPB   0x38c600u          /* TA parameters */
#define PBASE  0x300000u
#ifndef TEXBIT
#define TEXBIT 1u
#endif
#define ISTNRM (*(volatile uint32_t *)0xa05f6900u)

static uint32_t outk __attribute__((section(".shim.bss")));
static uint32_t frames __attribute__((section(".shim.bss")));
static uint32_t shown __attribute__((section(".shim.bss")));

S static uint32_t fbits(float f) { union { float f; uint32_t u; } x; x.f = f; return x.u; }

/* send one 32-byte block to the TA through store queue 0 */
S static void ta_send(const uint32_t *w)
{
	volatile uint32_t *sq = (volatile uint32_t *)0xe0000000u;
	for (int i = 0; i < 8; i++) sq[i] = w[i];
	__asm__ volatile ("pref @%0" :: "r"(sq) : "memory");
}

S static void build_region(void)
{
	uint32_t a = RGN;
	for (uint32_t y = 0; y < 15; y++)
		for (uint32_t x = 0; x < 20; x++) {
			V32(a) = ((y == 14 && x == 19) ? 0x80000000u : 0) | (y << 8) | (x << 2);
			V32(a + 4) = OLB + (y * 20 + x) * 32;  /* opaque */
			V32(a + 8) = 0x80000000u; V32(a + 12) = 0x80000000u; V32(a + 16) = 0x80000000u; V32(a + 20) = 0x80000000u;
			a += 24;
		}
	uint32_t bg = ISPB + 0x800;                     /* background plane: black, untextured */
	V32(bg) = 7u << 29 | 1u << 26; V32(bg + 4) = 1u << 29 | 2u << 22; V32(bg + 8) = 0;
	for (int i = 0; i < 3; i++) {
		V32(bg + 12 + i * 16) = fbits(i == 1 ? 640.f : 0.f); V32(bg + 16 + i * 16) = fbits(i == 2 ? 480.f : 0.f);
		V32(bg + 20 + i * 16) = fbits(0.0001f); V32(bg + 24 + i * 16) = 0xff000000u;
	}
}

/* draw the last game frame (in the texture) rotated into out */
S static void rotate_into(uint32_t out)
{
	static const uint16_t regs[] = { 0x20, 0x2c, 0x48, 0x4c, 0x60, 0x68, 0x6c, 0x7c, 0x88, 0x8c, 0x98, 0xe4, 0xf4,
		0x124, 0x128, 0x12c, 0x130, 0x13c, 0x140, 0x164 };
	enum { N = sizeof regs / sizeof regs[0] };
	uint32_t save[N];
	uint32_t sr; __asm__ volatile ("stc sr, %0" : "=r"(sr));
	__asm__ volatile ("ldc %0, sr" :: "r"(sr | 0xf0));                 /* no interrupts during the pass */
	for (int i = 0; i < N; i++) save[i] = PVR(regs[i]);
	volatile uint32_t *qacr = (volatile uint32_t *)0xff000038u;
	uint32_t q0 = qacr[0], q1 = qacr[1];
	uint32_t before = ISTNRM;
	/* TA: our own buffers, one opaque list of 32-byte blocks over 20x15 tiles */
	PVR(0x124) = OLB; PVR(0x128) = ISPB; PVR(0x12c) = OLB + 300 * 32; PVR(0x130) = ISPB + 0x1000;
	PVR(0x13c) = 14u << 16 | 19u; PVR(0x140) = 1u;                     /* opaque: 8-word blocks, others off */
	PVR(0x164) = OLB + 300 * 32;
	PVR(0x144) = 0x80000000u; (void)PVR(0x144);                        /* TA list init */
	volatile uint32_t *mmucr = (volatile uint32_t *)0xff000010u;
	uint32_t mmu = *mmucr;
	*mmucr = mmu & ~1u;                                                /* the game runs with the MMU on: store queues */
	__asm__ volatile ("nop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop");   /* use QACR only with it off */
	qacr[0] = 0x10; qacr[1] = 0x10;                                    /* store queues -> TA FIFO (area 4) */
	uint32_t hdr[8] = { 0x80000000u | TEXBIT << 3 | 1u << 1,             /* polygon, opaque, textured, packed colour */
		7u << 29 | 1u << 26 | TEXBIT << 25,                                  /* ISP: always, no Z write, textured */
		1u << 29 | 2u << 22 | 3u << 15 | 1u << 13 | 7u << 3 | 6u,        /* TSP: one/zero, no fog, clamp, bilinear, 1024x512 */
		1u << 27 | 1u << 26 | 1u << 25 | (TEX64 >> 3), 0, 0, 0, 0 };    /* RGB565, scan order, stride */
	ta_send(hdr);
	/* strip: screen (140,0) (500,0) (140,480) (500,480) <- game (640,0) (640,480) (0,0) (0,480): a quarter turn
	   that puts the game's right edge (its top) at the top of the TV */
	static const float sx[4] = { 140.f, 500.f, 140.f, 500.f }, sy[4] = { 0.f, 0.f, 480.f, 480.f };
	static const float tu[4] = { 640.f / 1024, 640.f / 1024, 0.f, 0.f }, tv[4] = { 0.f, 480.f / 512, 0.f, 480.f / 512 };
	for (int i = 0; i < 4; i++) {
		uint32_t v[8] = { 0xe0000000u | (i == 3 ? 1u << 28 : 0), fbits(sx[i]), fbits(sy[i]), fbits(1.0f),
			fbits(tu[i]), fbits(tv[i]), TEXBIT ? 0xffffffffu : 0xffff0000u, 0 };
		ta_send(v);
	}
	uint32_t eol[8] = { 0 };
	ta_send(eol);                                                      /* end of list */
	for (uint32_t n = 0; !(ISTNRM & (1u << 7)) && n < 20000; n++) ;   /* opaque list done (short wait) */
	qacr[0] = q0; qacr[1] = q1;
	*mmucr = mmu;
	__asm__ volatile ("nop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop");
	/* render it into out */
	PVR(0x20) = PBASE; PVR(0x2c) = RGN;
	PVR(0x48) = 1;                                  /* RGB565 */
	PVR(0x4c) = 1280 / 8;
	PVR(0x60) = out;
	PVR(0x68) = 639u << 16; PVR(0x6c) = 479u << 16;
	PVR(0x7c) = save[7] | 1u << 21;                 /* six-word region entries */
	PVR(0x88) = fbits(0.0001f);
	PVR(0x8c) = ((ISPB + 0x800 - PBASE) >> 2) << 3 | 1;      /* background plane, skip 1 */
	PVR(0x98) = save[10] & ~1u;
	PVR(0xe4) = (save[11] & ~31u) | (640 / 32);     /* texture stride */
	PVR(0xf4) = 0x400;                              /* no scaling */
	PVR(0x14) = 1;                                  /* start render */
	for (uint32_t n = 0; !(ISTNRM & (1u << 2)) && n < 4000000; n++) ;   /* render done */
	ISTNRM = ((1u << 2) | (1u << 1) | (1u << 0) | (1u << 7)) & ~before;   /* clear our events, not the game's */
	for (int i = 0; i < N; i++) PVR(regs[i]) = save[i];
	__asm__ volatile ("ldc %0, sr" :: "r"(sr));
}

S uint32_t pvr_write(uint32_t reg, uint32_t val)
{
	switch (reg) {
	case 0x48: val = (val & 8) | 1; break;          /* FB_W_CTRL: the game renders RGB565 into the texture */
	case 0x4c: val = 1280 / 8; break;               /* FB_W_LINESTRIDE */
	case 0x60: val = TEX64 | 0x1000000u; break;     /* FB_W_SOF1 -> texture area */
	case 0x44: val = (val & ~0xcu) | 4u; break;     /* FB_R_CTRL: display RGB565 */
	case 0x5c: {                                    /* FB_R_SIZE: 640 pixels of 16 bits */
		uint32_t xs = val & 0x3ff, mod = (val >> 20) & 0x3ff;
		val = (val & 0xffc00u) | 319u | (mod == xs + 2 ? 321u : 1u) << 20;
		break; }
	case 0x50: if (!shown) return 1; val = shown; break;          /* the game flips (at vblank): show our last turned frame */
	case 0x54: if (!shown) return 1; val = shown + 1280; break;
	case 0x14:                                      /* the game starts a frame: first show the last one, turned */
		if (frames++ == 0) build_region();
		else {
			uint32_t out = outk ? OUT_B : OUT_A;
			rotate_into(out);
			shown = out;                                /* displayed at the game's next flip */
			outk ^= 1;
		}
		break;
	}
	PVR(reg) = val;
	return 1;
}
