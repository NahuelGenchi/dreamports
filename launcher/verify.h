/*
 * Dreamports Ed25519 module and release-manifest signature verification.
 * Pure C11, MIT licensed, zero SDL3 headers.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_VERIFY_H
#define DREAMPORTS_LAUNCHER_VERIFY_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef DP_LAUNCHER_VERSION
#define DP_LAUNCHER_VERSION "0.1.0"
#endif

#define DP_VERIFY_MAX_MODULE_BYTES (64u * 1024u * 1024u)
#define DP_VERIFY_MAX_LAUNCHER_BYTES DP_VERIFY_MAX_MODULE_BYTES
#define DP_VERIFY_MAX_SIG_FILE_BYTES 512u

/* Trusted built-in Ed25519 public key for official Dreamports releases. */
static const uint8_t DP_RELEASE_PUBKEY[32] = {
  0x29u, 0xd1u, 0xbbu, 0xf1u, 0xe1u, 0xdau, 0x54u, 0x5eu,
  0x46u, 0x71u, 0x5au, 0x2au, 0x9du, 0x16u, 0x85u, 0x70u,
  0x69u, 0x8fu, 0x13u, 0x0cu, 0x55u, 0x66u, 0x49u, 0x2fu,
  0xa6u, 0x90u, 0x53u, 0xdfu, 0x77u, 0xd1u, 0xabu, 0x0fu
};

typedef struct dp_verify_policy {
  int allow_unsigned;
  uint8_t pubkey[32];
  const char *target_triple;
} dp_verify_policy;

/** Returns the current build target triple (e.g. "linux-x64", "windows-x64", "macos-arm64"). */
const char *dp_verify_target_triple(void);

/** Initializes `out` with strict verification (`allow_unsigned = 0`, `DP_RELEASE_PUBKEY`, host target). */
void dp_verify_policy_default(dp_verify_policy *out);

/** Replaces `policy->pubkey` from a 64-character hex string. Returns 1 on valid hex. */
int dp_verify_policy_set_hex_pubkey(dp_verify_policy *policy, const char *hex, char *err, size_t err_size);

/** Updates the process-wide default verification policy used by `dp_loader_open`. */
void dp_verify_set_global_policy(const dp_verify_policy *policy);

/** Returns a pointer to the current process-wide default verification policy. */
const dp_verify_policy *dp_verify_global_policy(void);

/** Parses 64 raw signature bytes or 128 hex chars (with optional whitespace) into `out_sig[64]`. */
int dp_verify_parse_sig_bytes(const void *data, size_t len, uint8_t out_sig[64]);

/**
 * Verifies a module file BEFORE loading (`dlopen`/`LoadLibrary`).
 * Uses `sig_path_opt` if non-NULL, or `<module_path>.sig` otherwise.
 * Computes `"dreamports-module-v1\0" || target || "\0" || basename || "\0" || sha512(module)`
 * and checks Ed25519 against `policy->pubkey`. Returns 1 when valid.
 */
int dp_verify_module_file(
  const char *module_path,
  const char *sig_path_opt,
  const dp_verify_policy *policy,
  char *err,
  size_t err_size
);

/**
 * Verifies a signed launcher binary BEFORE replacing the running executable.
 * Uses `sig_path_opt` if non-NULL, or `<bin_path>.sig` otherwise.
 * Computes `"dreamports-launcher-v1\0" || target || "\0" || version || "\0" || filename || "\0" || sha512(bin)`
 * and checks Ed25519 against `policy->pubkey`. Returns 1 when valid.
 */
int dp_verify_launcher_file(
  const char *bin_path,
  const char *sig_path_opt,
  const char *version,
  const char *expected_filename,
  const dp_verify_policy *policy,
  char *err,
  size_t err_size
);

/**
 * Verifies raw `modules-manifest.json` bytes against `sig_bytes` BEFORE parsing JSON.
 * Checks Ed25519 over `"dreamports-manifest-v1\0" || sha512(manifest)` against `policy->pubkey`.
 * Returns 1 when valid.
 */
int dp_verify_manifest_bytes(
  const void *manifest,
  size_t manifest_len,
  const void *sig_bytes,
  size_t sig_len,
  const dp_verify_policy *policy,
  char *err,
  size_t err_size
);

#ifdef __cplusplus
}
#endif

#endif
