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

#define _DEFAULT_SOURCE
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../ui/ui_screen.c"

static void render(uint16_t id)
{
    ui_screen_render(id);
    for (int i = 0; i < 30; i++) {
        lv_tick_inc(100);
        lv_timer_handler();
    }
}

int main(void)
{
    lv_init();
    lv_display_t *display = lv_display_create(LCD_HOR_RES, LCD_VER_RES);
    assert(display);
    g_screens[SC_BLACK]     = make_screen();
    g_screens[SC_ERRORCODE] = screen_errorcode("");
    g_screens[SC_FAULT]     = screen_fault();
    g_screens[SC_SETUP_HOTSPOT] = screen_setup_hotspot();

    assert(ui_screen_setup_set("Nexus-A19F", "ABCDEFGH2345", "192.168.4.1") == 0);
    render(UI_SETUP_HOTSPOT);
    assert(lv_screen_active() == g_screens[SC_SETUP_HOTSPOT]);
    assert(!strcmp(lv_label_get_text(g_setup.ssid_label), "Nexus-A19F"));
    assert(!strcmp(lv_label_get_text(g_setup.password_label), "ABCDEFGH2345"));
    assert(!strcmp(lv_label_get_text(g_setup.address_label), "192.168.4.1"));
    /* Check every label, including wide credentials, against the circular bezel. */
    assert(ui_screen_setup_set("Nexus-ffff", "WWWWWWWWWWWW", "192.168.4.1") == 0);
    lv_obj_t *setup = g_screens[SC_SETUP_HOTSPOT];
    lv_obj_update_layout(setup);
    assert(lv_obj_get_child_count(setup) == 7);
    for (uint32_t i = 0; i < lv_obj_get_child_count(setup); i++) {
        lv_area_t bounds;
        lv_obj_get_coords(lv_obj_get_child(setup, i), &bounds);
        int dx = LV_MAX(120 - bounds.x1, bounds.x2 - 120);
        int dy = LV_MAX(120 - bounds.y1, bounds.y2 - 120);
        if (dx * dx + dy * dy > 110 * 110)
            fprintf(stderr, "setup label %u outside bezel: (%d,%d)-(%d,%d)\n",
                    (unsigned)i, bounds.x1, bounds.y1, bounds.x2, bounds.y2);
        assert(dx * dx + dy * dy <= 110 * 110);
    }
    assert(ui_screen_setup_set("Nexus-A19F", "short", "192.168.4.1") == -1);
    assert(!g_setup.password[0] && !*lv_label_get_text(g_setup.password_label));
    assert(ui_screen_setup_set("Nexus-A19F", "ABCDEFGH2345", "192.168.4.1") == 0);
    ui_screen_setup_clear();
    assert(!g_setup.password[0] && !*lv_label_get_text(g_setup.password_label));

    static const struct {
        uint16_t    id;
        const char *code;
        const char *desc;
    } faults[] = {
        { UI_HASH_ERR, "E-06", "Hashboard Fault" },
        { UI_FAN_STALL, "E-07", "Fan Stopped" },
        { UI_AGING_ERR, "E-08", "Aging Failed" },
        { UI_POWER_FAULT, "E-09", "Power Fault" },
    };
    for (unsigned i = 0; i < sizeof faults / sizeof faults[0]; i++) {
        render(faults[i].id);
        assert(lv_screen_active() == g_screens[SC_FAULT]);
        assert(!strcmp(lv_label_get_text(g_fault_code), faults[i].code));
        assert(!strcmp(lv_label_get_text(g_fault_desc), faults[i].desc));
    }
    assert(!strcmp(lv_label_get_text(lv_obj_get_child(g_screens[SC_FAULT], 0)), LV_SYMBOL_WARNING));

    render(UI_FAN_ERR);
    assert(lv_screen_active() == g_screens[SC_ERRORCODE]);
    assert(!strcmp(lv_label_get_text(g_errcode_label), "E-04"));
    assert(id_to_slot(UI_CHECK_POOL) == SC_CHECK_POOL);

    lv_obj_t *info     = make_screen();
    g_info.ip_label    = lv_label_create(info);
    g_info.hash_label  = lv_label_create(info);
    g_info.mode_label  = lv_label_create(info);
    g_info.power_label = lv_label_create(info);
    g_info.hash_arc    = make_arc(info, lv_color_hex(0xe2b020), 217);
    g_info.power_arc   = make_arc(info, lv_color_hex(0x24b7b1), 219);
    ui_summary fresh   = { "192.168.1.2", "1.23", "High", "140", 3500, 140,
          UI_RDY_HASH | UI_RDY_POWER, 0 };
    ui_screen_refresh(&fresh);
    render(UI_OFF);
    assert(!strcmp(lv_label_get_text(g_info.ip_label), "192.168.1.2"));
    assert(lv_arc_get_value(g_info.hash_arc) == 50 && lv_arc_get_value(g_info.power_arc) == 100);
    ui_summary stale = { "--", "--", "--", "--", 0, 0, 0, 0 };
    ui_screen_refresh(&stale);
    render(UI_OFF);
    assert(lv_arc_get_value(g_info.hash_arc) == 0 && lv_arc_get_value(g_info.power_arc) == 0);
    assert(!strcmp(lv_label_get_text(g_info.ip_label), "--"));
    assert(!strcmp(lv_label_get_text(g_info.hash_label), "--"));
    assert(!strcmp(lv_label_get_text(g_info.mode_label), "--"));
    assert(!strcmp(lv_label_get_text(g_info.power_label), "--"));

    g_screens[SC_POOL_SPLIT] = build_pools_face(0);
    g_screens[SC_SOLO_BEST] = build_pools_face(1);
    g_screens[SC_COOLING] = build_cooling();
    g_screens[SC_NEXUS_CLOCK] = build_nexus_clock();
    ui_summary mining = { .hottest=78, .target=80, .rpm=2400, .live_hash=1, .hashrate="6.02" };
    mining.pools.count = 3;
    mining.pools.rows[0] = (lcd_pool){ .slot=1, .percent=50, .coin="BTC", .best_coin="BTC", .ths=3.08, .best=1820000 };
    mining.pools.rows[1] = (lcd_pool){ .slot=2, .percent=25, .coin="DGB", .ths=1.47 };
    mining.pools.rows[2] = (lcd_pool){ .slot=3, .percent=25, .ths=-1 };
    render(UI_POOL_SPLIT);
    ui_screen_refresh(&mining);
    assert(strstr(lv_label_get_text(pool_face[0].value[1]), "DGB"));
    lv_tick_inc(3500);
    ui_screen_refresh(&mining);
    assert(strstr(lv_label_get_text(pool_face[0].value[0]), "Pool 3"));
    assert(!*lv_label_get_text(pool_face[0].value[1]));
    render(UI_COOLING);
    ui_screen_refresh(&mining);
    assert(!strcmp(lv_label_get_text(temp_value), "78°C"));
    assert(!strcmp(lv_label_get_text(rpm_value), "2400 RPM"));
    render(UI_NEXUS_CLOCK);
    ui_screen_refresh(&mining);
    assert(!strcmp(lv_label_get_text(clock_hash), "Total 6.02 TH/s"));
    render(UI_SOLO_BEST);
    ui_screen_refresh(&mining);
    assert(strstr(lv_label_get_text(pool_face[1].value[0]), "1.82M"));
    mining.pools.count=1;
    mining.pools.rows[0].new_best=1;
    ui_screen_refresh(&mining);
    assert(strstr(lv_label_get_text(pool_face[1].detail[0]), "New best"));
    lv_display_delete(display);
    lv_deinit();
    puts("fault code screens OK");
    return 0;
}
