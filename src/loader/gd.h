#pragma once
#include <stdint.h>
int gd_init(void);
int gd_read(uint32_t lba, uint32_t count, void *buf);
