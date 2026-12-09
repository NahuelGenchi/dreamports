/*
 * Dreamports Ed25519 module and release-manifest signature verification.
 * Pure C11, MIT licensed, zero SDL3 headers.
 *
 * SPDX-License-Identifier: MIT
 */

#if defined(__APPLE__)
#define _DARWIN_C_SOURCE 1
#elif !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#endif

#include "verify.h"
#include "ed25519.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static dp_verify_policy g_policy;
static int g_policy_inited = 0;

static void set_err(char *buf, size_t sz, const char *msg) {
  if (!buf || sz == 0u) return;
  snprintf(buf, sz, "%s", msg ? msg : "Verification failed.");
}

const char *dp_verify_target_triple(void) {
#if defined(_WIN32)
#  if defined(__aarch64__) || defined(_M_ARM64)
  return "windows-arm64";
#  else
  return "windows-x64";
#  endif
#elif defined(__APPLE__)
#  if defined(__aarch64__) || defined(__arm64__)
  return "macos-arm64";
#  else
  return "macos-x64";
#  endif
#elif defined(__ANDROID__)
#  if defined(__aarch64__) || defined(__arm64__)
  return "android-arm64";
#  else
  return "android-x64";
#  endif
#elif defined(__linux__)
#  if defined(__aarch64__) || defined(__arm64__)
  return "linux-arm64";
#  else
  return "linux-x64";
#  endif
#else
  return "unknown";
#endif
}

void dp_verify_policy_default(dp_verify_policy *out) {
  if (!out) return;
  memset(out, 0, sizeof *out);
  out->allow_unsigned = 0;
  memcpy(out->pubkey, DP_RELEASE_PUBKEY, sizeof out->pubkey);
  out->target_triple = dp_verify_target_triple();
}

int dp_verify_policy_set_hex_pubkey(dp_verify_policy *policy, const char *hex, char *err, size_t err_size) {
  if (!policy || !hex) {
    set_err(err, err_size, "Expected 64-character hex Ed25519 public key.");
    return 0;
  }
  uint8_t pk[32];
  if (!dp_ed25519_hex_to_bytes(hex, pk, sizeof pk)) {
    set_err(err, err_size, "Invalid public key (expected 64 hexadecimal characters).");
    return 0;
  }
  memcpy(policy->pubkey, pk, sizeof policy->pubkey);
  return 1;
}

void dp_verify_set_global_policy(const dp_verify_policy *policy) {
  if (!policy) {
    dp_verify_policy_default(&g_policy);
  } else {
    g_policy = *policy;
    if (!g_policy.target_triple || !g_policy.target_triple[0]) {
      g_policy.target_triple = dp_verify_target_triple();
    }
  }
  g_policy_inited = 1;
}

const dp_verify_policy *dp_verify_global_policy(void) {
  if (!g_policy_inited) dp_verify_set_global_policy(NULL);
  return &g_policy;
}

int dp_verify_parse_sig_bytes(const void *data, size_t len, uint8_t out_sig[64]) {
  if (!data || !out_sig || len == 0u || len > DP_VERIFY_MAX_SIG_FILE_BYTES) return 0;
  if (len == 64u) {
    memcpy(out_sig, data, 64u);
    return 1;
  }
  const uint8_t *src = (const uint8_t *)data;
  size_t s = 0u, e = len;
  while (s < e && (src[s] == ' ' || src[s] == '\t' || src[s] == '\r' || src[s] == '\n')) s++;
  while (e > s && (src[e - 1u] == ' ' || src[e - 1u] == '\t' || src[e - 1u] == '\r' || src[e - 1u] == '\n')) e--;
  if (e - s != 128u) return 0;

  char hex[129];
  memcpy(hex, src + s, 128u);
  hex[128] = '\0';
  return dp_ed25519_hex_to_bytes(hex, out_sig, 64u);
}

static const char *path_basename(const char *path) {
  if (!path) return "";
  const char *s1 = strrchr(path, '/');
  const char *s2 = strrchr(path, '\\');
  const char *sep = (!s1 || (s2 && s2 > s1)) ? s2 : s1;
  return sep ? (sep + 1) : path;
}

static int read_small_file(const char *path, uint8_t *buf, size_t cap, size_t *out_len) {
  if (!path || !buf || !out_len || cap == 0u) return 0;
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  size_t got = fread(buf, 1u, cap, f);
  int bad = ferror(f);
  int extra = (!bad && got == cap) ? fgetc(f) : EOF;
  fclose(f);
  if (bad || got == 0u || extra != EOF) return 0;
  *out_len = got;
  return 1;
}

static int hash_regular_file_sha512(const char *path, uint8_t out[64], char *err, size_t err_size) {
  FILE *f = fopen(path, "rb");
  if (!f) {
    set_err(err, err_size, "Could not open module file for signature check.");
    return 0;
  }
#ifdef _WIN32
  struct _stat st;
  int st_ok = _fstat(_fileno(f), &st) == 0;
  int is_reg = st_ok && ((st.st_mode & _S_IFREG) != 0);
#else
  struct stat st;
  int st_ok = fstat(fileno(f), &st) == 0;
  int is_reg = st_ok && S_ISREG(st.st_mode);
#endif
  if (!is_reg) {
    fclose(f);
    set_err(err, err_size, "Module path is not a regular file.");
    return 0;
  }

  uint8_t chunk[4096];
  dp_sha512_ctx ctx;
  dp_sha512_init(&ctx);
  uint64_t total = 0u;
  for (;;) {
    size_t n = fread(chunk, 1u, sizeof chunk, f);
    if (n > 0u) {
      total += (uint64_t)n;
      if (total > DP_VERIFY_MAX_MODULE_BYTES) {
        fclose(f);
        set_err(err, err_size, "Module file exceeds maximum signed size limit.");
        return 0;
      }
      dp_sha512_update(&ctx, chunk, n);
    }
    if (n < sizeof chunk) {
      if (ferror(f)) {
        fclose(f);
        set_err(err, err_size, "Failed reading module file for signature verification.");
        return 0;
      }
      break;
    }
  }
  fclose(f);
  if (total == 0u) {
    set_err(err, err_size, "Module file is empty.");
    return 0;
  }
  dp_sha512_final(&ctx, out);
  return 1;
}

static int verify_signed_binary_file(
  const char *kind,
  const char *dom,
  size_t dom_size,
  const char *file_path,
  const char *sig_path_opt,
  const char *version_opt,
  const char *expected_filename_opt,
  const dp_verify_policy *policy,
  char *err,
  size_t err_size
) {
  dp_verify_policy eff;
  if (policy) {
    eff = *policy;
    if (!eff.target_triple || !eff.target_triple[0]) eff.target_triple = dp_verify_target_triple();
  } else {
    dp_verify_policy_default(&eff);
  }
  if (!file_path || !file_path[0]) {
    if (err && err_size > 0u) snprintf(err, err_size, "%s path is required.", kind);
    return 0;
  }

  size_t vlen = 0u;
  if (version_opt) {
    vlen = strlen(version_opt);
    if (vlen == 0u || vlen > 31u) {
      set_err(err, err_size, "Invalid launcher version string.");
      return 0;
    }
  }

  const char *base = (expected_filename_opt && expected_filename_opt[0])
    ? expected_filename_opt
    : path_basename(file_path);
  if (!base[0] || strlen(base) > 255u) {
    if (err && err_size > 0u) snprintf(err, err_size, "Invalid %s filename.", kind);
    return 0;
  }

  char derived_sig[4096];
  const char *sig_path = sig_path_opt;
  if (!sig_path || !sig_path[0]) {
    if (snprintf(derived_sig, sizeof derived_sig, "%s.sig", file_path) >= (int)sizeof derived_sig) {
      set_err(err, err_size, "Signature path too long.");
      return 0;
    }
    sig_path = derived_sig;
  }

  uint8_t raw_sig[DP_VERIFY_MAX_SIG_FILE_BYTES];
  size_t raw_sig_len = 0u;
  if (!read_small_file(sig_path, raw_sig, sizeof raw_sig, &raw_sig_len)) {
    if (err && err_size > 0u) {
      snprintf(err, err_size,
               version_opt ? "Refused unsigned %s %s (missing signature %s)"
                           : "Refused unsigned %s %s (missing signature %s; run with --allow-unsigned only for local builds)",
               kind, base, sig_path);
    }
    return 0;
  }

  uint8_t sig[64];
  if (!dp_verify_parse_sig_bytes(raw_sig, raw_sig_len, sig)) {
    if (err && err_size > 0u) {
      snprintf(err, err_size, "Invalid Ed25519 signature file format for %s", base);
    }
    return 0;
  }

  uint8_t digest[64];
  if (!hash_regular_file_sha512(file_path, digest, err, err_size)) return 0;

  size_t tlen = strlen(eff.target_triple);
  size_t blen = strlen(base);
  size_t msg_len = dom_size + tlen + 1u + (version_opt ? (vlen + 1u) : 0u) + blen + 1u + 64u;
  uint8_t *msg = (uint8_t *)malloc(msg_len);
  if (!msg) {
    set_err(err, err_size, "Out of memory verifying signature.");
    return 0;
  }

  size_t pos = 0u;
  memcpy(msg + pos, dom, dom_size);
  pos += dom_size;
  memcpy(msg + pos, eff.target_triple, tlen + 1u);
  pos += tlen + 1u;
  if (version_opt) {
    memcpy(msg + pos, version_opt, vlen + 1u);
    pos += vlen + 1u;
  }
  memcpy(msg + pos, base, blen + 1u);
  pos += blen + 1u;
  memcpy(msg + pos, digest, 64u);

  int ok = dp_ed25519_verify(sig, msg, msg_len, eff.pubkey);
  free(msg);
  if (!ok) {
    if (err && err_size > 0u) {
      snprintf(err, err_size,
               version_opt
                 ? "Refused %s %s: Ed25519 signature check failed (tampered file, wrong target, wrong version, or untrusted key)"
                 : "Refused %s %s: Ed25519 signature check failed (tampered file, wrong target, or untrusted key)",
               kind, base);
    }
    return 0;
  }
  return 1;
}

int dp_verify_module_file(
  const char *module_path,
  const char *sig_path_opt,
  const dp_verify_policy *policy,
  char *err,
  size_t err_size
) {
  static const char DOM[] = "dreamports-module-v1"; /* includes NUL (21 bytes) */
  return verify_signed_binary_file(
    "module", DOM, sizeof DOM, module_path, sig_path_opt, NULL, NULL, policy, err, err_size
  );
}

int dp_verify_launcher_file(
  const char *bin_path,
  const char *sig_path_opt,
  const char *version,
  const char *expected_filename,
  const dp_verify_policy *policy,
  char *err,
  size_t err_size
) {
  static const char DOM[] = "dreamports-launcher-v1"; /* includes NUL (23 bytes) */
  return verify_signed_binary_file(
    "launcher", DOM, sizeof DOM, bin_path, sig_path_opt, version, expected_filename, policy, err, err_size
  );
}

int dp_verify_manifest_bytes(
  const void *manifest,
  size_t manifest_len,
  const void *sig_bytes,
  size_t sig_len,
  const dp_verify_policy *policy,
  char *err,
  size_t err_size
) {
  dp_verify_policy eff;
  if (policy) eff = *policy;
  else dp_verify_policy_default(&eff);

  if (!manifest || manifest_len == 0u) {
    set_err(err, err_size, "Release manifest is empty.");
    return 0;
  }
  uint8_t sig[64];
  if (!dp_verify_parse_sig_bytes(sig_bytes, sig_len, sig)) {
    set_err(err, err_size, "Release manifest signature is missing or invalid.");
    return 0;
  }

  static const char DOM[] = "dreamports-manifest-v1"; /* includes NUL (23 bytes) */
  uint8_t msg[sizeof(DOM) + 64u];
  memcpy(msg, DOM, sizeof(DOM));
  dp_sha512(manifest, manifest_len, msg + sizeof(DOM));

  if (!dp_ed25519_verify(sig, msg, sizeof msg, eff.pubkey)) {
    set_err(err, err_size, "Refused release manifest: Ed25519 signature does not hold.");
    return 0;
  }
  return 1;
}
