/* SPDX-License-Identifier: MIT */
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

#ifndef MM_BLE_H
#define MM_BLE_H

#ifdef SUPPORT_BLE

void net_provision_start(char *name);
#ifdef SUPPORT_LCD
int mm_firstboot_start(const char *name);
/* Physical setup button. Returns 1 for setup armed on the next startup,
 * 0 when cancelled or already in first-run setup, and -1 on error. */
int mm_wifi_setup_button(void);
#endif

#endif /* SUPPORT_BLE */

#endif /* MM_BLE_H */
