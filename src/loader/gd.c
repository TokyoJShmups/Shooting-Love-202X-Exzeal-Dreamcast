/* GD-ROM reads through the Dreamcast BIOS syscalls (vector at 0x8c0000bc), the way KallistiOS does it */
#include "gd.h"
#define SECTION(x) __attribute__((section(x)))
typedef int (*sc_t)(int, void *, int, int);
SECTION(".shim.text") static int sc(int p1, void *p2, int idx) { sc_t f = (sc_t)(*(volatile uint32_t *)0x8c0000bc); return f(p1, p2, 0, idx); }
SECTION(".shim.text") static int exec_cmd(int cmd, void *param)
{
	int status[4];
	int h = sc(cmd, param, 0);           /* gdc_req_cmd */
	if (h <= 0) return -1;
	for (;;) {
		sc(0, 0, 2);                       /* gdc_exec_server */
		int r = sc(h, status, 1);          /* gdc_get_cmd_stat */
		if (r == 1 || r == 4) continue;    /* processing / waiting */
		return (r == 2 || r == 0) ? 0 : -2;  /* 2 = completed (0 = already retired) */
	}
}
SECTION(".shim.text") int gd_read(uint32_t lba, uint32_t count, void *buf)
{
	uint32_t p[4] = { lba + 150, count, (uint32_t)buf, 0 };   /* FAD = LBA + 150 */
	for (int tries = 0; tries < 8; tries++)
		if (exec_cmd(16, p) == 0) return 0;  /* CMD_PIOREAD */
	return -1;
}
int gd_init(void)
{
	sc(0, 0, 3);                                   /* gdc_init_system */
	exec_cmd(24, 0);                               /* CMD_INIT */
	uint32_t p[4] = { 0, 8192, 1024, 2048 };       /* mode 1 data, 2048-byte sectors */
	sc(0, p, 10);                                  /* gdc_change_data_type */
	return 0;
}
