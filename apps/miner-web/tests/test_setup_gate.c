// SPDX-License-Identifier: MIT
#include "setup_gate.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    setup_gate g = {0}; char token[33], wrong[33];
    const char *form_type = "application/x-www-form-urlencoded;charset=UTF-8";
    assert(setup_gate_begin(&g, token) == 0 && strlen(token) == 32);
    assert(setup_gate_check(&g, "192.168.4.1", "192.168.4.1", "http://192.168.4.1", form_type, token));
    assert(setup_gate_check(&g, "192.168.4.1", "192.168.4.1:80", "http://192.168.4.1", form_type, token));
    memcpy(wrong, token, sizeof wrong); wrong[0] = wrong[0] == '0' ? '1' : '0';
    assert(!setup_gate_check(&g, "192.168.4.1", "192.168.4.1", "http://192.168.4.1", form_type, wrong));
    assert(!setup_gate_check(&g, "192.0.2.10", "192.168.4.1", "http://192.168.4.1", form_type, token));
    assert(!setup_gate_check(&g, "192.168.4.1", "example.com", "http://192.168.4.1", form_type, token));
    assert(!setup_gate_check(&g, "192.168.4.1", "192.168.4.1", "http://evil.example", form_type, token));
    assert(!setup_gate_check(&g, "192.168.4.1", "192.168.4.1", "http://192.168.4.1", "text/plain", token));
    setup_gate_end(&g);
    assert(!setup_gate_check(&g, "192.168.4.1", "192.168.4.1", "http://192.168.4.1", form_type, token));
    puts("Setup portal request gate tests passed");
    return 0;
}
