/* Horizontal (yoko) screen for Exzeal by turning the game's geometry as it is handed to the PVR: every screen
   position the game sends is rotated a quarter turn and scaled into a 360x480 column in the middle of the
   640x480 screen. Nothing extra is drawn, so the PVR does exactly the work it does in vertical mode.
   The game's screen positions reach the tile accelerator three ways, each hooked here:
     - Kamui's two vertex projectors (0x8C02C710: 28-byte records, x at +24, y at +20; 0x8C02D194: 24-byte
       records, x at +20, y at +16) write screen coordinates to a buffer that a strip writer then sends;
       projA_hook / projB_hook turn that buffer.
     - Vertex lists sent by DMA (0x8C039980, request type 0): ta_dma_hook walks the parameter stream and turns
       every vertex in it. */
#include <stdint.h>
#define S __attribute__((section(".shim.text")))

/* game screen (x right, y down, 640x480, the game's "up" is +x) -> TV screen */
#define TURN(x, y) do { float _x = (x), _y = (y); (x) = 140.0f + _y * 0.75f; (y) = (640.0f - _x) * 0.75f; } while (0)

/* The projectors are also called by game code that builds its own vertex lists from the result (sent later by
   DMA and turned there), so the hooks turn only when the caller is Kamui's strip writer, which sends the
   projected vertices straight to the TA. */
/* Kamui's strip writers send through the store queues (address at 0x8C15C0F4). With the MMU on, the TLB entry for
   that address decides where the data goes: to the TA (area 4: turn now) or to a vertex buffer in RAM, which is
   sent later by DMA and turned by ta_dma_pre (turning here as well would turn those objects twice). */
S static int sq_goes_to_ta(void)
{
	uint32_t va = *(volatile uint32_t *)0x8c15c0f4;
	if (!(*(volatile uint32_t *)0xff000010 & 1)) {                 /* MMUCR.AT off: QACR0 picks the area */
		return ((*(volatile uint32_t *)0xff000038 >> 2) & 7) == 4;
	}
	for (uint32_t e = 0; e < 64; e++) {
		uint32_t a = *(volatile uint32_t *)(0xf6000000u | e << 8);
		uint32_t d = *(volatile uint32_t *)(0xf7000000u | e << 8);
		if (!(d & 0x100)) continue;
		uint32_t sz = (d >> 6 & 2) | (d >> 4 & 1);
		uint32_t mask = sz == 0 ? 0x3ffu : sz == 1 ? 0xfffu : sz == 2 ? 0xffffu : 0xfffffu;
		if ((a & ~mask & 0xfffffc00u) != (va & ~mask & 0xfffffc00u)) continue;
		uint32_t pa = (d & 0x1ffffc00u & ~mask) | (va & mask);
		return ((pa >> 26) & 7) == 4;
	}
	return 1;
}
S void turn_records(float *buf, int n, int words, int xo, int yo)
{
	if (!sq_goes_to_ta()) return;
	for (; n > 0; n--, buf += words) {
		TURN(buf[xo], buf[yo]);
	}
}

/* parameter stream state (kept across DMA requests) */
static uint32_t vsize __attribute__((section(".shim.bss")));      /* bytes per vertex: 32 or 64 */
static uint32_t vkind __attribute__((section(".shim.bss")));      /* 0 polygon, 1 sprite / modifier volume */
static uint32_t listmod __attribute__((section(".shim.bss")));    /* current list is a modifier volume list */
static uint32_t pending __attribute__((section(".shim.bss")));    /* bytes of a 64-byte vertex still to come */
static uint32_t inlist __attribute__((section(".shim.bss")));     /* a list is open: its type is fixed until EOL */

S static uint32_t poly_vsize(uint32_t pcw)
{
	uint32_t tex = pcw >> 3 & 1, vol = pcw >> 6 & 1, col = pcw >> 4 & 3;
	if (tex) {
		if (!vol) return col == 1 ? 64 : 32;      /* floating colour textured: 64 */
		return 64;                                /* two volumes, textured */
	}
	return 32;
}
S static uint32_t poly_hsize(uint32_t pcw)
{
	uint32_t tex = pcw >> 3 & 1, vol = pcw >> 6 & 1, col = pcw >> 4 & 3, off = pcw >> 2 & 1;
	if (!vol) return (col == 2 && tex && off) ? 64 : 32;
	return col == 2 ? 64 : 32;
}

S void ta_stream(uint32_t *w, uint32_t bytes)
{
	float *f = (float *)w;
	uint32_t i = 0, n = bytes / 4;
	while (i + 8 <= n) {
		if (pending) {                              /* second half of a 64-byte sprite/volume vertex */
			if (vkind == 1) {                       /* words 8..15 of the vertex: C.y? (8), D.x (10) D.y (11) */
				/* words: 0 pcw 1 Ax 2 Ay 3 Az 4 Bx 5 By 6 Bz 7 Cx | 8 Cy 9 Cz 10 Dx 11 Dy */
			}
			pending = 0; i += 8; continue;
		}
		uint32_t pcw = w[i], type = pcw >> 29;
		switch (type) {
		case 0: listmod = 0; inlist = 0; i += 8; break;   /* end of list */
		case 1: case 2: i += 8; break;              /* user tile clip, object list set */
		case 4: {
			/* the TA takes the list type only from the first header after an end of list */
			if (!inlist) { uint32_t lt = pcw >> 24 & 7; listmod = (lt == 1 || lt == 3); inlist = 1; }
			if (listmod) { vsize = 64; vkind = 1; i += 8; }
			else { vsize = poly_vsize(pcw); vkind = 0; i += poly_hsize(pcw) / 4; }
			break; }
		case 5: inlist = 1; vsize = 64; vkind = 1; i += 8; break;  /* sprite header */
		case 7:
			if (vkind == 0) {                       /* polygon vertex: x, y at words 1, 2 */
				TURN(f[i + 1], f[i + 2]);
				i += vsize / 4;
				if (i > n) pending = 1;             /* (never split in practice) */
			} else {                                /* sprite / modifier volume: A, B, C (and D) */
				TURN(f[i + 1], f[i + 2]); TURN(f[i + 4], f[i + 5]);
				if (i + 16 <= n) {
					TURN(f[i + 7], f[i + 8]);
					if (!listmod) TURN(f[i + 10], f[i + 11]);
					i += 16;
				} else { pending = 1; i += 8; }
			}
			break;
		default: i += 8; break;
		}
	}
}

/* DMA request: r4 -> { +8 type, +12 length, +16 source (physical), +20 destination }. Types 0-3 all send
   through channel 2 (type 3 resets the TA first: it starts each pass, and carries e.g. the shadow volumes);
   anything going to the TA polygon FIFO (0x10000000..0x107FFFFF) is a parameter stream. */
S void ta_dma_pre(uint32_t *req)
{
	uint32_t type = req[2];
	if (type > 4 || (req[5] & 0x1f800000u) != 0x10000000u) return;
	if (type == 3) { vkind = 0; vsize = 32; listmod = 0; pending = 0; }
	if (!pending) inlist = 0;                       /* each request here carries one list */
	uint32_t src = req[4], len = req[3];
	ta_stream((uint32_t *)((src & 0x1fffffffu) | 0xa0000000u), len);
}

/* The game draws a wider scene than its vertical screen shows; turned, the parts that were off the sides of the
   vertical screen would land in the black bars. Every PVR register write of the game goes through one helper
   (0x8C039120: r4 register offset, r5 value): yoko_pvr_write keeps the framebuffer write clip (FB_X_CLIP) on
   the 360-pixel column, and clears both framebuffers once so the bars start black. */
#define PVRREG(o) (*(volatile uint32_t *)(0xa05f8000u + (o)))
static uint32_t cleared __attribute__((section(".shim.bss")));
S uint32_t yoko_pvr_write(uint32_t reg, uint32_t val)
{
	if (reg == 0x68) val = 499u << 16 | 140u;       /* FB_X_CLIP: x 140..499 */
	if (reg == 0x60 && cleared < 2) {               /* FB_W_SOF1: first sight of each framebuffer -> clear it */
		static uint32_t seen[2] __attribute__((section(".shim.bss")));
		uint32_t a = val & 0x7ffffcu;
		if (seen[0] != a && seen[1] != a) {
			seen[cleared++] = a;
			volatile uint32_t *p = (volatile uint32_t *)(0xa5000000u + a);
			for (uint32_t i = 0; i < 640 * 480 * 4 / 4; i++) p[i] = 0;   /* up to 32 bits per pixel */
		}
	}
	PVRREG(reg) = val;
	return 1;
}
