/* SPDX-License-Identifier: MIT */
#ifndef LCD_LAYOUT_H
#define LCD_LAYOUT_H
#include <string.h>
/* Startup face, colon, button cycle in user order. IDs 1..3 are legacy. */
#define LCD_LAYOUT_DEFAULT "4:4567123"
#define LCD_LAYOUT_CAP 10
static inline int lcd_layout_valid(const char *s)
{
    if (!s || s[0] < '1' || s[0] > '7' || s[1] != ':') return 0;
    unsigned mask = 0;
    for (const char *p = s + 2; *p; p++) {
        if (*p < '1' || *p > '7') return 0;
        unsigned bit = 1u << (*p - '1');
        if (mask & bit) return 0;
        mask |= bit;
    }
    return (mask & (1u << (s[0] - '1'))) != 0;
}
#endif
