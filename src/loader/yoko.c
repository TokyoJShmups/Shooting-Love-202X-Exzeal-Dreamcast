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

S void turn_records(float *buf, int n, int words, int xo, int yo)
{
	for (; n > 0; n--, buf += words) TURN(buf[xo], buf[yo]);
}

/* parameter stream state (kept across DMA requests) */
static uint32_t vsize __attribute__((section(".shim.bss")));      /* bytes per vertex: 32 or 64 */
static uint32_t vkind __attribute__((section(".shim.bss")));      /* 0 polygon, 1 sprite / modifier volume */
static uint32_t listmod __attribute__((section(".shim.bss")));    /* current list is a modifier volume list */
static uint32_t pending __attribute__((section(".shim.bss")));    /* bytes of a 64-byte vertex still to come */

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
		case 0: listmod = 0; i += 8; break;         /* end of list */
		case 1: case 2: i += 8; break;              /* user tile clip, object list set */
		case 4: {
			uint32_t lt = pcw >> 24 & 7;
			listmod = (lt == 1 || lt == 3);
			if (listmod) { vsize = 64; vkind = 1; i += 8; }
			else { vsize = poly_vsize(pcw); vkind = 0; i += poly_hsize(pcw) / 4; }
			break; }
		case 5: vsize = 64; vkind = 1; i += 8; break;  /* sprite header */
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

/* DMA request: r4 -> { +8 type, +12 length, +16 source (physical) }; type 0 sends a vertex list to the TA */
S void ta_dma_pre(uint32_t *req)
{
	if (req[2] != 0) return;
	uint32_t src = req[4], len = req[3];
	ta_stream((uint32_t *)((src & 0x1fffffffu) | 0xa0000000u), len);
}
