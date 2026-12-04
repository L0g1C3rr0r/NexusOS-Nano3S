/* SPDX-License-Identifier: MIT */
#ifndef LCD_POOLS_H
#define LCD_POOLS_H
#include <stdint.h>

/* Identity and measurements only. No URLs or credentials cross this IPC. */
typedef struct {
    double ths, best;
    uint32_t accepted_at;
    uint8_t slot, percent, active, new_best;
    char coin[9], best_coin[9];
} lcd_pool;
typedef struct {
    lcd_pool rows[4];
    uint32_t count;
} lcd_pools;
#endif
