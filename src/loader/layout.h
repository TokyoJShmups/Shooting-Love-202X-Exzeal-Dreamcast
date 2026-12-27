/* Disc layout of the Shooting Love 202X GD (track 3 starts at LBA 45000 and is the Trizeal DC data track).
   Trizeal's 000.DAT (LBA 46854, 214016 sectors) is filler; the Exzeal parts live inside it.
   tools/make_disc.py checks these against the user's Trizeal image. */
#define EXZ_LBA   46854           /* Shooting Love 2007 cart volume (cart 0x1000000..0xD400000) */
#define EXZ_SECS  100352
#define PROG_LBA  (EXZ_LBA + EXZ_SECS)          /* 147206: game program, cart 0x0..0x180000 */
#define PROG_SECS 768
#define BIOS_LBA  (PROG_LBA + PROG_SECS)        /* 147974: NAOMI BIOS 0x60000..0x67000 */
#define BIOS_SECS 14
#define TRI_LBA   (BIOS_LBA + BIOS_SECS)        /* 147988: Trizeal's own 1ST_READ.BIN */
#define TRI_SECS  524
#define TRI_BYTES 1072300
#define FILLER_END 260870
