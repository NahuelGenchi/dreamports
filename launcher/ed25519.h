/*
 * Portable pure-C11 FIPS 180-4 SHA-512 and RFC 8032 Ed25519 verification.
 * Zero external crypto libraries, zero SDL3 headers.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_ED25519_H
#define DREAMPORTS_LAUNCHER_ED25519_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct dp_sha512_ctx {
  uint64_t state[8];
  uint64_t total_lo;
  uint64_t total_hi;
  uint8_t buf[128];
  size_t used;
} dp_sha512_ctx;

/** Initializes a streaming SHA-512 context cleanly. */
void dp_sha512_init(dp_sha512_ctx *ctx);

/** Feeds `len` bytes from `data` into the streaming SHA-512 context. */
void dp_sha512_update(dp_sha512_ctx *ctx, const void *data, size_t len);

/** Finalizes SHA-512 into `out[64]` and scrubs intermediate state. */
void dp_sha512_final(dp_sha512_ctx *ctx, uint8_t out[64]);

/** Computes single-shot SHA-512 of `data[0..len-1]` into `out[64]`. */
void dp_sha512(const void *data, size_t len, uint8_t out[64]);

/**
 * Verifies an RFC 8032 Ed25519 signature `sig[64]` over `msg[0..msg_len-1]`
 * against `pubkey[32]`. Strictly rejects non-canonical S >= L, non-canonical
 * y >= p, invalid curve points (including x == 0 with negative sign), and
 * small-order torsion public keys (`8 * A == identity`). Returns 1 if valid.
 */
int dp_ed25519_verify(
  const uint8_t sig[64],
  const void *msg,
  size_t msg_len,
  const uint8_t pubkey[32]
);

/** Parses `out_len * 2` hex characters from `hex` into `out`. Returns 1 on success. */
int dp_ed25519_hex_to_bytes(const char *hex, uint8_t *out, size_t out_len);

/** Encodes `in[0..in_len-1]` as lowercase hex into `out` (`>= in_len * 2 + 1`). */
void dp_ed25519_bytes_to_hex(const uint8_t *in, size_t in_len, char *out);

#ifdef __cplusplus
}
#endif

#endif
