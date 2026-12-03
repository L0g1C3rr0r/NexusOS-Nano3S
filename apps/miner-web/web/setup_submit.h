// SPDX-License-Identifier: MIT
#ifndef NEXUS_SETUP_SUBMIT_H
#define NEXUS_SETUP_SUBMIT_H
#include "setup_form.h"
/* context is an optional socket path, NULL selects /run/nexus-setup/control.sock.
 * Root-owned peer required. See setup_portal_submit_fn return contract. */
int setup_submit_ipc(const setup_form *form, void *context);
#endif
