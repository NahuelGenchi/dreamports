/*
 * Dynamic shared-library loader for Dreamports game modules.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_LOADER_H
#define DREAMPORTS_LAUNCHER_LOADER_H

#include <stddef.h>
#include <stdint.h>
#include "module.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Handle to a validated, loaded Dreamports game module. */
typedef struct dp_loaded_module {
  void *handle;
  const dp_module_api *api;
  dp_module_assets_fn assets_fn;
  uint32_t module_abi_version;
} dp_loaded_module;

/**
 * Opens the game module at `path`, verifies DP_MODULE_SYMBOL and the
 * DP_MODULE_ABI_VERSION handshake, checks api->struct_size and callbacks, and
 * fills `out` on success (returning 1).
 *
 * On failure, closes the shared library immediately, leaves `out` zeroed,
 * writes a human-readable message to `error_buf` (if provided), and returns 0.
 */
int dp_loader_open(const char *path, dp_loaded_module *out, char *error_buf, size_t error_size);

/** Calls api->shutdown() (if present), closes the shared library, and zeroes `mod`. */
void dp_loader_close(dp_loaded_module *mod);

#ifdef __cplusplus
}
#endif

#endif
