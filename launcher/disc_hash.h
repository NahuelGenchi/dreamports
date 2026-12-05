/*
 * Streaming SHA-1 and disc-image hashing (.cue, CSO/ZSO, CHD v3-v5, ISO, BIN,
 * GCM, and raw cartridges) matching Dreamports' browser and CLI verification.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_DISC_HASH_H
#define DREAMPORTS_LAUNCHER_DISC_HASH_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Streaming FIPS 180-4 SHA-1 context. */
typedef struct dp_sha1_ctx {
  uint32_t state[5];
  uint64_t count;
  uint8_t buffer[64];
} dp_sha1_ctx;

/** Initializes a streaming SHA-1 context. */
void dp_sha1_init(dp_sha1_ctx *ctx);

/** Feeds `len` bytes into `ctx`. */
void dp_sha1_update(dp_sha1_ctx *ctx, const uint8_t *data, size_t len);

/** Finalizes `ctx` into `out_hex` as 40 lowercase hex digits plus NUL. */
void dp_sha1_final_hex(dp_sha1_ctx *ctx, char out_hex[41]);

/** Output metadata produced by dp_hash_file_image(). */
typedef struct dp_hash_result {
  char sha1[41];
  uint64_t size_bytes;
  int is_disc;
  char format[16];
  char detail[128];
} dp_hash_result;

/**
 * Computes the SHA-1 and byte size of `path`. When `is_disc` is non-zero,
 * inspects .cue, CSO/ZSO, and CHD formats so compressed or multi-file discs
 * hash the exact uncompressed image stream used by Dreamports on the web.
 *
 * Returns 1 on success, 0 on failure (writing a reason to `error_buf`).
 */
int dp_hash_file_image(
  const char *path,
  int is_disc,
  uint64_t max_bytes,
  dp_hash_result *out,
  char *error_buf,
  size_t error_size
);

/**
 * Inspects `cue_path` to see if it is a .cue sheet and extracts the resolved
 * track file paths (kept strictly within the .cue's own directory).
 *
 * Returns 1 if `cue_path` is a readable valid .cue (with `*out_count` set),
 * or 0 if it is not a .cue or fails validation.
 */
int dp_cue_list_tracks(
  const char *cue_path,
  char paths_out[][4096],
  int max_tracks,
  int *out_count,
  char *error_buf,
  size_t error_size
);

#ifdef __cplusplus
}
#endif

#endif
