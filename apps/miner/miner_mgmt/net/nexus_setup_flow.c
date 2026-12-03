// SPDX-License-Identifier: MIT
#include "nexus_setup_flow.h"

int nexus_setup_step(nexus_setup_flow *f, nexus_setup_event event, nexus_setup_action *action)
{
    if (!f || !action) return -1;
    *action = NS_NO_ACTION;
    if ((event == NS_UNCERTAIN || (event == NS_TIMEOUT &&
        (f->state == NS_STARTING_AP || f->state == NS_STAGING ||
         f->state == NS_SWITCHING || f->state == NS_COMMITTING))) &&
        f->state != NS_IDLE && f->state != NS_CONNECTED &&
        f->state != NS_ATTENTION) {
        f->state = NS_ATTENTION;
        *action = NS_REQUIRE_ATTENTION;
        return 0;
    }
    switch (f->state) {
    case NS_IDLE:
        if (event != NS_BEGIN) break;
        f->state = NS_STARTING_AP; *action = NS_START_AP; return 0;
    case NS_STARTING_AP:
        if (event == NS_SUCCESS) { f->state = NS_READY; return 0; }
        if (event == NS_FAILURE) { f->retry_ap = 0; f->state = NS_RECOVERING; *action = NS_RECOVER_PREVIOUS; return 0; }
        break;
    case NS_READY:
        if (event == NS_SUBMIT) { f->state = NS_STAGING; *action = NS_STAGE_CREDENTIALS; return 0; }
        if (event == NS_CANCEL) { f->retry_ap = 0; f->state = NS_RECOVERING; *action = NS_RECOVER_PREVIOUS; return 0; }
        break;
    case NS_STAGING:
        if (event == NS_SUCCESS) { f->state = NS_SWITCHING; *action = NS_STOP_AP_AND_SELECT; return 0; }
        if (event == NS_FAILURE) { f->state = NS_READY; return 0; }
        break;
    case NS_SWITCHING:
        if (event == NS_SUCCESS) { f->state = NS_JOINING; return 0; }
        if (event == NS_FAILURE) { f->retry_ap = 1; f->state = NS_RECOVERING; *action = NS_RECOVER_PREVIOUS; return 0; }
        break;
    case NS_JOINING:
        if (event == NS_ASSOCIATED_WITH_IP) { f->state = NS_COMMITTING; *action = NS_COMMIT_NETWORK; return 0; }
        if (event == NS_FAILURE || event == NS_TIMEOUT || event == NS_CANCEL) {
            f->retry_ap = event != NS_CANCEL; f->state = NS_RECOVERING; *action = NS_RECOVER_PREVIOUS; return 0;
        }
        break;
    case NS_COMMITTING:
        if (event == NS_SUCCESS) { f->state = NS_CONNECTED; *action = NS_SHOW_CONNECTED; return 0; }
        if (event == NS_FAILURE) { f->retry_ap = 1; f->state = NS_RECOVERING; *action = NS_RECOVER_PREVIOUS; return 0; }
        break;
    case NS_RECOVERING:
        if (event == NS_SUCCESS) {
            f->state = f->retry_ap ? NS_STARTING_AP : NS_IDLE;
            *action = f->retry_ap ? NS_START_AP : NS_SETUP_CLOSED;
            f->retry_ap = 0;
            return 0;
        }
        if (event == NS_FAILURE || event == NS_TIMEOUT) {
            f->state = NS_ATTENTION; *action = NS_REQUIRE_ATTENTION; return 0;
        }
        break;
    case NS_CONNECTED:
    case NS_ATTENTION:
        break;
    }
    return -1;
}
