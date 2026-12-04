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

#include "ui_screen.h"
#include "ui_types.h"
#include "ui_dispatch.h"
#include "mc_paths.h"

#include "lvgl/lvgl.h"
#include "lvgl/src/drivers/display/fb/lv_linux_fbdev.h"

#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#define LCD_HOR_RES 240 /* screen width, pixels */
#define LCD_VER_RES 240 /* screen height, pixels */
#define BG_COLOR    0x0 /* screen background, RGB */

/* LVGL path of the LCD assets */
#define ROOT_PATH        "S:/mntapp/release/linux/resource/assets_lcd/"
#define PIC_PATH         ROOT_PATH "screen_pic/" /* full-screen images */
#define IMG_LOGO         PIC_PATH "nexus-logo.png"
#define IMG_BYE          PIC_PATH "bye.png" /* shutdown image */
#define IMG_CHECK_POOL   PIC_PATH "3.png"   /* pool inactive image */
#define IMG_CHECK_WIFI   PIC_PATH "4.png"   /* network lost image */
#define IMG_OVER_HOT     PIC_PATH "5.png"
#define IMG_ADAPTER      PIC_PATH "6.png" /* power adapter error image */
#define IMG_NIGHT        PIC_PATH "7.png"
#define IMG_START_MINING PIC_PATH "9.png"
#define IMG_FILTER       PIC_PATH "filter.png" /* dirty filter image */
#define IMG_NO_USB       PIC_PATH "no_usb.png" /* no network dongle image */

#define WATCH_PATH       ROOT_PATH "variant/watch/"       /* clock screen images */
#define IMG_WATCH_BG     WATCH_PATH "watch_bg.png"        /* clock face */
#define IMG_WATCH_CENTER WATCH_PATH "1x/watch_center.png" /* hand hub */
#define IMG_WATCH_HOUR   WATCH_PATH "1x/hour.png"
#define IMG_WATCH_MINUTE WATCH_PATH "1x/minute.png"
#define IMG_WATCH_SECOND WATCH_PATH "1x/second.png"

#define INFO_PATH      ROOT_PATH "variant/info/"     /* summary screen images */
#define IMG_INFO_BG    INFO_PATH "info_bg_3.png"     /* summary background */
#define IMG_INFO_MASK  INFO_PATH "qie/mask_3.png"    /* overlay drawn above the arcs */
#define IMG_ERR_WIFI   INFO_PATH "qie/wifi.png"      /* network lost icon */
#define IMG_ERR_BLUE   INFO_PATH "qie/bluetooth.png" /* BLE provisioning icon */
#define IMG_ERR_FILTER INFO_PATH "qie/filter.png"    /* dirty filter icon */

#define WALLPAPER_LV_DIR "S:" MM_CFGWR_WP_DIR "/" /* LVGL path of the wallpaper directory */

LV_FONT_DECLARE(clock_font_40);
#define FONT_SMALL (&lv_font_montserrat_12)
#define FONT_BOLD  (&lv_font_montserrat_16) /* hash rate font */
#define FONT_BIG   (&clock_font_40)         /* summary clock font */
#define FONT_LABEL (&lv_font_montserrat_32) /* error code font */

#define ARC_BUILT_VAL 55   /* initial arc value, 0..100 */
#define HASH_ARC_MAX  7000 /* hash rate at a full hash arc, GH/s */
#define POWER_ARC_MIN 10   /* power at an empty power arc, W */
#define POWER_ARC_MAX 140  /* power at a full power arc, W */

#define HOUR_PIC_OFFSET 900  /* hour hand image angle at 12 o'clock, 0.1 degree */
#define MIN_PIC_OFFSET  2700 /* minute hand image angle at 0 min, 0.1 degree */
#define SEC_PIC_OFFSET  1800 /* second hand image angle at 0 s, 0.1 degree */
#define MAX_ANGLE       3600 /* full turn, 0.1 degree */

enum {
    SC_INFO = 0, /* summary */
    SC_TIME,     /* clock */
    SC_HI,       /* boot splash */
    SC_BYE,      /* shutdown */
    SC_WALLPAPER,
    SC_BLACK,
    SC_CONFIG,     /* network provisioning */
    SC_CHECK_WIFI, /* network lost */
    SC_OVER_HOT,
    SC_ADAPTER, /* power adapter error */
    SC_NIGHT,
    SC_START_MINING,
    SC_FILTER, /* dirty filter */
    SC_ERRORCODE,
    SC_NO_USB,     /* no network dongle */
    SC_CHECK_POOL, /* pool inactive */
    SC_FAULT,      /* fault stop: icon, error code, description */
    SC_SETUP_HOTSPOT,
    SC_SETUP_RESTART,
    SC_SETUP_JOINING,
    SC_POOL_SPLIT, SC_COOLING, SC_NEXUS_CLOCK, SC_SOLO_BEST,
    SC_MAX,
};

typedef struct {
    lv_obj_t *hour;
    lv_obj_t *minute;
    lv_obj_t *second;
    lv_obj_t *month;
    lv_obj_t *day; /* day-of-month label */
    lv_obj_t *week;
} watch_t;

static lv_obj_t *g_screens[SC_MAX]; /* screen objects, by SC_* slot */

static struct {
    lv_obj_t *hash_arc;   /* hashrate gauge arc, 0..100 */
    lv_obj_t *power_arc;  /* power gauge arc, 0..100 */
    lv_obj_t *time_label; /* 12-hour clock label, "hh:mm:ss" */
    lv_obj_t *ampm_label; /* "AM" or "PM" label */
    lv_obj_t *week_label;
    lv_obj_t *month_label;
    lv_obj_t *day_label; /* day-of-month label */
    lv_obj_t *hash_label;
    lv_obj_t *power_label;
    lv_obj_t *ip_label;
    lv_obj_t *mode_label;
    lv_obj_t *bluetooth; /* BLE provisioning icon */
    lv_obj_t *filter;    /* dirty filter icon */
    lv_obj_t *wifi;      /* network lost icon */
} g_info;

static lv_obj_t *g_errcode_label;
static lv_obj_t *g_fault_code; /* error code label of SC_FAULT */
static lv_obj_t *g_fault_desc; /* description label of SC_FAULT */
static struct {
    lv_obj_t *ssid_label, *password_label, *address_label;
    char ssid[16], password[13], address[16];
} g_setup;

static watch_t g_watch;

static lv_obj_t *make_screen(void)
{
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_set_size(scr, LCD_HOR_RES, LCD_VER_RES);
    lv_obj_set_scrollbar_mode(scr, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_style_border_width(scr, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(scr, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(scr, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(scr, lv_color_hex(BG_COLOR), LV_PART_MAIN | LV_STATE_DEFAULT);
    return scr;
}

static lv_obj_t *make_label(lv_obj_t *parent, const lv_font_t *font, const char *text,
        uint32_t color)
{
    lv_obj_t *lab = lv_label_create(parent);
    lv_label_set_long_mode(lab, LV_LABEL_LONG_WRAP);
    lv_obj_set_scrollbar_mode(lab, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_style_border_width(lab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(lab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(lab, lv_color_hex(color), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(lab, font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(lab, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(lab, text);
    return lab;
}

static lv_obj_t *make_img(lv_obj_t *parent, const char *path)
{
    lv_obj_t *img = lv_image_create(parent);
    lv_image_set_src(img, path);
    lv_obj_align(img, LV_ALIGN_CENTER, 0, 0);
    return img;
}

static lv_obj_t *screen_img(const char *path)
{
    lv_obj_t *scr = make_screen();
    make_img(scr, path);
    return scr;
}

static lv_obj_t *screen_gif(const char *path)
{
    lv_obj_t *scr = make_screen();
    lv_obj_t *gif = lv_gif_create(scr);
    lv_gif_set_src(gif, path);
    if (lv_gif_is_loaded(gif)) {
        lv_obj_align(gif, LV_ALIGN_CENTER, 0, 0);
    } else {
        lv_obj_delete(gif);
        make_img(scr, IMG_LOGO);
    }
    return scr;
}

static lv_obj_t *screen_errorcode(const char *text)
{
    lv_obj_t *scr = make_screen();
    lv_obj_t *lab = make_label(scr, FONT_LABEL, text, 0xffffff);
    lv_obj_align(lab, LV_ALIGN_CENTER, 0, 0);
    g_errcode_label = lab;
    return scr;
}

static lv_obj_t *screen_fault(void)
{
    lv_obj_t *scr  = make_screen();
    lv_obj_t *icon = make_label(scr, FONT_LABEL, LV_SYMBOL_WARNING, 0xffffff);
    lv_obj_align(icon, LV_ALIGN_CENTER, 0, -50);
    g_fault_code = make_label(scr, FONT_LABEL, "", 0xffffff);
    lv_obj_align(g_fault_code, LV_ALIGN_CENTER, 0, 0);
    g_fault_desc = make_label(scr, FONT_BOLD, "", 0xffffff);
    lv_obj_align(g_fault_desc, LV_ALIGN_CENTER, 0, 40);
    return scr;
}

static lv_obj_t *screen_setup_status(const char *text)
{
    lv_obj_t *scr = make_screen();
    lv_obj_t *label = make_label(scr, FONT_BOLD, text, 0xffffff);
    lv_obj_center(label);
    return scr;
}

/* Static label buffers avoid LVGL allocating extra copies of the password. */
static lv_obj_t *screen_setup_hotspot(void)
{
    lv_obj_t *scr = make_screen();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x080e16), LV_PART_MAIN);
    lv_obj_set_style_pad_all(scr, 0, LV_PART_MAIN);
    lv_obj_t *title = make_label(scr, FONT_BOLD, "Nexus setup", 0x6ee7ed);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 32);
    const char *captions[] = { "Wi-Fi network", "Wi-Fi password", "Open in browser" };
    lv_obj_t **labels[] = { &g_setup.ssid_label, &g_setup.password_label, &g_setup.address_label };
    const int y[] = { 57, 102, 155 };
    for (int i = 0; i < 3; i++) {
        lv_obj_t *caption = make_label(scr, FONT_SMALL, captions[i], 0xa6b8ca);
        lv_obj_align(caption, LV_ALIGN_TOP_MID, 0, y[i]);
        *labels[i] = make_label(scr, FONT_BOLD, "", 0xffffff);
        lv_obj_align(*labels[i], LV_ALIGN_TOP_MID, 0, y[i] + 18);
    }
    lv_label_set_text_static(g_setup.ssid_label, g_setup.ssid);
    lv_label_set_text_static(g_setup.password_label, g_setup.password);
    lv_label_set_text_static(g_setup.address_label, g_setup.address);
    return scr;
}

static lv_obj_t *screen_setup_restart(void)
{
    lv_obj_t *scr = make_screen();
    lv_obj_t *title = make_label(scr, FONT_BOLD, "WI-FI SETUP", 0x6ee7ed);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 25);
    lv_obj_t *body = make_label(scr, FONT_SMALL,
            "Restart your miner.\nJoin the Wi-Fi shown\non the next startup.\n\nTap TP1 to cancel.", 0xffffff);
    lv_obj_align(body, LV_ALIGN_CENTER, 0, 10);
    return scr;
}

static void clear_setup_bytes(void *p, size_t n)
{
    volatile unsigned char *b = p;
    while (n--) *b++ = 0;
}

void ui_screen_setup_clear(void)
{
    clear_setup_bytes(g_setup.ssid, sizeof g_setup.ssid);
    clear_setup_bytes(g_setup.password, sizeof g_setup.password);
    clear_setup_bytes(g_setup.address, sizeof g_setup.address);
    if (g_setup.ssid_label) lv_label_set_text_static(g_setup.ssid_label, g_setup.ssid);
    if (g_setup.password_label) lv_label_set_text_static(g_setup.password_label, g_setup.password);
    if (g_setup.address_label) lv_label_set_text_static(g_setup.address_label, g_setup.address);
}

int ui_screen_setup_set(const char *ssid, const char *password, const char *address)
{
    ui_screen_setup_clear();
    if (!ssid || !password || !address || !g_setup.ssid_label ||
        !g_setup.password_label || !g_setup.address_label) return -1;
    size_t s = strnlen(ssid, sizeof g_setup.ssid);
    size_t p = strnlen(password, sizeof g_setup.password);
    size_t a = strnlen(address, sizeof g_setup.address);
    if (!s || s == sizeof g_setup.ssid || p < 8 || p == sizeof g_setup.password ||
        !a || a == sizeof g_setup.address) return -1;
    memcpy(g_setup.ssid, ssid, s + 1);
    memcpy(g_setup.password, password, p + 1);
    memcpy(g_setup.address, address, a + 1);
    lv_label_set_text_static(g_setup.ssid_label, g_setup.ssid);
    lv_label_set_text_static(g_setup.password_label, g_setup.password);
    lv_label_set_text_static(g_setup.address_label, g_setup.address);
    return 0;
}

static lv_obj_t *make_arc(lv_obj_t *parent, lv_color_t color, int size)
{
    lv_obj_t *arc = lv_arc_create(parent);
    lv_obj_set_style_arc_width(arc, 12, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(arc, 12, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(arc, 0, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, 0, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(arc, 0, LV_PART_KNOB);
    lv_obj_set_size(arc, size, size);
    lv_obj_set_style_arc_opa(arc, 0, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, color, LV_PART_INDICATOR);
    lv_obj_center(arc);
    lv_arc_set_change_rate(arc, 360);
    lv_arc_set_value(arc, ARC_BUILT_VAL);
    return arc;
}

static void arc_anim_exec(void *obj, int32_t v)
{
    lv_arc_set_value(obj, v);
}

static void arc_animate(lv_obj_t *arc, int *last, int val)
{
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, arc);
    lv_anim_set_exec_cb(&a, arc_anim_exec);
    lv_anim_set_time(&a, 500);
    lv_anim_set_values(&a, *last, val);
    lv_anim_start(&a);
    *last = val;
}

static void info_time_refresh(lv_event_t *event)
{
    static const char *month_str[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug",
        "Sep", "Oct", "Nov", "Dec" };
    static const char *week_str[]  = { "SU", "MO", "TU", "WE", "TH", "FR", "SA" };
    (void)event;

    char       systime[32] = { 0 };
    char       mday[4]     = { 0 };
    time_t     rawtime;
    struct tm *ti;
    time(&rawtime);
    ti = localtime(&rawtime);
    if (!ti)
        return;

    strftime(systime, sizeof(systime), "%I:%M:%S", ti);
    lv_label_set_text(g_info.time_label, systime);
    lv_label_set_text(g_info.month_label, month_str[ti->tm_mon]);
    snprintf(mday, sizeof(mday), "%02d", ti->tm_mday);
    lv_label_set_text(g_info.day_label, mday);
    lv_label_set_text(g_info.week_label, week_str[ti->tm_wday]);
    lv_label_set_text(g_info.ampm_label, ti->tm_hour < 12 ? "AM" : "PM");
}

static void refresh_timer_cb(lv_timer_t *timer)
{
    lv_obj_t *scr = lv_timer_get_user_data(timer);
    lv_obj_send_event(scr, LV_EVENT_REFRESH, NULL);
}

static lv_obj_t *build_info(void)
{
    lv_obj_t *scr       = screen_img(IMG_INFO_BG);
    lv_obj_t *hash_arc  = make_arc(scr, lv_color_hex(0xe2b020), 217);
    lv_obj_t *power_arc = make_arc(scr, lv_color_hex(0x24b7b1), 219);
    make_img(scr, IMG_INFO_MASK);

    lv_arc_set_mode(power_arc, LV_ARC_MODE_REVERSE);
    lv_arc_set_rotation(hash_arc, 200);
    lv_arc_set_bg_angles(hash_arc, 0, 130);
    lv_arc_set_rotation(power_arc, 30);
    lv_arc_set_bg_angles(power_arc, 0, 130);

    lv_obj_t *mode_label = make_label(scr, FONT_SMALL, "--", 0xdcdddd);
    lv_obj_align(mode_label, LV_ALIGN_CENTER, 0, -30);

    lv_obj_t *time_label = make_label(scr, FONT_BIG, "00:00:00", 0xffffff);
    lv_obj_align(time_label, LV_ALIGN_CENTER, 0, -2);

    lv_obj_t *ampm_label = make_label(scr, FONT_SMALL, "PM", 0xb4b5b5);
    lv_obj_align(ampm_label, LV_ALIGN_CENTER, -91, -10);

    lv_obj_t *week_label = make_label(scr, FONT_SMALL, "TU", 0xb4b5b5);
    lv_obj_align(week_label, LV_ALIGN_CENTER, -91, 10);

    lv_obj_t *day_label = make_label(scr, FONT_SMALL, "01", 0xb4b5b5);
    lv_obj_align(day_label, LV_ALIGN_CENTER, 90, -8);

    lv_obj_t *month_label = make_label(scr, FONT_SMALL, "Jan", 0xb4b5b5);
    lv_obj_align(month_label, LV_ALIGN_CENTER, 91, 8);

    lv_obj_t *wifi_img = make_img(scr, IMG_ERR_WIFI);
    lv_obj_align(wifi_img, LV_ALIGN_CENTER, 0, 33);
    lv_obj_add_flag(wifi_img, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *blue_img = make_img(scr, IMG_ERR_BLUE);
    lv_obj_align(blue_img, LV_ALIGN_CENTER, -20, 33);
    lv_obj_add_flag(blue_img, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *filter_img = make_img(scr, IMG_ERR_FILTER);
    lv_obj_align(filter_img, LV_ALIGN_CENTER, 25, 33);
    lv_obj_add_flag(filter_img, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *hash_label = make_label(scr, FONT_BOLD, "0.00", 0xdaa603);
    lv_obj_align(hash_label, LV_ALIGN_CENTER, 0, -65);

    lv_obj_t *power_label = make_label(scr, FONT_SMALL, "0", 0xffffff);
    lv_obj_align(power_label, LV_ALIGN_CENTER, -2, 83);

    lv_obj_t *ip_label = make_label(scr, FONT_SMALL, "0.0.0.0", 0x26b8b1);
    lv_obj_align(ip_label, LV_ALIGN_CENTER, 10, 65);

    g_info.hash_arc    = hash_arc;
    g_info.power_arc   = power_arc;
    g_info.hash_label  = hash_label;
    g_info.power_label = power_label;
    g_info.ip_label    = ip_label;
    g_info.mode_label  = mode_label;
    g_info.time_label  = time_label;
    g_info.month_label = month_label;
    g_info.day_label   = day_label;
    g_info.ampm_label  = ampm_label;
    g_info.week_label  = week_label;
    g_info.bluetooth   = blue_img;
    g_info.filter      = filter_img;
    g_info.wifi        = wifi_img;

    lv_obj_add_event_cb(scr, info_time_refresh, LV_EVENT_REFRESH, NULL);
    lv_obj_send_event(scr, LV_EVENT_REFRESH, NULL);
    lv_timer_create(refresh_timer_cb, 1000, scr);
    return scr;
}

static void watch_refresh(lv_event_t *event)
{
    static const char *month_str[] = { "JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG",
        "SEP", "OCT", "NOV", "DEC" };
    static const char *week_str[]  = { "SUN", "MO", "TU", "WE", "TH", "FR", "SAT" };
    (void)event;

    time_t     rawtime;
    struct tm *ti;
    char       mday[16] = { 0 };
    time(&rawtime);
    ti = localtime(&rawtime);
    if (!ti)
        return;

    int32_t hour_angle = ((ti->tm_hour % 12) * 300 + HOUR_PIC_OFFSET + ti->tm_min * 5) % MAX_ANGLE;
    int32_t min_angle  = (ti->tm_min * 60 + MIN_PIC_OFFSET) % MAX_ANGLE;
    int32_t sec_angle  = (ti->tm_sec * 60 + SEC_PIC_OFFSET) % MAX_ANGLE;
    lv_image_set_rotation(g_watch.second, sec_angle);
    lv_image_set_rotation(g_watch.minute, min_angle);
    lv_image_set_rotation(g_watch.hour, hour_angle);
    lv_label_set_text(g_watch.month, month_str[ti->tm_mon]);
    snprintf(mday, sizeof(mday), "%d", ti->tm_mday);
    lv_label_set_text(g_watch.day, mday);
    lv_label_set_text(g_watch.week, week_str[ti->tm_wday]);
}

static lv_obj_t *build_watch(void)
{
    lv_obj_t *scr = screen_img(IMG_WATCH_BG);
    make_img(scr, IMG_WATCH_CENTER);
    lv_obj_t *hour = make_img(scr, IMG_WATCH_HOUR);
    lv_obj_align(hour, LV_ALIGN_CENTER, -18, 0);
    lv_obj_t *minute = make_img(scr, IMG_WATCH_MINUTE);
    lv_obj_align(minute, LV_ALIGN_CENTER, 30, 0);
    lv_obj_t *second = make_img(scr, IMG_WATCH_SECOND);
    lv_obj_align(second, LV_ALIGN_CENTER, -1, 30);

    lv_obj_t *month = make_label(scr, FONT_SMALL, "OCT", 0xb5b5b5);
    lv_obj_align(month, LV_ALIGN_CENTER, 60, -15);
    lv_obj_t *day = make_label(scr, FONT_SMALL, "01", 0xb5b5b5);
    lv_obj_align(day, LV_ALIGN_CENTER, 60, 0);
    lv_obj_t *week = make_label(scr, FONT_SMALL, "TU", 0xb5b5b5);
    lv_obj_align(week, LV_ALIGN_CENTER, 60, 15);

    lv_image_set_pivot(second, 1, 20);
    lv_image_set_pivot(hour, 35, 1);
    lv_image_set_pivot(minute, 0, 2);

    g_watch.hour   = hour;
    g_watch.minute = minute;
    g_watch.second = second;
    g_watch.month  = month;
    g_watch.day    = day;
    g_watch.week   = week;

    lv_obj_add_event_cb(scr, watch_refresh, LV_EVENT_REFRESH, NULL);
    lv_obj_send_event(scr, LV_EVENT_REFRESH, NULL);
    lv_timer_create(refresh_timer_cb, 1000, scr);
    return scr;
}

static const char *wallpaper_src(int *is_gif)
{
    static char path[sizeof WALLPAPER_LV_DIR + NAME_MAX];
    *is_gif = 0;
    DIR *d  = opendir(MM_CFGWR_WP_DIR);
    if (!d)
        return NULL;
    const char    *found = NULL;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        const char *dot = strrchr(e->d_name, '.');
        if (!dot)
            continue;
        int gif = strcasecmp(dot, ".gif") == 0;
        if (!gif && strcasecmp(dot, ".png") != 0 && strcmp(dot, ".bmp") != 0)
            continue;
        snprintf(path, sizeof path, "%s%s", WALLPAPER_LV_DIR, e->d_name);
        found   = path;
        *is_gif = gif;
        break;
    }
    closedir(d);
    return found;
}

static lv_obj_t *screen_wallpaper(void)
{
    int         gif = 0;
    const char *wp  = wallpaper_src(&gif);
    if (!wp)
        return screen_img(IMG_LOGO);
    return gif ? screen_gif(wp) : screen_img(wp);
}

static const uint32_t lane_colors[] = {0xffb742, 0x67e6a1, 0x50caff, 0xb59bff};
static struct {
    lv_obj_t *title, *value[2], *detail[2], *footer, *arc[4];
} pool_face[2];
static lv_obj_t *temp_value, *target_value, *rpm_value, *temp_arc, *target_tick;
static lv_obj_t *clock_value, *clock_period, *clock_hash;
static uint16_t visible_face;
static uint32_t face_entered;

static lv_obj_t *face_label(lv_obj_t *parent, const lv_font_t *font, int y, const char *text,
                            uint32_t color)
{
    lv_obj_t *obj = make_label(parent, font, text, color);
    lv_obj_align(obj, LV_ALIGN_CENTER, 0, y);
    return obj;
}

static void face_scale(lv_obj_t *obj, int zoom)
{
    lv_obj_set_style_transform_pivot_x(obj, lv_pct(50), 0);
    lv_obj_set_style_transform_pivot_y(obj, lv_pct(50), 0);
    lv_obj_set_style_transform_scale_x(obj, zoom, 0);
    lv_obj_set_style_transform_scale_y(obj, zoom, 0);
}

static lv_obj_t *ring_segment(lv_obj_t *screen, uint32_t color)
{
    lv_obj_t *arc = make_arc(screen, lv_color_hex(color), 230);
    lv_obj_set_style_arc_width(arc, 5, LV_PART_INDICATOR);
    lv_arc_set_rotation(arc, 90);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    return arc;
}

static lv_obj_t *build_pools_face(int best)
{
    lv_obj_t *screen = make_screen();
    if (!best)
        for (int i=0; i<4; i++) pool_face[best].arc[i] = ring_segment(screen, lane_colors[i]);
    pool_face[best].title = face_label(screen, FONT_BOLD, -72, best ? "SOLO BEST" : "POOLS", 0xffffff);
    for (int i=0; i<2; i++) {
        pool_face[best].value[i] = face_label(screen, FONT_BOLD, -33 + 59*i, "", 0xffffff);
        pool_face[best].detail[i] = face_label(screen, FONT_SMALL, -12 + 59*i, "", 0xbad0d5);
    }
    pool_face[best].footer = face_label(screen, FONT_SMALL, 77, "", 0xbad0d5);
    return screen;
}

static lv_obj_t *build_cooling(void)
{
    lv_obj_t *screen = make_screen();
    temp_arc = ring_segment(screen, 0x2de5eb);
    target_tick = ring_segment(screen, 0xffffff);
    face_label(screen, FONT_BOLD, -65, "COOLING", 0xffffff);
    temp_value = face_label(screen, FONT_LABEL, -10, "--", 0x2de5eb);
    face_scale(temp_value, 375);
    target_value = face_label(screen, FONT_BOLD, 27, "", 0xffffff);
    rpm_value = face_label(screen, FONT_BOLD, 64, "", 0xffffff);
    return screen;
}

static lv_obj_t *build_nexus_clock(void)
{
    lv_obj_t *screen = make_screen();
    lv_obj_t *logo = make_img(screen, IMG_LOGO);
    lv_image_set_scale(logo, 115);
    lv_obj_align(logo, LV_ALIGN_CENTER, 0, -65);
    clock_value = face_label(screen, FONT_BIG, 2, "--:--", 0xffffff);
    face_scale(clock_value, 354);
    clock_period = face_label(screen, FONT_BOLD, 35, "", 0xffffff);
    clock_hash = face_label(screen, FONT_BOLD, 68, "Total -- TH/s", 0xffffff);
    return screen;
}

static void difficulty_text(char *buf, size_t cap, double diff)
{
    static const char *suffix[] = {"", "K", "M", "G", "T", "P", "E"};
    unsigned i = 0;
    while (diff >= 1000 && i < 6) { diff /= 1000; i++; }
    if (diff <= 0) snprintf(buf, cap, "--");
    else snprintf(buf, cap, "%.3g%s", diff, suffix[i]);
}

static void refresh_pools(const lcd_pools *pools, int best)
{
    unsigned count = pools->count <= 4 ? pools->count : 0;
    unsigned first = count > 2 && (lv_tick_elaps(face_entered) / 6000) % 2 ? 2 : 0;
    char buf[64], metric[20], name[16], footer[48] = "";
    unsigned degrees = 0;
    if (!best) {
        for (unsigned i=0; i<4; i++) {
            unsigned end = degrees + (i<count ? pools->rows[i].percent : 0);
            lv_obj_t *arc = pool_face[0].arc[i];
            if (end > degrees && end <= 100) {
                lv_arc_set_angles(arc, degrees*360/100, end*360/100-1);
                lv_obj_remove_flag(arc, LV_OBJ_FLAG_HIDDEN);
            } else lv_obj_add_flag(arc, LV_OBJ_FLAG_HIDDEN);
            degrees = end;
        }
        lv_label_set_text(pool_face[0].title, degrees ? "POOL SPLIT" : "POOLS");
    }
    time_t now = time(NULL);
    for (unsigned j=0; j<2; j++) {
        lv_obj_t *value = pool_face[best].value[j], *detail = pool_face[best].detail[j];
        if (first+j >= count) {
            lv_label_set_text(value, !count && !j ? "Waiting for pools" : "");
            lv_label_set_text(detail, "");
            continue;
        }
        const lcd_pool *row = &pools->rows[first+j];
        unsigned slot = row->slot >= 1 && row->slot <= 4 ? row->slot : first+j+1;
        const char *coin = best && row->best > 0 ? row->best_coin : row->coin;
        if (coin[0]) snprintf(name, sizeof name, "%s", coin);
        else snprintf(name, sizeof name, "Pool %u", slot);
        if (best) difficulty_text(metric, sizeof metric, row->best);
        else if (row->ths >= 1) snprintf(metric, sizeof metric, "%.2f TH/s", row->ths);
        else if (row->ths >= 0) snprintf(metric, sizeof metric, "%.0f GH/s", row->ths*1000);
        else strcpy(metric, "-- TH/s");
        int single = count == 1;
        lv_obj_set_style_text_font(value, single ? FONT_LABEL : FONT_BOLD, 0);
        face_scale(value, !single && strlen(name)<=4 && strlen(metric)<=10 ? 307 : 256);
        lv_obj_align(value, LV_ALIGN_CENTER, 0, single ? -10 : -33 + 59*(int)j);
        lv_obj_align(detail, LV_ALIGN_CENTER, 0, single ? 32 : -12 + 59*(int)j);
        if (single) snprintf(buf, sizeof buf, "%s", metric);
        else snprintf(buf, sizeof buf, "%s  %s", name, metric);
        lv_label_set_text(value, buf);
        lv_obj_set_style_text_color(value, lv_color_hex(lane_colors[first+j]), 0);
        if (best)
            snprintf(buf, sizeof buf, "%s%s", name, row->new_best ? "  New best!" : "");

        else if (row->accepted_at && now >= (time_t)row->accepted_at) {
            unsigned age = (unsigned)(now-row->accepted_at);
            snprintf(buf, sizeof buf, "Last share %u%s", age<60 ? age : age/60, age<60 ? "s" : "m");
        } else snprintf(buf, sizeof buf, "%s", row->active ? "Awaiting share" : "No recent share");
        if (single && !best) {
            char info[40];
            snprintf(info, sizeof info, "%.8s  %.24s", name, buf);
            lv_label_set_text(detail, info);
        } else if (best && !single && !row->new_best) {
            snprintf(buf, sizeof buf, "Pool %u", slot);
            lv_label_set_text(detail, buf);
        } else lv_label_set_text(detail, buf);
    }
    if (best) strcpy(footer, "Best since boot");
    else if (degrees) {
        for (unsigned i=0; i<count; i++) {
            size_t n = strlen(footer);
            snprintf(footer+n, sizeof footer-n, "%s%u%%", i ? " / " : "", pools->rows[i].percent);
        }
    } else if (count) strcpy(footer, "Failover mode");
    lv_label_set_text(pool_face[best].footer, footer);
}

static void refresh_face(const ui_summary *s)
{
    char buf[40];
    if (visible_face == UI_POOL_SPLIT || visible_face == UI_SOLO_BEST)
        refresh_pools(&s->pools, visible_face == UI_SOLO_BEST);
    if (visible_face == UI_NEXUS_CLOCK) {
        time_t now = time(NULL);
        struct tm local;
        if (localtime_r(&now, &local)) {
            strftime(buf, sizeof buf, "%I:%M", &local);
            lv_label_set_text(clock_value, buf);
            lv_label_set_text(clock_period, local.tm_hour < 12 ? "AM" : "PM");
        }
        snprintf(buf, sizeof buf, "Total %s TH/s", s->live_hash ? s->hashrate : "--");
        lv_label_set_text(clock_hash, buf);
    }
    if (visible_face == UI_COOLING) {
        if (s->hottest >= 0) snprintf(buf, sizeof buf, "%d°C", s->hottest);
        else strcpy(buf, "--°C");
        lv_label_set_text(temp_value, buf);
        if (s->target > 0) snprintf(buf, sizeof buf, "Target %d°C", s->target);
        else strcpy(buf, "Target --");
        lv_label_set_text(target_value, buf);
        if (s->rpm >= 0) snprintf(buf, sizeof buf, "%d RPM", s->rpm);
        else strcpy(buf, "-- RPM");
        lv_label_set_text(rpm_value, buf);
        int temp = LV_CLAMP(0, s->hottest, 120), target = LV_CLAMP(0, s->target, 120);
        lv_arc_set_rotation(temp_arc, 135);
        lv_arc_set_angles(temp_arc, 0, temp*270/120);
        lv_arc_set_rotation(target_tick, 135);
        lv_arc_set_angles(target_tick, target*270/120, target*270/120+2);
        if (s->target) lv_obj_remove_flag(target_tick, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(target_tick, LV_OBJ_FLAG_HIDDEN);
    }
}

int ui_screen_init(void)
{
    memset(g_screens, 0, sizeof(g_screens));
    memset(&g_info, 0, sizeof(g_info));
    memset(&g_setup, 0, sizeof(g_setup));

    lv_init();

    lv_display_t *disp = lv_linux_fbdev_create();
    if (!disp)
        return -1;
    lv_linux_fbdev_set_file(disp, "/dev/fb0");

    g_screens[SC_POOL_SPLIT] = build_pools_face(0);
    g_screens[SC_SOLO_BEST] = build_pools_face(1);
    g_screens[SC_COOLING] = build_cooling();
    g_screens[SC_NEXUS_CLOCK] = build_nexus_clock();
    g_screens[SC_INFO]         = build_info();
    g_screens[SC_TIME]         = build_watch();
    g_screens[SC_HI]           = screen_img(IMG_LOGO);
    g_screens[SC_BYE]          = screen_img(IMG_BYE);
    g_screens[SC_WALLPAPER]    = screen_wallpaper();
    g_screens[SC_BLACK]        = make_screen();
    g_screens[SC_CONFIG]       = screen_setup_status("Waiting for Wi-Fi\nsetup network");
    g_screens[SC_CHECK_WIFI]   = screen_img(IMG_CHECK_WIFI);
    g_screens[SC_OVER_HOT]     = screen_img(IMG_OVER_HOT);
    g_screens[SC_ADAPTER]      = screen_img(IMG_ADAPTER);
    g_screens[SC_NIGHT]        = screen_img(IMG_NIGHT);
    g_screens[SC_START_MINING] = screen_img(IMG_START_MINING);
    g_screens[SC_FILTER]       = screen_img(IMG_FILTER);
    g_screens[SC_ERRORCODE]    = screen_errorcode("");
    g_screens[SC_NO_USB]       = screen_img(IMG_NO_USB);
    g_screens[SC_CHECK_POOL]   = screen_img(IMG_CHECK_POOL);
    g_screens[SC_FAULT]        = screen_fault();
    g_screens[SC_SETUP_HOTSPOT] = screen_setup_hotspot();
    g_screens[SC_SETUP_RESTART] = screen_setup_restart();
    g_screens[SC_SETUP_JOINING] = screen_setup_status("Connecting to\nhome Wi-Fi");

    lv_screen_load_anim(g_screens[SC_BLACK], LV_SCR_LOAD_ANIM_FADE_IN, 0, 0, false);
    return 0;
}

void ui_screen_deinit(void)
{
    ui_screen_setup_clear();
    lv_deinit();
    memset(g_screens, 0, sizeof(g_screens));
    memset(&g_setup, 0, sizeof(g_setup));
}

static int id_to_slot(uint16_t id)
{
    switch (id) {
    case UI_OFF:
        return SC_BLACK;
    case UI_POOL_SPLIT: return SC_POOL_SPLIT;
    case UI_COOLING: return SC_COOLING;
    case UI_NEXUS_CLOCK: return SC_NEXUS_CLOCK;
    case UI_SOLO_BEST: return SC_SOLO_BEST;
    case UI_SUMMARY:
        return SC_INFO;
    case UI_TIME:
        return SC_TIME;
    case UI_WALLPAPER:
        return SC_WALLPAPER;
    case UI_CONFIG_NETWORK:
        return SC_CONFIG;
    case UI_SETUP_HOTSPOT:
        return SC_SETUP_HOTSPOT;
    case UI_SETUP_RESTART:
        return SC_SETUP_RESTART;
    case UI_SETUP_JOINING:
        return SC_SETUP_JOINING;
    case UI_LOST_CONNECT:
        return SC_CHECK_WIFI;
    case UI_POWER_ERR:
        return SC_ADAPTER;
    case UI_FAN_ERR:
        return SC_ERRORCODE;
    case UI_OVERHOT:
        return SC_OVER_HOT;
    case UI_FILTER_DIRTY:
        return SC_FILTER;
    case UI_USB_DEVICE:
        return SC_NO_USB;
    case UI_MINING:
        return SC_START_MINING;
    case UI_HI:
        return SC_HI;
    case UI_BYE:
        return SC_BYE;
    case UI_BLACK:
        return SC_BLACK;
    case UI_NIGHT:
        return SC_NIGHT;
    case UI_HASH_ERR:
    case UI_FAN_STALL:
    case UI_AGING_ERR:
    case UI_POWER_FAULT:
        return SC_FAULT;
    case UI_CHECK_POOL:
        return SC_CHECK_POOL;
    default:
        return -1;
    }
}

void ui_screen_render(uint16_t id)
{
    int slot = id_to_slot(id);
    if (slot < 0 || !g_screens[slot])
        return;

    visible_face = id;
    face_entered = lv_tick_get();
    const char *code, *desc;
    if (ui_errcode(id, &code, &desc) == 0) {
        if (slot == SC_ERRORCODE && g_errcode_label) {
            lv_label_set_text(g_errcode_label, code);
        } else if (slot == SC_FAULT && g_fault_code && g_fault_desc) {
            lv_label_set_text(g_fault_code, code);
            lv_label_set_text(g_fault_desc, desc);
        }
    }

    uint32_t              t = 1000, delay = 100;
    lv_screen_load_anim_t anim = LV_SCR_LOAD_ANIM_FADE_IN;
    if (slot == SC_BLACK) {
        t     = 0;
        delay = 0;
        anim  = LV_SCR_LOAD_ANIM_NONE;
    }
    lv_screen_load_anim(g_screens[slot], anim, t, delay, false);
}

void ui_screen_reload_wallpaper(void)
{
    lv_obj_t *fresh = screen_wallpaper();
    if (!fresh)
        return;
    lv_obj_t *old           = g_screens[SC_WALLPAPER];
    g_screens[SC_WALLPAPER] = fresh;

    if (old && lv_screen_active() == old)
        lv_screen_load_anim(fresh, LV_SCR_LOAD_ANIM_FADE_IN, 1000, 100, true);
    else if (old)
        lv_obj_delete(old);
}

static void set_flag(lv_obj_t *obj, int shown)
{
    if (!obj)
        return;
    if (shown)
        lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

void ui_screen_refresh(const ui_summary *s)
{
    if (!s)
        return;

    refresh_face(s);
    static int hash_arc_last  = ARC_BUILT_VAL;
    static int power_arc_last = ARC_BUILT_VAL;

    if (g_info.ip_label)
        lv_label_set_text(g_info.ip_label, s->ip);
    if (g_info.hash_label)
        lv_label_set_text(g_info.hash_label, s->hashrate);
    if (g_info.mode_label)
        lv_label_set_text(g_info.mode_label, s->level);
    if (g_info.power_label)
        lv_label_set_text(g_info.power_label, s->power);

    if (g_info.hash_arc)
        arc_animate(g_info.hash_arc, &hash_arc_last,
                (s->ready & UI_RDY_HASH) ? lv_map(s->ghs, 0, HASH_ARC_MAX, 0, 100) : 0);
    if (g_info.power_arc)
        arc_animate(g_info.power_arc, &power_arc_last,
                (s->ready & UI_RDY_POWER) ? lv_map(s->watt, POWER_ARC_MIN, POWER_ARC_MAX, 0, 100) :
                                            0);

    set_flag(g_info.bluetooth, s->err_flag & (0x1 << UI_ERR_BLUETOOTH));
    set_flag(g_info.wifi, s->err_flag & (0x1 << UI_ERR_WIFI));
    set_flag(g_info.filter, s->err_flag & (0x1 << UI_ERR_FILTER));
}
