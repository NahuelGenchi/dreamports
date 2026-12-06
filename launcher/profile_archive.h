/*
 * Portable single-file profile export and security-hardened import (.dpprofile)
 * for the Dreamports native launcher. Pure C11 with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_PROFILE_ARCHIVE_H
#define DREAMPORTS_LAUNCHER_PROFILE_ARCHIVE_H

#include <stddef.h>
#include <stdint.h>
#include "profile.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DP_PROFILE_ARCHIVE_MAGIC "DPPROF01"
#define DP_PROFILE_ARCHIVE_VERSION 1u
#define DP_PROFILE_ARCHIVE_MAX_BYTES (64u * 1024u * 1024u)
#define DP_PROFILE_ARCHIVE_MAX_ENTRY_BYTES (16u * 1024u * 1024u)
#define DP_PROFILE_ARCHIVE_MAX_ENTRIES 512u

typedef struct dp_profile_archive_summary {
  uint32_t save_count;
  uint32_t achievement_count;
  uint32_t achievement_added;
  uint32_t backup_count;
  int has_settings;
  int has_controls;
  int has_achievements;
  uint64_t archive_bytes;
} dp_profile_archive_summary;

/**
 * Checks whether an archive entry relative path strictly matches the portable
 * profile allowlist (`settings.tsv`, `controls.tsv`, `achievements.jsonl`, or
 * `saves/<game_id>.sav` with `<game_id>` matching `^[a-z0-9][a-z0-9-]{0,63}$`).
 */
int dp_profile_archive_path_valid(const char *path);

/**
 * Counts portable saves (`saves/<game_id>.sav`, regular non-symlink files) and
 * earned achievements (`achievements.jsonl`) currently present in `profile`.
 */
void dp_profile_archive_stats(
  const dp_profile *profile,
  uint32_t *out_saves,
  uint32_t *out_achievements
);

/**
 * Exports portable player data from `profile` into a deterministic `.dpprofile`
 * container at `out_path` written atomically (mode 0600 on POSIX).
 *
 * Strictly excludes `copies.tsv`, `*.bak`, `*.tmp`, symlinks, and unknown files.
 * Returns 1 on success, 0 on failure (writing a plain message to `err`).
 */
int dp_profile_export(
  const dp_profile *profile,
  const char *out_path,
  dp_profile_archive_summary *out_summary,
  char *err,
  size_t err_size
);

/**
 * Validates `archive_path` completely in memory before touching `profile->dir`
 * (magic, version, bounds, SHA-1 digest, allowlisted paths, no symlinks, and
 * valid TSV/JSONL payloads), then non-destructively merges saves (creating
 * `.sav.bak` when a different local save exists), union-merges achievements
 * keeping earliest timestamps, and updates settings and controls atomically
 * while leaving `<profile>/copies.tsv` untouched.
 *
 * Returns 1 on success, 0 on failure (leaving `profile` unchanged on validation failure).
 */
int dp_profile_import(
  const dp_profile *profile,
  const char *archive_path,
  dp_profile_archive_summary *out_summary,
  char *err,
  size_t err_size
);

#ifdef __cplusplus
}
#endif

#endif
