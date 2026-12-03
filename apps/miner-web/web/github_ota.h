/* SPDX-License-Identifier: MIT */
#ifndef GITHUB_OTA_H
#define GITHUB_OTA_H
#include "upload.h"

/* A release tag and digest, never a caller-supplied URL. */
int github_ota_install(const char *query, const char *socket_path, web_upload_status *result,
        const char **error);
int github_ota_percent(void);
#endif
