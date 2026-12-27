/* Shooting Love 202X boot menu: drawn straight into the framebuffer the boot ROM left running, read with the
   Dreamcast pad. Returns the choice; settings go to the byte block the shims read (0x8c017f00). */
#include <stdint.h>
#include "assets.h"
#ifndef YOKO_DEFAULT
#define YOKO_DEFAULT 1
#endif
#ifndef MENU_DEFAULT
#define MENU_DEFAULT 0
#endif
#ifndef ART_W
#error "menu art missing: tools/menu_art.jpg"
#endif
uint32_t pad_read(void);
#define REG(a) (*(volatile uint32_t *)(a))
#define FB_R_CTRL 0xa05f8044u
#define FB_R_SOF1 0xa05f8050u
#define FB_R_SOF2 0xa05f8054u
#define FB_R_SIZE 0xa05f805cu
#define SPG_STATUS 0xa05f810cu

static uint32_t fb1, fb2, stride, depth, W, H, interlaced;

static void px(uint32_t x, uint32_t y, uint32_t rgb)
{
	if (x >= W || y >= H) return;
	uint32_t base = interlaced ? ((y & 1) ? fb2 : fb1) : fb1, line = interlaced ? y >> 1 : y;
	uint32_t a = 0xa5000000u + base + line * stride;
	uint32_t r = rgb >> 16 & 255, g = rgb >> 8 & 255, b = rgb & 255;
	if (depth == 0) *(volatile uint16_t *)(a + x * 2) = (uint16_t)((r >> 3) << 10 | (g >> 3) << 5 | b >> 3);
	else if (depth == 1) *(volatile uint16_t *)(a + x * 2) = (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
	else if (depth == 2) { volatile uint8_t *p = (volatile uint8_t *)(a + x * 3); p[0] = b; p[1] = g; p[2] = r; }
	else *(volatile uint32_t *)(a + x * 4) = rgb;
}
static uint32_t art_x0;
static uint32_t bgcol(uint32_t x, uint32_t y)
{   /* the Shooting Love 202X artwork, centred; the menu panel area darkened so the text reads */
	if (x < art_x0 || x >= art_x0 + ART_W || y >= ART_H) return 0;
	uint32_t v = art565[y * ART_W + (x - art_x0)];
	uint32_t r = (v >> 11) << 3, g = ((v >> 5) & 63) << 2, b = (v & 31) << 3;
	if (y >= 288 && y < 440) { r = r * 2 / 7; g = g * 2 / 7; b = b * 2 / 7; }
	return r << 16 | g << 8 | b;
}
static void rect(uint32_t x0, uint32_t y0, uint32_t w, uint32_t h, int bg, uint32_t c)
{
	for (uint32_t y = y0; y < y0 + h; y++) for (uint32_t x = x0; x < x0 + w; x++) px(x, y, bg ? bgcol(x, y) : c);
}
static void text(uint32_t x, uint32_t y, const char *s, uint32_t c)
{
	for (; *s; s++, x += 10) {
		uint8_t ch = (uint8_t)*s; if (ch < 32 || ch > 126) ch = '?';
		for (uint32_t r = 0; r < 16; r++) {
			uint16_t bits = font9x16[ch - 32][r];
			for (uint32_t i = 0; i < 9; i++) if (bits & (0x100 >> i)) px(x + i, y + r, c);
		}
	}
}
static void text_c(uint32_t y, const char *s, uint32_t c) { uint32_t n = 0; while (s[n]) n++; text((W - n * 10) / 2, y, s, c); }

static void vsync(void)
{
	while (!(REG(SPG_STATUS) & 0x2000)) ;    /* wait for vblank */
	while (REG(SPG_STATUS) & 0x2000) ;
}

enum { M_EXZEAL, M_TRIZEAL, M_SCREEN, M_FREE, M_N };
static const char *const names[M_N] = { "EXZEAL / SHMUPS SKILL TEST", "TRIZEAL", "SCREEN", "FREE PLAY" };

static void draw_items(int sel, int yoko, int free)
{
	for (int i = 0; i < M_N; i++) {
		uint32_t y = 296 + i * 22;
		rect(170, y - 2, 300, 20, 1, 0);
		uint32_t c = i == sel ? 0xffffff : 0x8090a0;
		if (i == sel) text(178, y, ">", 0xff4040);
		text(200, y, names[i], c);
		if (i == M_SCREEN) text(330, y, yoko ? "HORIZONTAL" : "VERTICAL", c);
		if (i == M_FREE) text(330, y, free ? "ON" : "OFF", c);
	}
}

int menu(void)
{
	uint32_t ctrl = REG(FB_R_CTRL), size = REG(FB_R_SIZE);
	depth = (ctrl >> 2) & 3;
	fb1 = REG(FB_R_SOF1) & 0xfffffc; fb2 = REG(FB_R_SOF2) & 0xfffffc;
	uint32_t xw = (size & 0x3ff) + 1, mod = (size >> 20) & 0x3ff, lines = ((size >> 10) & 0x3ff) + 1;
	stride = (xw + mod - 1) * 4;
	interlaced = fb2 != fb1;
	W = stride / (depth == 0 || depth == 1 ? 2 : depth == 2 ? 3 : 4);
	H = interlaced ? lines * 2 : lines;
	if (W > 640) W = 640;
	if (H > 480) H = 480;
	REG(0xa05f8040u) = 0;                    /* border black */
	art_x0 = (W - ART_W) / 2;

	rect(0, 0, W, H, 1, 0);
	text_c(392, "UP/DOWN CHOOSE  LEFT/RIGHT CHANGE  A/START PLAY", 0x9098a0);
	text_c(414, "A SHOT  B/X/Y BUTTONS 2-4  L COIN", 0x707880);


	volatile uint8_t *cfg = (volatile uint8_t *)0xac017f00;
	int sel = MENU_DEFAULT, yoko = YOKO_DEFAULT, free = 1;
	uint32_t prev = 0xffffffff, hold = 0;
	draw_items(sel, yoko, free);
	for (;;) {
		vsync();
		uint32_t p = pad_read();
		if (prev == 0xffffffff) { prev = p; continue; }     /* ignore buttons still held from boot */
		uint32_t now = p & ~prev;
		if (p && p == prev) { if (++hold > 20 && (hold & 3) == 0) now = p & 0xf0; } else hold = 0;
		prev = p;
		if (!now) continue;
		if (now & (1u << 4)) sel = (sel + M_N - 1) % M_N;
		if (now & (1u << 5)) sel = (sel + 1) % M_N;
		if (now & ((1u << 6) | (1u << 7))) {
			if (sel == M_SCREEN) yoko = !yoko;
			if (sel == M_FREE) free = !free;
		}
		if (now & ((1u << 2) | (1u << 3))) {
			if (sel == M_SCREEN) yoko = !yoko;
			else if (sel == M_FREE) free = !free;
			else { cfg[0] = (uint8_t)free; cfg[1] = (uint8_t)yoko; rect(0, 0, W, H, 0, 0); return sel; }
		}
		draw_items(sel, yoko, free);
	}
}
