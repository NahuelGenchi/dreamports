/*
 * Append-only per-device achievements store (<profile>/achievements.jsonl) and
 * completion-status helpers. Pure C11 with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_ACHIEVEMENTS_H
#define DREAMPORTS_LAUNCHER_ACHIEVEMENTS_H

#include <stddef.h>
#include <stdint.h>
#include "module.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DP_ACHIEVEMENT_ID_MAX 64u
#define DP_ACHIEVEMENTS_MAX_PER_GAME 500u
#define DP_ACHIEVEMENTS_PATH_MAX 4096u

typedef enum dp_game_status {
  DP_GAME_STATUS_NONE = 0,
  DP_GAME_STATUS_BEATEN = 1,
  DP_GAME_STATUS_MASTERED = 2
} dp_game_status;

typedef struct dp_achievement_unlock {
  char game_id[128];
  char id[DP_ACHIEVEMENT_ID_MAX + 1u];
  int64_t timestamp_ms;
} dp_achievement_unlock;

typedef struct dp_achievements_store {
  char path[DP_ACHIEVEMENTS_PATH_MAX];
  dp_achievement_unlock *items;
  uint32_t count;
  uint32_t capacity;
} dp_achievements_store;

/** Validates achievement and game id syntax (`^[a-z0-9][a-z0-9-]{0,63}$`). */
int dp_achievement_id_valid(const char *id);

/** Returns current UTC wall-clock time in milliseconds since 1970-01-01T00:00:00Z. */
int64_t dp_achievements_now_ms(void);

/** Formats an epoch millisecond timestamp cleanly as UTC `YYYY-MM-DD`. */
void dp_achievements_format_date(int64_t timestamp_ms, char *out, size_t out_size);

/** Initializes an empty in-memory achievements store bound to `path` (or NULL). */
void dp_achievements_init(dp_achievements_store *store, const char *path);

/** Releases heap memory owned by `store`. */
void dp_achievements_free(dp_achievements_store *store);

/** Validates and parses one JSONL unlock record line (`{"game":...,"id":...,"timestamp":...}`). */
int dp_achievements_parse_line(
  const char *line,
  char *out_game,
  size_t game_sz,
  char *out_id,
  size_t id_sz,
  int64_t *out_ts
);

/**
 * Loads `<profile>/achievements.jsonl` cleanly: skips blank, truncated, or corrupt lines,
 * ignores invalid IDs, deduplicates `(game, id)` keeping the earliest positive timestamp,
 * and caps each game cleanly at DP_ACHIEVEMENTS_MAX_PER_GAME entries. Returns 1 on success.
 */
int dp_achievements_load(dp_achievements_store *store, const char *path, char *err, size_t err_size);

/**
 * Union-merges a validated unlock record `(game_id, ach_id, timestamp_ms)` into `store`
 * without requiring a loaded module list (used for portable profile imports). Appends to
 * `store->path` only when newly added or when `timestamp_ms` improves the earliest recorded
 * timestamp. Returns 1 if newly added, 2 if timestamp improved, 0 if ignored/unchanged,
 * or -1 on I/O error.
 */
int dp_achievements_merge_unlock(
  dp_achievements_store *store,
  const char *game_id,
  const char *ach_id,
  int64_t timestamp_ms,
  char *err,
  size_t err_size
);

/**
 * Checks whether `id` exists in the game's static declared achievement list.
 * Returns pointer to matching descriptor or NULL.
 */
const dp_achievement_desc *dp_achievements_find_declared(
  const dp_achievement_desc *list,
  uint32_t count,
  const char *id
);

/**
 * Queries whether `(game_id, ach_id)` is earned. Returns 1 and writes `*out_ts_ms`
 * (when non-NULL) if earned, or 0 otherwise.
 */
int dp_achievements_earned_at(
  const dp_achievements_store *store,
  const char *game_id,
  const char *ach_id,
  int64_t *out_ts_ms
);

/** Counts how many declared achievements for `game_id` are earned in `store`. */
uint32_t dp_achievements_count_earned(
  const dp_achievements_store *store,
  const char *game_id,
  const dp_achievement_desc *list,
  uint32_t count
);

/** Computes `DP_GAME_STATUS_MASTERED`, `DP_GAME_STATUS_BEATEN`, or `DP_GAME_STATUS_NONE`. */
dp_game_status dp_achievements_game_status(
  const dp_achievements_store *store,
  const char *game_id,
  const dp_achievement_desc *list,
  uint32_t count
);

/**
 * Records an unlock for `(game_id, ach_id)` when `ach_id` is in `list[0..list_count-1]`
 * and not yet earned, appending one JSON line to `store->path` (never rewriting earlier
 * lines) and committing to disk.
 *
 * Returns:
 *   1 if newly unlocked (and appended to disk when store->path is set),
 *   0 if ignored (invalid ID, unknown ID, already earned, or per-game limit reached),
 *  -1 on I/O error writing to disk (message written to `err`).
 */
int dp_achievements_record(
  dp_achievements_store *store,
  const char *game_id,
  const char *ach_id,
  int64_t timestamp_ms,
  const dp_achievement_desc *list,
  uint32_t list_count,
  char *err,
  size_t err_size
);

#ifdef __cplusplus
}
#endif

#endif
