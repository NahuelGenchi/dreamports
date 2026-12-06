/*
 * Account-free, forge-independent signed module downloader for Dreamports.
 * Verifies manifest and module Ed25519 signatures BEFORE installing into
 * <profile>/modules/. Pure C11, MIT licensed, zero SDL3 headers.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_DOWNLOADS_H
#define DREAMPORTS_LAUNCHER_DOWNLOADS_H

#include <stddef.h>
#include <stdint.h>
#include "verify.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DP_DOWNLOADS_MAX 128u

typedef enum dp_dl_state {
  DP_DL_STATE_AVAILABLE = 0,
  DP_DL_STATE_INSTALLED = 1,
  DP_DL_STATE_UPDATE = 2
} dp_dl_state;

typedef struct dp_download_item {
  char game_id[80];
  char title[256];
  char platform[128];
  char year[32];
  char developer[256];
  char summary[512];
  char glow[32];
  char target[32];
  uint32_t abi_version;
  char filename[128];
  char url[512];
  char sig_url[512];
  uint64_t size_bytes;
  char sha256[65];
  dp_dl_state state;
} dp_download_item;

typedef struct dp_download_list {
  dp_download_item items[DP_DOWNLOADS_MAX];
  uint32_t count;
  char source_url[256];
} dp_download_list;

/** Validates `game_id` (`^[a-z0-9][a-z0-9-]{0,63}$`). */
int dp_downloads_valid_game_id(const char *s);

/** Validates `filename` (`^[a-z0-9][a-z0-9-]{0,63}\.(so|dylib|dll)$`, zero traversal). */
int dp_downloads_valid_filename(const char *s);

/**
 * Fetches `modules-manifest.json` + `.sig` without any account/cookies/tokens,
 * verifies the Ed25519 signature BEFORE parsing JSON, validates every entry,
 * and populates `out` with games matching `policy->target_triple` and `DP_MODULE_ABI_VERSION`.
 * Falls back across Dreamports mirrors when `releases_url_opt` is NULL or default.
 */
int dp_downloads_fetch_manifest(
  const char *releases_url_opt,
  const dp_verify_policy *policy,
  dp_download_list *out,
  char *err,
  size_t err_size
);

/**
 * Compares downloaded manifest entries against `<modules_dir>/<filename>` SHA-256
 * to classify each item as `AVAILABLE`, `INSTALLED`, or `UPDATE`.
 */
void dp_downloads_compare_installed(dp_download_list *list, const char *modules_dir);

/**
 * Downloads `<item->url>` + `<item->sig_url>` into `<modules_dir>/.staging/`,
 * verifies exact byte length, SHA-256, and Ed25519 signature against `policy->pubkey`,
 * cleans `.staging/` on any mismatch, and atomically moves `.sig`, optional `.entry.md`,
 * and module binary into `<modules_dir>/`. Returns 1 on success.
 */
int dp_downloads_install_game(
  const dp_download_item *item,
  const char *modules_dir,
  const dp_verify_policy *policy,
  char *err,
  size_t err_size
);

#ifdef __cplusplus
}
#endif

#endif
