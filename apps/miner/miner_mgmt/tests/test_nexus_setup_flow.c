// SPDX-License-Identifier: MIT
#include "nexus_setup_flow.h"
#include <assert.h>
#include <stdio.h>

static void step(nexus_setup_flow *f, nexus_setup_event e, nexus_setup_state state, nexus_setup_action action)
{
    nexus_setup_action got;
    assert(nexus_setup_step(f, e, &got) == 0 && f->state == state && got == action);
}
int main(void)
{
    nexus_setup_flow f = { .state = NS_IDLE }; nexus_setup_action a;
    assert(nexus_setup_step(&f, NS_ASSOCIATED_WITH_IP, &a) == -1 && f.state == NS_IDLE);
    step(&f, NS_BEGIN, NS_STARTING_AP, NS_START_AP);
    step(&f, NS_SUCCESS, NS_READY, NS_NO_ACTION);
    step(&f, NS_SUBMIT, NS_STAGING, NS_STAGE_CREDENTIALS);
    step(&f, NS_FAILURE, NS_READY, NS_NO_ACTION);
    step(&f, NS_SUBMIT, NS_STAGING, NS_STAGE_CREDENTIALS);
    step(&f, NS_SUCCESS, NS_SWITCHING, NS_STOP_AP_AND_SELECT);
    step(&f, NS_SUCCESS, NS_JOINING, NS_NO_ACTION);
    assert(nexus_setup_step(&f, NS_SUCCESS, &a) == -1 && f.state == NS_JOINING);
    step(&f, NS_TIMEOUT, NS_RECOVERING, NS_RECOVER_PREVIOUS);
    step(&f, NS_SUCCESS, NS_STARTING_AP, NS_START_AP);
    step(&f, NS_SUCCESS, NS_READY, NS_NO_ACTION);
    step(&f, NS_SUBMIT, NS_STAGING, NS_STAGE_CREDENTIALS);
    step(&f, NS_SUCCESS, NS_SWITCHING, NS_STOP_AP_AND_SELECT);
    step(&f, NS_SUCCESS, NS_JOINING, NS_NO_ACTION);
    step(&f, NS_ASSOCIATED_WITH_IP, NS_COMMITTING, NS_COMMIT_NETWORK);
    step(&f, NS_SUCCESS, NS_CONNECTED, NS_SHOW_CONNECTED);
    f.state = NS_COMMITTING;
    step(&f, NS_UNCERTAIN, NS_ATTENTION, NS_REQUIRE_ATTENTION);
    assert(nexus_setup_step(&f, NS_SUCCESS, &a) == -1 && f.state == NS_ATTENTION);
    f.state = NS_READY;
    step(&f, NS_CANCEL, NS_RECOVERING, NS_RECOVER_PREVIOUS);
    step(&f, NS_SUCCESS, NS_IDLE, NS_SETUP_CLOSED);
    step(&f, NS_BEGIN, NS_STARTING_AP, NS_START_AP);
    step(&f, NS_FAILURE, NS_RECOVERING, NS_RECOVER_PREVIOUS);
    step(&f, NS_SUCCESS, NS_IDLE, NS_SETUP_CLOSED);
    step(&f, NS_BEGIN, NS_STARTING_AP, NS_START_AP);
    step(&f, NS_TIMEOUT, NS_ATTENTION, NS_REQUIRE_ATTENTION);
    puts("Wi-Fi setup flow tests passed");
    return 0;
}
