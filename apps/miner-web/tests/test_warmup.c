// SPDX-License-Identifier: MIT
#include "warmup.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void contents(const char *path, char *data)
{
    FILE *fp = fopen(path, "r");
    assert(fp);
    size_t n = fread(data, 1, 1023, fp);
    data[n] = 0;
    fclose(fp);
}

int main(void)
{
    char dir[]="/tmp/nexus-warmup-XXXXXX", current[128], previous[128], data[1024];
    assert(mkdtemp(dir));
    snprintf(current,sizeof current,"%s/current",dir);
    snprintf(previous,sizeof previous,"%s/previous",dir);
    const char *a="00000000-0000-0000-0000-000000000001";
    const char *b="00000000-0000-0000-0000-000000000002";
    mw_telemetry sample={ .realtime="5.5", .clock_mhz="450", .power="125" };
    warmup_sample(current,previous,a,35,&sample);
    warmup_sample(current,previous,a,40,&sample);
    warmup_sample(current,previous,a,63,&sample);
    contents(current,data);
    assert(strstr(data,"35,5.500,450,125") && !strstr(data,"40,") && strstr(data,"63,"));
    assert(access(previous,F_OK));
    warmup_sample(current,previous,b,8,NULL);
    contents(previous,data);
    assert(!strncmp(data,a,36) && strstr(data,"63,"));
    warmup_sample(current,previous,b,34,&sample);
    warmup_sample(current,previous,b,1600,&sample);
    contents(current,data);
    assert(!strncmp(data,b,36) && strstr(data,"34,") && !strstr(data,"1600,"));
    unlink(current); unlink(previous); rmdir(dir);
    return 0;
}
