/*
 * Append-only per-device achievements store (<profile>/achievements.jsonl) and
 * completion-status helpers. Pure C11 with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#if defined(__APPLE__)
#define _DARWIN_C_SOURCE 1
#elif !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#endif

#include "achievements.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

static void set_err(char *buf, size_t sz, const char *msg) {
  if (!buf || !sz) return;
  snprintf(buf, sz, "%s", msg ? msg : "");
}

int dp_achievement_id_valid(const char *id) {
  if (!id || !id[0]) return 0;
  size_t len = 0;
  for (; id[len]; len++) {
    if (len >= DP_ACHIEVEMENT_ID_MAX) return 0;
    char c = id[len];
    int lower = c >= 'a' && c <= 'z';
    int digit = c >= '0' && c <= '9';
    if (len == 0 ? !(lower || digit) : !(lower || digit || c == '-')) return 0;
  }
  return len > 0u;
}

int64_t dp_achievements_now_ms(void) {
#ifdef _WIN32
  FILETIME ft;
  GetSystemTimeAsFileTime(&ft);
  uint64_t t100 = ((uint64_t)ft.dwHighDateTime << 32) | (uint64_t)ft.dwLowDateTime;
  const uint64_t epoch_offset = 116444736000000000ULL;
  if (t100 <= epoch_offset) return 1;
  int64_t ms = (int64_t)((t100 - epoch_offset) / 10000ULL);
  return ms > 0 ? ms : 1;
#else
  struct timespec ts;
  if (clock_gettime(CLOCK_REALTIME, &ts) != 0) {
    time_t sec = time(NULL);
    return sec > 0 ? (int64_t)sec * 1000LL : 1;
  }
  int64_t ms = (int64_t)ts.tv_sec * 1000LL + (int64_t)(ts.tv_nsec / 1000000L);
  return ms > 0 ? ms : 1;
#endif
}

void dp_achievements_format_date(int64_t timestamp_ms, char *out, size_t out_size) {
  if (!out || out_size == 0u) return;
  if (timestamp_ms <= 0) {
    out[0] = '\0';
    return;
  }
  int64_t days = timestamp_ms / 86400000LL;
  int64_t rem = timestamp_ms % 86400000LL;
  if (rem < 0) days--;
  /* Civil-from-days algorithm in integer arithmetic for UTC YYYY-MM-DD. */
  int64_t z = days + 719468LL;
  int64_t era = (z >= 0 ? z : z - 146096LL) / 146097LL;
  uint64_t doe = (uint64_t)(z - era * 146097LL);
  uint64_t yoe = (doe - doe / 1460ULL + doe / 36524ULL - doe / 146096ULL) / 365ULL;
  int64_t y = (int64_t)yoe + era * 400LL;
  uint64_t doy = doe - (365ULL * yoe + yoe / 4ULL - yoe / 100ULL);
  uint64_t mp = (5ULL * doy + 2ULL) / 153ULL;
  uint64_t d = doy - (153ULL * mp + 2ULL) / 5ULL + 1ULL;
  uint64_t m = mp < 10ULL ? mp + 3ULL : mp - 9ULL;
  y += (m <= 2ULL) ? 1 : 0;
  snprintf(out, out_size, "%04lld-%02u-%02u", (long long)y, (unsigned)m, (unsigned)d);
}

void dp_achievements_init(dp_achievements_store *store, const char *path) {
  if (!store) return;
  memset(store, 0, sizeof *store);
  if (path && path[0]) snprintf(store->path, sizeof store->path, "%s", path);
}

void dp_achievements_free(dp_achievements_store *store) {
  if (!store) return;
  free(store->items);
  memset(store, 0, sizeof *store);
}

static uint32_t count_for_game(const dp_achievements_store *store, const char *game_id) {
  uint32_t n = 0u;
  for (uint32_t i = 0u; i < store->count; i++) {
    if (strcmp(store->items[i].game_id, game_id) == 0) n++;
  }
  return n;
}

static int find_unlock_index(const dp_achievements_store *store, const char *game_id, const char *ach_id) {
  for (uint32_t i = 0u; i < store->count; i++) {
    if (strcmp(store->items[i].game_id, game_id) == 0 && strcmp(store->items[i].id, ach_id) == 0) {
      return (int)i;
    }
  }
  return -1;
}

static int upsert_memory(dp_achievements_store *store, const char *game_id, const char *ach_id, int64_t ts) {
  if (!dp_achievement_id_valid(game_id) || !dp_achievement_id_valid(ach_id) || ts <= 0) return 0;
  int existing = find_unlock_index(store, game_id, ach_id);
  if (existing >= 0) {
    if (ts < store->items[existing].timestamp_ms) store->items[existing].timestamp_ms = ts;
    return 1;
  }
  if (count_for_game(store, game_id) >= DP_ACHIEVEMENTS_MAX_PER_GAME) return 0;
  if (store->count == store->capacity) {
    uint32_t next_cap = store->capacity ? store->capacity * 2u : 32u;
    dp_achievement_unlock *next = (dp_achievement_unlock *)realloc(store->items, (size_t)next_cap * sizeof *next);
    if (!next) return 0;
    store->items = next;
    store->capacity = next_cap;
  }
  dp_achievement_unlock *u = &store->items[store->count++];
  memset(u, 0, sizeof *u);
  snprintf(u->game_id, sizeof u->game_id, "%s", game_id);
  snprintf(u->id, sizeof u->id, "%s", ach_id);
  u->timestamp_ms = ts;
  return 1;
}

static const char *skip_ws(const char *p) {
  while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
  return p;
}

static int read_json_string(const char **io_p, char *out, size_t out_size) {
  const char *p = skip_ws(*io_p);
  if (*p != '"') return 0;
  p++;
  size_t len = 0u;
  while (*p && *p != '"') {
    unsigned char ch = (unsigned char)*p++;
    if (ch < 0x20u || ch == '\\') return 0;
    if (len + 1u >= out_size) return 0;
    out[len++] = (char)ch;
  }
  if (*p != '"') return 0;
  out[len] = '\0';
  *io_p = p + 1;
  return 1;
}

static int read_json_pos_int64(const char **io_p, int64_t *out) {
  const char *p = skip_ws(*io_p);
  if (*p < '0' || *p > '9') return 0;
  uint64_t val = 0u;
  while (*p >= '0' && *p <= '9') {
    uint64_t digit = (uint64_t)(*p - '0');
    if (val > ((uint64_t)INT64_MAX - digit) / 10u) return 0;
    val = val * 10u + digit;
    p++;
  }
  if (val == 0u) return 0;
  *out = (int64_t)val;
  *io_p = p;
  return 1;
}

static int skip_json_value(const char **io_p) {
  const char *p = skip_ws(*io_p);
  if (*p == '"') {
    char dummy[1024];
    return read_json_string(&p, dummy, sizeof dummy) ? (*io_p = p, 1) : 0;
  }
  if ((*p >= '0' && *p <= '9') || *p == '-') {
    if (*p == '-') p++;
    if (*p < '0' || *p > '9') return 0;
    while ((*p >= '0' && *p <= '9') || *p == '.' || *p == 'e' || *p == 'E' || *p == '+' || *p == '-') p++;
    *io_p = p;
    return 1;
  }
  if (strncmp(p, "true", 4) == 0) { *io_p = p + 4; return 1; }
  if (strncmp(p, "false", 5) == 0) { *io_p = p + 5; return 1; }
  if (strncmp(p, "null", 4) == 0) { *io_p = p + 4; return 1; }
  return 0;
}

static int parse_jsonl_line(const char *line, char *out_game, size_t game_sz, char *out_id, size_t id_sz, int64_t *out_ts) {
  const char *p = skip_ws(line);
  if (*p != '{') return 0;
  p++;
  int have_game = 0, have_id = 0, have_ts = 0;
  for (;;) {
    p = skip_ws(p);
    if (*p == '}') {
      p = skip_ws(p + 1);
      return (*p == '\0' && have_game && have_id && have_ts) ? 1 : 0;
    }
    char key[64];
    if (!read_json_string(&p, key, sizeof key)) return 0;
    p = skip_ws(p);
    if (*p != ':') return 0;
    p = skip_ws(p + 1);
    if (strcmp(key, "game") == 0) {
      if (!read_json_string(&p, out_game, game_sz)) return 0;
      have_game = 1;
    } else if (strcmp(key, "id") == 0) {
      if (!read_json_string(&p, out_id, id_sz)) return 0;
      have_id = 1;
    } else if (strcmp(key, "timestamp") == 0) {
      if (!read_json_pos_int64(&p, out_ts)) return 0;
      have_ts = 1;
    } else {
      if (!skip_json_value(&p)) return 0;
    }
    p = skip_ws(p);
    if (*p == ',') {
      p++;
      continue;
    }
    if (*p == '}') continue;
    return 0;
  }
}

int dp_achievements_parse_line(
  const char *line,
  char *out_game,
  size_t game_sz,
  char *out_id,
  size_t id_sz,
  int64_t *out_ts
) {
  if (!line || !out_game || game_sz == 0u || !out_id || id_sz == 0u || !out_ts) return 0;
  out_game[0] = '\0';
  out_id[0] = '\0';
  *out_ts = 0;
  return parse_jsonl_line(line, out_game, game_sz, out_id, id_sz, out_ts);
}

int dp_achievements_load(dp_achievements_store *store, const char *path, char *err, size_t err_size) {
  if (!store) return 0;
  dp_achievements_free(store);
  dp_achievements_init(store, path);
  if (!path || !path[0]) return 1;
  if (strlen(path) >= sizeof store->path) {
    set_err(err, err_size, "Achievements log path is too long.");
    return 0;
  }

  FILE *f = fopen(path, "rb");
  if (!f) {
    if (errno == ENOENT) return 1;
    set_err(err, err_size, strerror(errno));
    return 0;
  }

  char line[2048];
  while (fgets(line, sizeof line, f)) {
    size_t len = strlen(line);
    if (len == sizeof line - 1u && line[len - 1u] != '\n') {
      int ch;
      while ((ch = fgetc(f)) != EOF && ch != '\n') {}
      continue;
    }
    char game_id[128];
    char ach_id[DP_ACHIEVEMENT_ID_MAX + 1u];
    int64_t ts = 0;
    if (parse_jsonl_line(line, game_id, sizeof game_id, ach_id, sizeof ach_id, &ts)) {
      (void)upsert_memory(store, game_id, ach_id, ts);
    }
  }
  if (ferror(f)) {
    set_err(err, err_size, strerror(errno));
    fclose(f);
    return 0;
  }
  fclose(f);
  return 1;
}

const dp_achievement_desc *dp_achievements_find_declared(
  const dp_achievement_desc *list,
  uint32_t count,
  const char *id
) {
  if (!list || count == 0u || !id || !id[0]) return NULL;
  for (uint32_t i = 0u; i < count; i++) {
    if (list[i].id && strcmp(list[i].id, id) == 0) return &list[i];
  }
  return NULL;
}

int dp_achievements_earned_at(
  const dp_achievements_store *store,
  const char *game_id,
  const char *ach_id,
  int64_t *out_ts_ms
) {
  if (!store || !game_id || !ach_id) return 0;
  int idx = find_unlock_index(store, game_id, ach_id);
  if (idx < 0) return 0;
  if (out_ts_ms) *out_ts_ms = store->items[idx].timestamp_ms;
  return 1;
}

uint32_t dp_achievements_count_earned(
  const dp_achievements_store *store,
  const char *game_id,
  const dp_achievement_desc *list,
  uint32_t count
) {
  if (!store || !game_id || !list || count == 0u) return 0u;
  uint32_t earned = 0u;
  for (uint32_t i = 0u; i < count; i++) {
    if (list[i].id && dp_achievements_earned_at(store, game_id, list[i].id, NULL)) earned++;
  }
  return earned;
}

dp_game_status dp_achievements_game_status(
  const dp_achievements_store *store,
  const char *game_id,
  const dp_achievement_desc *list,
  uint32_t count
) {
  if (!store || !game_id || !list || count == 0u) return DP_GAME_STATUS_NONE;
  uint32_t earned_all = 0u;
  uint32_t beaten_total = 0u;
  uint32_t beaten_earned = 0u;
  for (uint32_t i = 0u; i < count; i++) {
    int has = (list[i].id && dp_achievements_earned_at(store, game_id, list[i].id, NULL)) ? 1 : 0;
    if (has) earned_all++;
    if (list[i].beaten) {
      beaten_total++;
      if (has) beaten_earned++;
    }
  }
  if (earned_all == count) return DP_GAME_STATUS_MASTERED;
  if (beaten_total > 0u && beaten_earned == beaten_total) return DP_GAME_STATUS_BEATEN;
  return DP_GAME_STATUS_NONE;
}

static int append_line_durable(const char *path, const char *line, size_t len, char *err, size_t err_size) {
#ifdef _WIN32
  FILE *f = fopen(path, "ab");
  if (!f) {
    set_err(err, err_size, strerror(errno));
    return 0;
  }
  int ok = fwrite(line, 1u, len, f) == len && fflush(f) == 0 && _commit(_fileno(f)) == 0;
  int reason = errno;
  if (fclose(f) != 0 && ok) {
    ok = 0;
    reason = errno;
  }
  if (!ok) set_err(err, err_size, strerror(reason));
  return ok;
#else
  int fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0600);
  if (fd < 0) {
    set_err(err, err_size, strerror(errno));
    return 0;
  }
  FILE *f = fdopen(fd, "ab");
  if (!f) {
    int reason = errno;
    close(fd);
    set_err(err, err_size, strerror(reason));
    return 0;
  }
#if defined(__vita__) || defined(__psp__) || defined(PSP) || defined(__3ds__) || defined(_3DS) || defined(DP_TEST_FAT32_SWAP)
  int ok = fwrite(line, 1u, len, f) == len && fflush(f) == 0 &&
           (fsync(fileno(f)) == 0 || errno == ENOSYS || errno == EINVAL);
#else
  int ok = fwrite(line, 1u, len, f) == len && fflush(f) == 0 && fsync(fileno(f)) == 0;
#endif
  int reason = errno;
  if (fclose(f) != 0 && ok) {
    ok = 0;
    reason = errno;
  }
  if (!ok) set_err(err, err_size, strerror(reason));
  return ok;
#endif
}

int dp_achievements_record(
  dp_achievements_store *store,
  const char *game_id,
  const char *ach_id,
  int64_t timestamp_ms,
  const dp_achievement_desc *list,
  uint32_t list_count,
  char *err,
  size_t err_size
) {
  if (!store || !dp_achievement_id_valid(game_id) || !dp_achievement_id_valid(ach_id)) return 0;
  if (!dp_achievements_find_declared(list, list_count, ach_id)) return 0;
  if (dp_achievements_earned_at(store, game_id, ach_id, NULL)) return 0;
  if (count_for_game(store, game_id) >= DP_ACHIEVEMENTS_MAX_PER_GAME) return 0;

  int64_t ts = timestamp_ms > 0 ? timestamp_ms : dp_achievements_now_ms();
  if (store->path[0]) {
    char row[512];
    int n = snprintf(row, sizeof row, "{\"game\":\"%s\",\"id\":\"%s\",\"timestamp\":%lld}\n",
                     game_id, ach_id, (long long)ts);
    if (n <= 0 || (size_t)n >= sizeof row) {
      set_err(err, err_size, "Achievement record line exceeds buffer.");
      return -1;
    }
    if (!append_line_durable(store->path, row, (size_t)n, err, err_size)) return -1;
  }

  if (!upsert_memory(store, game_id, ach_id, ts)) return 0;
  return 1;
}

int dp_achievements_merge_unlock(
  dp_achievements_store *store,
  const char *game_id,
  const char *ach_id,
  int64_t timestamp_ms,
  char *err,
  size_t err_size
) {
  if (!store || !dp_achievement_id_valid(game_id) || !dp_achievement_id_valid(ach_id) || timestamp_ms <= 0) return 0;
  int existing = find_unlock_index(store, game_id, ach_id);
  int status = 1;
  if (existing >= 0) {
    if (timestamp_ms >= store->items[existing].timestamp_ms) return 0;
    status = 2;
  } else if (count_for_game(store, game_id) >= DP_ACHIEVEMENTS_MAX_PER_GAME) {
    return 0;
  }

  if (store->path[0]) {
    char row[512];
    int n = snprintf(row, sizeof row, "{\"game\":\"%s\",\"id\":\"%s\",\"timestamp\":%lld}\n",
                     game_id, ach_id, (long long)timestamp_ms);
    if (n <= 0 || (size_t)n >= sizeof row) {
      set_err(err, err_size, "Achievement record line exceeds buffer.");
      return -1;
    }
    if (!append_line_durable(store->path, row, (size_t)n, err, err_size)) return -1;
  }

  if (!upsert_memory(store, game_id, ach_id, timestamp_ms)) return 0;
  return status;
}
