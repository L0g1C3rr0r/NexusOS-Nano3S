// SPDX-License-Identifier: MIT
#include "ini_file.h"
#include "pool_config.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    const char *path="nexus-seed-test.conf";
    unlink(path);
    assert(ini_file_seed(path,NEXUS_FACTORY_POOL)==1);
    pool_set pools; pool_init(&pools,1000,60000);
    assert(pool_config_load(&pools,path)==1);
    assert(!strcmp(pools.pools[0].url,"stratum+tcp://us.nexus-pool.com:3333"));
    assert(!strcmp(pools.pools[0].user,"bc1qs0q0v2jphcaklxgnt9sg67p8vqerarvgm9eqah.defaultworker"));
    assert(!strcmp(pools.pools[0].pass,"x"));
    FILE *f=fopen(path,"w"); assert(f);
    assert(fputs("{\"pools\":{\"pool0\":{\"url\":\"stratum+tcp://custom:3333\",\"user\":\"mine\",\"pass\":\"custom-password\"}}}",f)>=0);
    assert(fclose(f)==0);
    assert(ini_file_seed(path,NEXUS_FACTORY_POOL)==0);
    pool_init(&pools,1000,60000);
    assert(pool_config_load(&pools,path)==1 && !strcmp(pools.pools[0].url,"stratum+tcp://custom:3333"));
    assert(!strcmp(pools.pools[0].user,"mine"));
    assert(!strcmp(pools.pools[0].pass,"custom-password"));
    unlink(path); unlink("nexus-seed-test.conf.lock");
    puts("First-boot pool default preserves an existing user pool");
    return 0;
}
