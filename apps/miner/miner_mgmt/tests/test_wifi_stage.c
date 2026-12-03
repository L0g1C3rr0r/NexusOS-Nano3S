#include "wifi_stage.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

typedef struct { int calls, fail_at, removed, fail_remove, uncertain; } fake;
static int add(void *ctx, unsigned *id) { fake *f = ctx; f->calls++; *id = 7; return f->fail_at == f->calls ? -1 : 0; }
static int psk(void *ctx, unsigned id) { fake *f = ctx; assert(id == 7); f->calls++; return f->fail_at == f->calls ? -1 : 0; }
static int set(void *ctx, unsigned id, const char *field, const char *value) {
    fake *f = ctx; assert(id == 7 && (!strcmp(field, "ssid") || !strcmp(field, "psk")));
    assert(strstr(value, "password") == NULL); f->calls++;
    return f->fail_at == f->calls ? (f->uncertain ? -2 : -1) : 0;
}
static int remove_net(void *ctx, unsigned id) { fake *f = ctx; assert(id == 7); f->removed++; return f->fail_remove ? -1 : 0; }

int main(void)
{
    const wifi_stage_ops ops = {add, psk, set, remove_net};
    fake f = {0}; unsigned id;
    assert(wifi_stage_personal(&ops, &f, (const unsigned char *)"IEEE", 4, "password", 8, &id) == 0);
    assert(id == 7 && f.calls == 4 && !f.removed);
    f = (fake){.fail_at=4};
    assert(wifi_stage_personal(&ops, &f, (const unsigned char *)"IEEE", 4, "password", 8, &id) == -1);
    assert(id == UINT_MAX && f.removed == 1);
    f = (fake){.fail_at=1};
    assert(wifi_stage_personal(&ops, &f, (const unsigned char *)"IEEE", 4, "password", 8, &id) == -1);
    assert(id == UINT_MAX && f.removed == 1);
    f = (fake){.fail_at=4, .fail_remove=1};
    assert(wifi_stage_personal(&ops, &f, (const unsigned char *)"IEEE", 4, "password", 8, &id) == -2);
    assert(id == 7 && f.removed == 1);
    f = (fake){.fail_at=4, .uncertain=1};
    assert(wifi_stage_personal(&ops, &f, (const unsigned char *)"IEEE", 4, "password", 8, &id) == -2);
    assert(id == UINT_MAX && f.removed == 1);
    f = (fake){0};
    assert(wifi_stage_personal(&ops, &f, (const unsigned char *)"IEEE", 4, "short", 5, &id) == -1);
    assert(!f.calls && id == UINT_MAX);
    puts("Wi-Fi staged-credentials prototype tests passed");
    return 0;
}
