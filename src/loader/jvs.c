/* Stand-in for the arcade I/O board (JVS). A Dreamcast has no I/O board, so the game's JVS library never finds one
   and the game stops on "I/O BD IS NOT CONNECTED". The hook at the start of the library's per-frame update
   (0x8C113712) fills in what the library would have learnt from a Sega 837-13551 board, then lets it run. */
#include <stdint.h>
#define S __attribute__((section(".shim.text")))
#define U8(a)  (*(volatile uint8_t *)(a))
#define U32(a) (*(volatile uint32_t *)(a))
#define BOARD_COUNT 0x8c43eb64u
#define BOARD_CUR   0x8c43eb68u
#define BOARD_INFO  0x8c43ec18u      /* board 1: 0xAC bytes */
#define SWITCHES    0x8c440240u      /* board 1: last switch/coin/analog report */

uint32_t pad_read(void);
S static void put(uint32_t a, const char *s) { while (*s) U8(a++) = (uint8_t)*s++; }

S void jvs_frame(void)
{
	if (U32(BOARD_COUNT) != 1 || U8(BOARD_INFO) != 1) {
		for (uint32_t i = 0; i < 0xac; i++) U8(BOARD_INFO + i) = 0;
		U8(BOARD_INFO) = 1;                                     /* present */
		put(BOARD_INFO + 4, "SEGA ENTERPRISES,LTD.;I/O BD JVS;837-13551 ;Ver1.00;98/10");
		U8(BOARD_INFO + 0x84) = 0x11; U8(BOARD_INFO + 0x85) = 0x20; U8(BOARD_INFO + 0x86) = 0x10; /* cmd/JVS/comm rev */
		U8(BOARD_INFO + 0x88) = 1; U8(BOARD_INFO + 0x8c) = 1;
		U8(BOARD_INFO + 0x94) = 2; U8(BOARD_INFO + 0x95) = 13;   /* 2 players, 13 switches each */
		U8(BOARD_INFO + 0x96) = 2; U8(BOARD_INFO + 0x97) = 2;    /* 2 coin slots */
		U8(BOARD_INFO + 0x98) = 8;                               /* 8 analog channels */
		U8(BOARD_INFO + 0xa0) = 6;
		U32(BOARD_COUNT) = 1; U32(BOARD_CUR) = 1;
	}
	if (U8(0x8c017f00u)) { U32(0x8c1c2dbcu) = 1; U32(0x8c1c2dd8u) = 1; }   /* menu: free play (game settings record) */
	/* the NAOMI main board's own buttons and DIP switches, which the MIE reports (active low: all released) */
	for (uint32_t i = 0; i < 3; i++) { U8(0x8c43dbb0u + i) = 0xff; U8(0x8c43dbb4u + i) = 0xff; }
	U32(0x8c43dba4u) = 0;
	U32(0x8c4442c0u) = 0;                                     /* board 1: switch report starts at offset 0 */                                     /* no MIE communication error */
	/* report: status, system byte, P1 (2 bytes), P2 (2 bytes), coin status, 2 coin counters, analog status,
	   8 channels. JVS P1 byte 1: Start, Service, Up, Down, Left, Right, Button 1, Button 2; byte 2: Buttons 3..8.
	   Pad: A = button 1 (shot), B = button 2, X = button 3, Y = button 4, L trigger = coin, Start = start. */
	static uint32_t coins, last;
	uint32_t p = pad_read();
	if ((p & (1u << 17)) && !(last & (1u << 17))) coins++;
	last = p;
	uint8_t b1 = 0, b2 = 0;
	if (p & (1u << 3)) b1 |= 0x80;
	if (p & (1u << 4)) b1 |= 0x20;
	if (p & (1u << 5)) b1 |= 0x10;
	if (p & (1u << 6)) b1 |= 0x08;
	if (p & (1u << 7)) b1 |= 0x04;
	if (p & (1u << 2)) b1 |= 0x02;
	if (p & (1u << 1)) b1 |= 0x01;
	if (p & (1u << 10)) b2 |= 0x80;
	if (p & (1u << 9))  b2 |= 0x40;
	uint8_t r[28] = { 1, 0, b1, b2, 0, 0, 1, (uint8_t)((coins >> 8) & 0x3f), (uint8_t)coins, 0, 0, 1,
		0x80, 0, 0x80, 0, 0x80, 0, 0x80, 0, 0x80, 0, 0x80, 0, 0x80, 0, 0x80, 0 };
	for (uint32_t i = 0; i < sizeof r; i++) U8(SWITCHES + i) = r[i];
}
