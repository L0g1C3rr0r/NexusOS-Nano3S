// SPDX-License-Identifier: MIT
/*
 * Copyright (c) 2026, Canaan Creative Co., Ltd.
 *
 * For the licensing terms, see the LICENSE file (MIT License).
 *
 * NO WARRANTY. The Software is provided "AS IS", without warranty of any kind, express or
 * implied, including but not limited to the warranties of merchantability, fitness for a
 * particular purpose and non-infringement. In no event shall the authors or copyright
 * holders be liable for any claim, damages or other liability arising from, out of or in
 * connection with the Software or the use or other dealings in the Software.
 */

#include "mm_display.h"
#include "mm_cfgstore.h"
#include "mm_led.h"
#include "../common/proto/lcd_layout.h"
#include "mm_ui_cfg.h"
#include "ui_screen.h"
#include "ui_types.h"
#include "beep_dev.h"
#include "osif.h"

#include <pthread.h>
#include <stdlib.h>

#define DISPLAY_CFG_TEXT_MAX 32 /* stored display value incl. NUL, bytes */

static pthread_mutex_t  display_lock = PTHREAD_MUTEX_INITIALIZER;
static mm_display_state display      = { .show = UI_SUMMARY, .onoff = 1, .volume = 100 };
static int setup_active, setup_restore_brightness;

static int save_lcd(void)
{
    int result = mm_ui_cfg_save(display.show, display.onoff);
    if (result != 0 && !mm_cfgstore_frozen())
        osif_log(OSIF_LOG_ERR, "LCD settings NOT persisted");
    return result;
}

int mm_display_start(void)
{
    char    value[DISPLAY_CFG_TEXT_MAX];
    uint8_t ledmode, runeffect;
    mm_led_state(&ledmode, &runeffect);
    pthread_mutex_lock(&display_lock);
    setup_active = 0;
    display             = (mm_display_state){ .show = UI_SUMMARY, .onoff = 1, .volume = 100 };
    uint16_t file_show  = UI_OFF;
    int      file_onoff = -1;
    mm_ui_cfg_load(&file_show, &file_onoff);
    if (file_show != UI_OFF)
        display.show = file_show;
    if (file_onoff >= 0)
        display.onoff = (uint8_t)file_onoff;
    if (ledmode)
        display.onoff = 0;
    if (mm_cfgstore_get("audio", "volume", value, sizeof value) == 0) {
        int volume     = atoi(value);
        display.volume = (uint8_t)(volume < 0 ? 0 : volume > 100 ? 100 : volume);
    }
    char layout[LCD_LAYOUT_CAP];
    if (mm_cfgstore_get("lcd", "layout", layout, sizeof layout) == 0 && lcd_layout_valid(layout)) {
        display.show = layout[0] - '0';
        ui_set_cycle_layout(layout);
    } else {
        ui_set_cycle_layout(LCD_LAYOUT_DEFAULT);

    }
    ui_seed_regular(display.show);
    ui_show_update(UI_ACT_SWITCH, display.show);
    ui_set_brightness(100);
    ui_show_onoff(display.onoff);
    if (display.onoff)
        ui_show_update(UI_ACT_ADD, UI_HI);
    beep_volume(display.volume);
    int result = 0;
    if (display.show != file_show || display.onoff != file_onoff)
        result = save_lcd();
    pthread_mutex_unlock(&display_lock);
    return result;
}

int mm_display_layout(const char *layout)
{
    if (!lcd_layout_valid(layout)) return -1;
    pthread_mutex_lock(&display_lock);
    const char *keys[] = {"layout"}, *values[] = {layout};
    int rc = mm_cfgstore_commit("lcd", keys, values, 1);
    if (rc == 0) {
        ui_set_cycle_layout(layout);
        ui_show_update(UI_ACT_SWITCH, layout[0] - '0');
    }
    pthread_mutex_unlock(&display_lock);
    return rc;
}

int mm_display_lcd(int id, int value)
{
    int result = 0;
    pthread_mutex_lock(&display_lock);
    if (id == MM_LCD_ONOFF && display.onoff != value) {
        display.onoff = !!value;
        display.show  = ui_get_regular();
        if (value == 1) {
            if (setup_active) setup_restore_brightness = 100;
            else ui_set_brightness(100);
        }
        if (!setup_active) ui_show_onoff(display.onoff);
        save_lcd();
    } else if (id == MM_LCD_BRIGHT) {
        if (setup_active) setup_restore_brightness = value < 0 ? 0 : value > 100 ? 100 : value;
        else ui_set_brightness(value);
        display.bright = (uint16_t)value;
    } else if (id == MM_LCD_SHOW && value >= UI_SUMMARY && value < UI_N_MAX) {
        uint16_t settled;
        result = ui_switch_regular((uint16_t)value, &settled);
        if (result == 0) {
            display.show = settled;
            save_lcd();
        }
    } else if (id == MM_LCD_WALLPAPER && value == 1) {
        ui_show_wallpaper_reload();
    }
    pthread_mutex_unlock(&display_lock);
    return result;
}

void mm_display_night(int dark)
{
    pthread_mutex_lock(&display_lock);
    display.onoff = !dark;
    display.show  = ui_get_regular();
    if (setup_active) {
        if (!dark) setup_restore_brightness = 100;
    } else if (dark) {
        ui_show_update(UI_ACT_ADD, UI_NIGHT);
    } else {
        ui_set_brightness(100);
        ui_show_onoff(1);
    }
    save_lcd();
    pthread_mutex_unlock(&display_lock);
}

void mm_display_cycle(void)
{
    pthread_mutex_lock(&display_lock);
    if (display.onoff)
        ui_show_update(UI_ACT_SWITCH, 0);
    pthread_mutex_unlock(&display_lock);
}

void mm_display_tick(void)
{
    pthread_mutex_lock(&display_lock);
    uint16_t show = ui_get_regular();
    if (show != display.show) {
        display.show = show;
        save_lcd();
    }
    pthread_mutex_unlock(&display_lock);
}

void mm_display_snapshot(mm_display_state *out)
{
    pthread_mutex_lock(&display_lock);
    *out      = display;
    out->show = ui_get_regular();
    pthread_mutex_unlock(&display_lock);
}

int mm_display_setup_begin(const char *ssid, const char *password, const char *address)
{
    pthread_mutex_lock(&display_lock);
    if (setup_active || ui_setup_hotspot_set(ssid, password, address) != 0) {
        pthread_mutex_unlock(&display_lock);
        return -1;
    }
    setup_restore_brightness = ui_get_brightness();
    setup_active = 1;
    ui_set_brightness(100);
    ui_show_onoff(1);
    ui_show_update(UI_ACT_ADD, UI_SETUP_HOTSPOT);
    pthread_mutex_unlock(&display_lock);
    return 0;
}

void mm_display_setup_end(void)
{
    pthread_mutex_lock(&display_lock);
    if (setup_active) {
        ui_show_update(UI_ACT_DELETE, UI_SETUP_HOTSPOT);
        ui_setup_hotspot_set(NULL, NULL, NULL);
        ui_set_brightness(setup_restore_brightness);
        ui_show_onoff(display.onoff);
        setup_active = 0;
    }
    pthread_mutex_unlock(&display_lock);
}
