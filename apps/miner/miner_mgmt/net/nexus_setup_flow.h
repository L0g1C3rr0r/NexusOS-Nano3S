// SPDX-License-Identifier: MIT
#ifndef NEXUS_SETUP_FLOW_H
#define NEXUS_SETUP_FLOW_H

/* Side effects are supplied by a future radio owner. Every completion event
 * must reflect an observed result, not merely a dispatched request. */
typedef enum {
    NS_IDLE, NS_STARTING_AP, NS_READY, NS_STAGING, NS_SWITCHING,
    NS_JOINING, NS_COMMITTING, NS_RECOVERING, NS_CONNECTED, NS_ATTENTION
} nexus_setup_state;
typedef enum {
    NS_BEGIN, NS_SUCCESS, NS_FAILURE, NS_UNCERTAIN, NS_SUBMIT,
    NS_ASSOCIATED_WITH_IP, NS_TIMEOUT, NS_CANCEL
} nexus_setup_event;
typedef enum {
    NS_NO_ACTION, NS_START_AP, NS_STAGE_CREDENTIALS, NS_STOP_AP_AND_SELECT,
    NS_COMMIT_NETWORK, NS_RECOVER_PREVIOUS, NS_SHOW_CONNECTED, NS_REQUIRE_ATTENTION,
    NS_SETUP_CLOSED
} nexus_setup_action;
typedef struct { nexus_setup_state state; int retry_ap; } nexus_setup_flow;

/* For NS_STAGING, NS_FAILURE must mean that cleanup succeeded. For commit,
 * NS_FAILURE must mean that persistent configuration definitely did not change.
 * Ambiguous results always use NS_UNCERTAIN. Timeout and cancel while joining
 * require recovery; only an association with a fresh DHCP address can commit. */
int nexus_setup_step(nexus_setup_flow *flow, nexus_setup_event event,
                     nexus_setup_action *action);
#endif
