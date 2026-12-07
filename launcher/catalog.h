/*
 * Game catalog discovery and entry.md frontmatter parser for the Dreamports
 * native launcher. Exposes ONLY extras declared by each C game module ABI.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_CATALOG_H
#define DREAMPORTS_LAUNCHER_CATALOG_H

#include <stddef.h>
#include <stdint.h>
#include "achievements.h"
#include "copies.h"
#include "media.h"
#include "profile.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DP_CATALOG_MAX_EXTRAS 64u
#define DP_ENTRY_MAX_EXTRAS 32u
#define DP_CATALOG_PATH_MAX 4096u

typedef struct dp_entry_extra {
  char name[128];
  char text[512];
  char needs[128];
  char icon[32]; /* the site's pixel icon for it (src/lib/icons.ts) */
} dp_entry_extra;

/* the ways a game plays, as its entry's `controls` lists them */
#define DP_CONTROLS_KEYBOARD 1u
#define DP_CONTROLS_CONTROLLER 2u
#define DP_CONTROLS_TOUCH 4u

typedef struct dp_entry_meta {
  int has_frontmatter;
  char title[256];
  char platform[128];
  char year[32];
  char developer[256];
  char publisher[256];
  char summary[512];
  char needs[256];
  char own_copy_confirm[256];
  uint32_t controls; /* DP_CONTROLS_* */
  uint32_t glow_rgba;
  int has_glow;
  int is_early;
  dp_entry_extra extras[DP_ENTRY_MAX_EXTRAS];
  uint32_t extra_count;
} dp_entry_meta;

typedef struct dp_catalog_extra {
  char id[128];
  char name[128];
  char description[512];
  char needs_copy[128];
  char needs_copy_label[256];
  char needs[128]; /* what its entry says it needs, as the site's game page shows it */
  char icon[32];   /* its entry's pixel icon */
  int default_on;
  int enabled;
  int available;
} dp_catalog_extra;

typedef struct dp_catalog_achievement {
  char id[DP_ACHIEVEMENT_ID_MAX + 1u];
  char title[128];
  char description[256];
  int beaten;
  int earned;
  int64_t timestamp_ms;
} dp_catalog_achievement;

typedef struct dp_catalog_game {
  char game_id[128];
  char title[256];
  char console_id[24];
  char platform[128];
  char year[32];
  char developer[256];
  char publisher[256];
  char summary[512];
  char needs[256];
  char own_copy_confirm[256];
  uint32_t controls; /* DP_CONTROLS_* */
  uint32_t glow_rgba;
  int has_glow;
  int has_entry;
  int is_early;
  char module_path[DP_CATALOG_PATH_MAX];
  char entry_path[DP_CATALOG_PATH_MAX];
  dp_media_clip preview;
  int screen_width;
  int screen_height;
  uint32_t copy_count;
  int copies_ready;
  char missing_copies[256];
  char disabled_extras[256];
  dp_catalog_extra extras[DP_CATALOG_MAX_EXTRAS];
  uint32_t extra_count;
  dp_achievement_desc *module_achievements;
  dp_catalog_achievement *achievements;
  uint32_t achievement_count;
  uint32_t achievements_earned;
  dp_game_status achievement_status;
} dp_catalog_game;

typedef struct dp_catalog {
  dp_catalog_game *games;
  uint32_t count;
  uint32_t capacity;
  char **warnings;
  uint32_t warning_count;
  uint32_t warning_capacity;
  char media_dir[DP_CATALOG_PATH_MAX];
} dp_catalog;

/** Parses YAML frontmatter metadata from an `entry.md` buffer cleanly into `out`. Returns 1 when frontmatter parsed. */
int dp_entry_parse_text(const char *text, size_t len, dp_entry_meta *out);

/** Loads and parses YAML frontmatter from `path` cleanly. Returns 1 on valid frontmatter, 0 otherwise. */
int dp_entry_load_file(const char *path, dp_entry_meta *out);

/**
 * Resolves the best matching `entry.md` or `<game_id>.entry.md` path cleanly,
 * blocking `..` or path-separator traversal in `game_id`. Returns 1 if found.
 */
int dp_catalog_find_entry(
  const char *game_id,
  const char *module_path,
  const char *entries_dir,
  char *out_path,
  size_t out_size
);

/** Initializes an empty catalog handle. */
void dp_catalog_init(dp_catalog *cat);

/** Frees all game entries and warnings owned by `cat`. */
void dp_catalog_free(dp_catalog *cat);

/** Sets optional capture media directory used by subsequent scans on `cat`. */
void dp_catalog_set_media_dir(dp_catalog *cat, const char *media_dir);

/**
 * Scans `module_dirs[0..dir_count-1]` for game modules, checks DP_MODULE_ABI_VERSION,
 * skips broken/incompatible modules cleanly with warnings, merges optional `entry.md`
 * metadata, filters extras strictly to module-declared C extras, applies remembered
 * copies and profile extra toggles, and sorts deterministically by title.
 */
int dp_catalog_scan_dirs(
  dp_catalog *cat,
  const char *const *module_dirs,
  int dir_count,
  const char *entries_dir,
  const dp_profile *profile,
  const char *copies_store_path
);

/** Convenience wrapper scanning a single module directory into `cat`. */
int dp_catalog_scan(
  dp_catalog *cat,
  const char *modules_dir,
  const char *entries_dir,
  const dp_profile *profile,
  const char *copies_store_path
);

/** Updates `game`'s copy readiness, locked extras, and extra states from `copies`. */
void dp_catalog_sync_game_from_copies(
  dp_catalog_game *game,
  const dp_copies_state *copies,
  const dp_profile *profile
);

/** Synchronizes earned trophy counts and Beaten/Mastered badges from `store` across `cat`. */
void dp_catalog_sync_achievements(dp_catalog *cat, const dp_achievements_store *store);

/**
 * Toggles extra `extra_index` on `game`, refusing locked extras (explaining the missing
 * optional copy) and persisting the updated preference into `profile->settings` when provided.
 */
int dp_catalog_toggle_extra(
  dp_catalog_game *game,
  uint32_t extra_index,
  dp_profile *profile,
  char *err,
  size_t err_size
);

#ifdef __cplusplus
}
#endif

#endif
