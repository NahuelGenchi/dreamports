/*
 * Standalone unit, security, and UI tests for launcher/profile_archive.h/.c and
 * launcher/settings_ui.h/.c. Zero SDL3 headers; MIT licensed.
 *
 * SPDX-License-Identifier: MIT
 */

#if defined(__APPLE__)
#define _DARWIN_C_SOURCE 1
#elif !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#endif

#include "achievements.h"
#include "controls.h"
#include "disc_hash.h"
#include "profile.h"
#include "profile_archive.h"
#include "settings_ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

#define CHECK(cond, msg)                                                      \
  do {                                                                        \
    if (!(cond)) {                                                            \
      fprintf(stderr, "FAIL %s:%d: %s (%s)\n", __FILE__, __LINE__, #cond, msg); \
      return 1;                                                               \
    }                                                                         \
  } while (0)

static int mk_dir(const char *path) {
#ifdef _WIN32
  return _mkdir(path) == 0 || _mkdir(path) != 0;
#else
  return mkdir(path, 0700) == 0;
#endif
}

static int write_bytes(const char *path, const void *data, size_t len) {
  FILE *f = fopen(path, "wb");
  if (!f) return 0;
  size_t wrote = len > 0u ? fwrite(data, 1u, len, f) : 0u;
  int ok = (wrote == len) && (fflush(f) == 0);
  if (fclose(f) != 0) ok = 0;
  return ok;
}

static int read_bytes(const char *path, uint8_t **out_buf, size_t *out_len) {
  *out_buf = NULL;
  *out_len = 0u;
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  if (fseek(f, 0, SEEK_END) != 0) {
    fclose(f);
    return 0;
  }
  long sz = ftell(f);
  if (sz < 0 || fseek(f, 0, SEEK_SET) != 0) {
    fclose(f);
    return 0;
  }
  size_t len = (size_t)sz;
  uint8_t *buf = (uint8_t *)malloc(len > 0u ? len : 1u);
  if (!buf) {
    fclose(f);
    return 0;
  }
  size_t got = len > 0u ? fread(buf, 1u, len, f) : 0u;
  fclose(f);
  if (got != len) {
    free(buf);
    return 0;
  }
  *out_buf = buf;
  *out_len = len;
  return 1;
}

static int buf_contains_ascii(const uint8_t *buf, size_t len, const char *needle) {
  size_t nlen = strlen(needle);
  if (nlen == 0u || len < nlen) return 0;
  for (size_t i = 0u; i + nlen <= len; i++) {
    if (memcmp(buf + i, needle, nlen) == 0) return 1;
  }
  return 0;
}

static void put16be(uint8_t *p, uint16_t v) {
  p[0] = (uint8_t)(v >> 8);
  p[1] = (uint8_t)(v & 0xFFu);
}

static void put32be(uint8_t *p, uint32_t v) {
  p[0] = (uint8_t)(v >> 24);
  p[1] = (uint8_t)((v >> 16) & 0xFFu);
  p[2] = (uint8_t)((v >> 8) & 0xFFu);
  p[3] = (uint8_t)(v & 0xFFu);
}

typedef struct raw_entry_spec {
  const uint8_t *path;
  size_t path_len;
  const uint8_t *data;
  size_t data_len;
  uint32_t claimed_data_len;
} raw_entry_spec;

static int write_synthetic_archive(
  const char *out_path,
  const char *magic,
  uint32_t version,
  uint32_t header_count,
  const raw_entry_spec *specs,
  size_t spec_count,
  int trailing_garbage
) {
  size_t cap = 4096u;
  for (size_t i = 0u; i < spec_count; i++) cap += specs[i].path_len + specs[i].data_len + 16u;
  uint8_t *buf = (uint8_t *)malloc(cap);
  if (!buf) return 0;

  size_t pos = 0u;
  memcpy(buf + pos, magic, 8u);
  pos += 8u;
  put32be(buf + pos, version);
  pos += 4u;
  put32be(buf + pos, header_count);
  pos += 4u;

  for (size_t i = 0u; i < spec_count; i++) {
    put16be(buf + pos, (uint16_t)specs[i].path_len);
    pos += 2u;
    uint32_t clen = specs[i].claimed_data_len ? specs[i].claimed_data_len : (uint32_t)specs[i].data_len;
    put32be(buf + pos, clen);
    pos += 4u;
    if (specs[i].path_len > 0u) {
      memcpy(buf + pos, specs[i].path, specs[i].path_len);
      pos += specs[i].path_len;
    }
    if (specs[i].data_len > 0u) {
      memcpy(buf + pos, specs[i].data, specs[i].data_len);
      pos += specs[i].data_len;
    }
  }
  if (trailing_garbage) buf[pos++] = 0x5Au;

  dp_sha1_ctx ctx;
  dp_sha1_init(&ctx);
  dp_sha1_update(&ctx, buf, pos);
  char hex[41];
  dp_sha1_final_hex(&ctx, hex);
  memcpy(buf + pos, hex, 40u);
  pos += 40u;

  int ok = write_bytes(out_path, buf, pos);
  free(buf);
  return ok;
}

static int test_path_allowlist(void) {
  CHECK(dp_profile_archive_path_valid("settings.tsv") == 1, "settings.tsv allowed");
  CHECK(dp_profile_archive_path_valid("controls.tsv") == 1, "controls.tsv allowed");
  CHECK(dp_profile_archive_path_valid("achievements.jsonl") == 1, "achievements.jsonl allowed");
  CHECK(dp_profile_archive_path_valid("saves/a.sav") == 1, "single-char game id allowed");
  CHECK(dp_profile_archive_path_valid("saves/sonic-advance.sav") == 1, "sonic-advance save allowed");

  CHECK(dp_profile_archive_path_valid("copies.tsv") == 0, "copies.tsv excluded");
  CHECK(dp_profile_archive_path_valid("saves/sonic-advance.sav.bak") == 0, "backup excluded");
  CHECK(dp_profile_archive_path_valid("settings.tsv.tmp") == 0, "tmp excluded");
  CHECK(dp_profile_archive_path_valid("token.txt") == 0, "token excluded");
  CHECK(dp_profile_archive_path_valid("../evil.sav") == 0, "parent escape rejected");
  CHECK(dp_profile_archive_path_valid("saves/../../evil") == 0, "nested escape rejected");
  CHECK(dp_profile_archive_path_valid("saves/bad..id.sav") == 0, "double dot rejected");
  CHECK(dp_profile_archive_path_valid("saves\\foo.sav") == 0, "backslash rejected");
  CHECK(dp_profile_archive_path_valid("/etc/passwd") == 0, "absolute rejected");
  CHECK(dp_profile_archive_path_valid("saves/.sav") == 0, "empty game_id rejected");
  CHECK(dp_profile_archive_path_valid("saves/Upper.sav") == 0, "uppercase rejected");
  return 0;
}

static int test_round_trip_and_privacy(const char *root) {
  char src_dir[1024], dst_dir[1024], arch1[1024], arch2[1024], err[256];
  snprintf(src_dir, sizeof src_dir, "%s/src_prof", root);
  snprintf(dst_dir, sizeof dst_dir, "%s/dst_prof", root);
  snprintf(arch1, sizeof arch1, "%s/out1.dpprofile", root);
  snprintf(arch2, sizeof arch2, "%s/out2.dpprofile", root);

  dp_profile src, dst;
  CHECK(dp_profile_init(&src, src_dir, 1, err, sizeof err), "init src profile");
  src.settings.volume = 0.70f;
  src.settings.muted = 1;
  src.settings.integer_scale = 1;
  snprintf(src.settings.theme, sizeof src.settings.theme, "dark");
  CHECK(dp_profile_set_extra(&src.settings, "sonic-advance", "widescreen", 1), "set extra");
  CHECK(dp_profile_save_settings(&src, err, sizeof err), "save src settings");

  dp_controls_store cs;
  dp_controls_store_init(&cs);
  dp_console_controls cc;
  dp_controls_resolve(&cs, "gba", "Game Boy Advance", NULL, 0u, &cc);
  CHECK(dp_controls_rebind_key(&cs, &cc, 0u, DP_KEY_K, NULL, 0u), "rebind gba A");
  CHECK(dp_controls_save(&cs, src.controls_path, err, sizeof err), "save src controls");

  dp_achievements_store ach;
  dp_achievements_init(&ach, src.achievements_path);
  CHECK(dp_achievements_merge_unlock(&ach, "sonic-advance", "first-ring", 1000LL, err, sizeof err) == 1, "ach 1");
  CHECK(dp_achievements_merge_unlock(&ach, "ghosts-n-goblins", "stage-1", 2500LL, err, sizeof err) == 1, "ach 2");
  dp_achievements_free(&ach);

  char save1[DP_PROFILE_PATH_MAX + 64u], save2[DP_PROFILE_PATH_MAX + 64u];
  CHECK(dp_profile_save_path(&src, "sonic-advance", save1, sizeof save1), "save1 path");
  CHECK(dp_profile_save_path(&src, "ghosts-n-goblins", save2, sizeof save2), "save2 path");
  const uint8_t sv1[] = { 0x53, 0x41, 0x56, 0x31, 0xAA, 0xBB };
  const uint8_t sv2[] = { 0x47, 0x4E, 0x47, 0x32 };
  CHECK(write_bytes(save1, sv1, sizeof sv1), "write save1");
  CHECK(write_bytes(save2, sv2, sizeof sv2), "write save2");

  /* Sensitive / non-portable files that MUST NEVER appear in exported bytes */
  const char *secret_copies = "/home/alice/secret-rom.gba\tsonic\tsha1\n";
  const char *secret_bak = "OLD_BACKUP_SECRET";
  const char *secret_tmp = "TEMP_SECRET_DATA";
  const char *secret_tok = "AUTH_SECRET_TOKEN_XYZ";
  char bak_p[DP_PROFILE_PATH_MAX + 64u], tmp_p[DP_PROFILE_PATH_MAX + 64u], tok_p[DP_PROFILE_PATH_MAX + 64u];
  snprintf(bak_p, sizeof bak_p, "%s/sonic-advance.sav.bak", src.saves_dir);
  snprintf(tmp_p, sizeof tmp_p, "%s.tmp", src.settings_path);
  snprintf(tok_p, sizeof tok_p, "%s/token.txt", src.dir);
  CHECK(write_bytes(src.copies_path, secret_copies, strlen(secret_copies)), "write copies.tsv");
  CHECK(write_bytes(bak_p, secret_bak, strlen(secret_bak)), "write .sav.bak");
  CHECK(write_bytes(tmp_p, secret_tmp, strlen(secret_tmp)), "write .tmp");
  CHECK(write_bytes(tok_p, secret_tok, strlen(secret_tok)), "write token.txt");

#ifndef _WIN32
  char outside_p[1024], symlink_save[DP_PROFILE_PATH_MAX + 64u];
  snprintf(outside_p, sizeof outside_p, "%s/outside.bin", root);
  snprintf(symlink_save, sizeof symlink_save, "%s/sym-escape.sav", src.saves_dir);
  CHECK(write_bytes(outside_p, "OUTSIDE_SYMLINK_SECRET", 22u), "write outside target");
  CHECK(symlink(outside_p, symlink_save) == 0, "create symlink inside src saves");
#endif

  uint32_t st_saves = 0u, st_ach = 0u;
  dp_profile_archive_stats(&src, &st_saves, &st_ach);
  CHECK(st_saves == 2u && st_ach == 2u, "archive stats counts only valid non-symlink saves & unlocks");

  dp_profile_archive_summary exp_sum;
  CHECK(dp_profile_export(&src, arch1, &exp_sum, err, sizeof err), "export archive");
  CHECK(exp_sum.save_count == 2u && exp_sum.achievement_count == 2u, "export summary counts");
  CHECK(exp_sum.has_settings == 1 && exp_sum.has_controls == 1 && exp_sum.has_achievements == 1, "export flags");

#ifndef _WIN32
  struct stat st;
  CHECK(stat(arch1, &st) == 0 && (st.st_mode & 0777) == 0600, "exported file mode 0600");
#endif

  uint8_t *raw1 = NULL;
  size_t len1 = 0u;
  CHECK(read_bytes(arch1, &raw1, &len1), "read arch1 bytes");
  CHECK(!buf_contains_ascii(raw1, len1, "/home/alice/secret-rom.gba"), "copies path never exported");
  CHECK(!buf_contains_ascii(raw1, len1, "copies.tsv"), "copies.tsv never exported");
  CHECK(!buf_contains_ascii(raw1, len1, "OLD_BACKUP_SECRET"), "bak never exported");
  CHECK(!buf_contains_ascii(raw1, len1, "TEMP_SECRET_DATA"), "tmp never exported");
  CHECK(!buf_contains_ascii(raw1, len1, "AUTH_SECRET_TOKEN_XYZ"), "token never exported");
#ifndef _WIN32
  CHECK(!buf_contains_ascii(raw1, len1, "OUTSIDE_SYMLINK_SECRET"), "symlink content never exported");
  CHECK(!buf_contains_ascii(raw1, len1, "sym-escape.sav"), "symlink filename never exported");
#endif

  CHECK(dp_profile_init(&dst, dst_dir, 0, err, sizeof err), "init dst descriptor");
  dp_profile_archive_summary imp_sum;
  CHECK(dp_profile_import(&dst, arch1, &imp_sum, err, sizeof err), "import into fresh profile");
  CHECK(imp_sum.save_count == 2u && imp_sum.achievement_added == 2u && imp_sum.backup_count == 0u, "fresh import summary");

  FILE *no_copies = fopen(dst.copies_path, "rb");
  CHECK(no_copies == NULL, "copies.tsv absent on fresh import");

  CHECK(dp_profile_load_settings(&dst, err, sizeof err), "load dst settings");
  CHECK(dst.settings.muted == 1 && dst.settings.integer_scale == 1, "imported audio/scale settings");
  CHECK(strcmp(dst.settings.theme, "dark") == 0, "imported theme");
  int ex_on = 0;
  CHECK(dp_profile_get_extra(&dst.settings, "sonic-advance", "widescreen", &ex_on) && ex_on == 1, "imported extra");

  dp_controls_store dst_cs;
  dp_controls_store_init(&dst_cs);
  CHECK(dp_controls_load(&dst_cs, dst.controls_path, err, sizeof err), "load dst controls");
  dp_console_controls dst_cc;
  dp_controls_resolve(&dst_cs, "gba", "Game Boy Advance", NULL, 0u, &dst_cc);
  CHECK(dst_cc.buttons[0].key == DP_KEY_K, "imported control binding");

  dp_profile_archive_summary exp2;
  CHECK(dp_profile_export(&dst, arch2, &exp2, err, sizeof err), "deterministic re-export");
  uint8_t *raw2 = NULL;
  size_t len2 = 0u;
  CHECK(read_bytes(arch2, &raw2, &len2), "read arch2");
  CHECK(len1 == len2 && memcmp(raw1, raw2, len1) == 0, "round-trip re-export is byte-identical");

  free(raw1);
  free(raw2);
  return 0;
}

static int test_non_destructive_merge(const char *root) {
  char arch[1024], merge_dir[1024], err[256];
  snprintf(arch, sizeof arch, "%s/out1.dpprofile", root);
  snprintf(merge_dir, sizeof merge_dir, "%s/merge_prof", root);

  dp_profile mp;
  CHECK(dp_profile_init(&mp, merge_dir, 1, err, sizeof err), "init merge prof");
  const char *local_copies = "/home/bob/bob.gba\tsonic\tabcd\n";
  CHECK(write_bytes(mp.copies_path, local_copies, strlen(local_copies)), "seed local copies.tsv");

  char s1[DP_PROFILE_PATH_MAX + 64u], s2[DP_PROFILE_PATH_MAX + 64u], s3[DP_PROFILE_PATH_MAX + 64u];
  char s1_bak[DP_PROFILE_PATH_MAX + 80u], s2_bak[DP_PROFILE_PATH_MAX + 80u];
  CHECK(dp_profile_save_path(&mp, "sonic-advance", s1, sizeof s1), "s1");
  CHECK(dp_profile_save_path(&mp, "ghosts-n-goblins", s2, sizeof s2), "s2");
  CHECK(dp_profile_save_path(&mp, "local-only", s3, sizeof s3), "s3");
  snprintf(s1_bak, sizeof s1_bak, "%s.bak", s1);
  snprintf(s2_bak, sizeof s2_bak, "%s.bak", s2);

  const uint8_t local_sv1[] = { 0x99, 0x88, 0x77 };
  const uint8_t same_sv2[] = { 0x47, 0x4E, 0x47, 0x32 };
  const uint8_t local_only[] = { 0x01, 0x02 };
  CHECK(write_bytes(s1, local_sv1, sizeof local_sv1), "write different local save");
  CHECK(write_bytes(s2, same_sv2, sizeof same_sv2), "write identical local save");
  CHECK(write_bytes(s3, local_only, sizeof local_only), "write local-only save");

  dp_achievements_store ach;
  dp_achievements_init(&ach, mp.achievements_path);
  /* Later timestamp (2000) for first-ring should be updated to imported earlier timestamp (1000). */
  CHECK(dp_achievements_merge_unlock(&ach, "sonic-advance", "first-ring", 2000LL, err, sizeof err) == 1, "local ring");
  CHECK(dp_achievements_merge_unlock(&ach, "sonic-advance", "local-trophy", 1500LL, err, sizeof err) == 1, "local only");
  dp_achievements_free(&ach);

  dp_profile_archive_summary sum;
  CHECK(dp_profile_import(&mp, arch, &sum, err, sizeof err), "merge import");
  CHECK(sum.backup_count == 1u, "exactly one displaced save backed up");
  CHECK(sum.achievement_added == 2u, "1 new + 1 earlier-timestamp improvement merged");

  uint8_t *buf = NULL;
  size_t blen = 0u;
  CHECK(read_bytes(mp.copies_path, &buf, &blen) && blen == strlen(local_copies) &&
        memcmp(buf, local_copies, blen) == 0, "local copies.tsv completely untouched");
  free(buf);

  CHECK(read_bytes(s1_bak, &buf, &blen) && blen == sizeof local_sv1 &&
        memcmp(buf, local_sv1, blen) == 0, "displaced local save preserved in .sav.bak");
  free(buf);

  FILE *f_no_bak = fopen(s2_bak, "rb");
  CHECK(f_no_bak == NULL, "identical save creates no .bak");

  CHECK(read_bytes(s3, &buf, &blen) && blen == sizeof local_only &&
        memcmp(buf, local_only, blen) == 0, "local-only save preserved");
  free(buf);

  dp_achievements_store merged_ach;
  dp_achievements_init(&merged_ach, mp.achievements_path);
  CHECK(dp_achievements_load(&merged_ach, mp.achievements_path, err, sizeof err), "reload merged achievements");
  int64_t ts = 0;
  CHECK(dp_achievements_earned_at(&merged_ach, "sonic-advance", "first-ring", &ts) && ts == 1000LL, "earliest ts wins");
  CHECK(dp_achievements_earned_at(&merged_ach, "sonic-advance", "local-trophy", &ts) && ts == 1500LL, "local trophy kept");
  CHECK(dp_achievements_earned_at(&merged_ach, "ghosts-n-goblins", "stage-1", &ts) && ts == 2500LL, "imported trophy added");
  dp_achievements_free(&merged_ach);
  return 0;
}

static int check_sentinel_untouched(const char *set_p, const char *sav_p) {
  uint8_t *buf = NULL;
  size_t len = 0u;
  CHECK(read_bytes(set_p, &buf, &len) && len == 26u && memcmp(buf, "dp-settings-v1\nvolume\t0.5\n", 26u) == 0,
        "sentinel settings untouched");
  free(buf);
  CHECK(read_bytes(sav_p, &buf, &len) && len == 8u && memcmp(buf, "SENTINEL", 8u) == 0,
        "sentinel save untouched");
  free(buf);
  return 0;
}

static int test_adversarial_validation(const char *root) {
  char arch[1024], adv_dir[1024], bad[1024], err[256];
  snprintf(arch, sizeof arch, "%s/out1.dpprofile", root);
  snprintf(adv_dir, sizeof adv_dir, "%s/adv_prof", root);
  snprintf(bad, sizeof bad, "%s/bad.dpprofile", root);

  dp_profile adv;
  CHECK(dp_profile_init(&adv, adv_dir, 1, err, sizeof err), "init adv profile");
  char sent_sav[DP_PROFILE_PATH_MAX + 64u];
  CHECK(dp_profile_save_path(&adv, "sonic-advance", sent_sav, sizeof sent_sav), "sent sav path");
  CHECK(write_bytes(adv.settings_path, "dp-settings-v1\nvolume\t0.5\n", 26u), "seed sentinel settings");
  CHECK(write_bytes(sent_sav, "SENTINEL", 8u), "seed sentinel save");

  uint8_t *valid = NULL;
  size_t vlen = 0u;
  CHECK(read_bytes(arch, &valid, &vlen) && vlen > 64u, "read valid archive");

  /* 1. Truncated */
  CHECK(write_bytes(bad, valid, vlen - 1u), "write truncated");
  CHECK(!dp_profile_import(&adv, bad, NULL, err, sizeof err), "reject truncated");
  CHECK(check_sentinel_untouched(adv.settings_path, sent_sav) == 0, "sentinel after truncated");

  /* 2. Flipped byte -> SHA-1 mismatch */
  valid[20] ^= 0xFFu;
  CHECK(write_bytes(bad, valid, vlen), "write tampered byte");
  valid[20] ^= 0xFFu;
  CHECK(!dp_profile_import(&adv, bad, NULL, err, sizeof err), "reject checksum mismatch");
  CHECK(check_sentinel_untouched(adv.settings_path, sent_sav) == 0, "sentinel after checksum mismatch");

  /* 3. Bad magic, bad version, oversized claim */
  const uint8_t dummy[] = { 1, 2, 3 };
  raw_entry_spec good_ent = { (const uint8_t *)"saves/a.sav", 11u, dummy, 3u, 0u };
  CHECK(write_synthetic_archive(bad, "EVILPROF", 1u, 1u, &good_ent, 1u, 0), "bad magic");
  CHECK(!dp_profile_import(&adv, bad, NULL, err, sizeof err), "reject bad magic");
  CHECK(write_synthetic_archive(bad, DP_PROFILE_ARCHIVE_MAGIC, 99u, 1u, &good_ent, 1u, 0), "bad version");
  CHECK(!dp_profile_import(&adv, bad, NULL, err, sizeof err), "reject bad version");

  raw_entry_spec oversized = { (const uint8_t *)"saves/a.sav", 11u, dummy, 3u, 32u * 1024u * 1024u };
  CHECK(write_synthetic_archive(bad, DP_PROFILE_ARCHIVE_MAGIC, 1u, 1u, &oversized, 1u, 0), "oversized claim");
  CHECK(!dp_profile_import(&adv, bad, NULL, err, sizeof err), "reject oversized claim");

  /* 4. Traversal, disallowed paths, NUL in path, duplicate entry, trailing garbage */
  const char *bad_paths[] = {
    "../evil.sav",
    "saves/../../evil",
    "saves/bad..id.sav",
    "saves\\foo.sav",
    "copies.tsv"
  };
  for (size_t i = 0u; i < sizeof bad_paths / sizeof bad_paths[0]; i++) {
    raw_entry_spec sp = { (const uint8_t *)bad_paths[i], strlen(bad_paths[i]), dummy, 3u, 0u };
    CHECK(write_synthetic_archive(bad, DP_PROFILE_ARCHIVE_MAGIC, 1u, 1u, &sp, 1u, 0), "write evil path");
    CHECK(!dp_profile_import(&adv, bad, NULL, err, sizeof err), "reject disallowed path");
    CHECK(check_sentinel_untouched(adv.settings_path, sent_sav) == 0, "sentinel untouched after bad path");
  }

  const uint8_t nul_path[] = { 's','a','v','e','s','/','a','\0','b','.','s','a','v' };
  raw_entry_spec nul_sp = { nul_path, sizeof nul_path, dummy, 3u, 0u };
  CHECK(write_synthetic_archive(bad, DP_PROFILE_ARCHIVE_MAGIC, 1u, 1u, &nul_sp, 1u, 0), "write NUL path");
  CHECK(!dp_profile_import(&adv, bad, NULL, err, sizeof err), "reject NUL in path");

  raw_entry_spec dup_sp[2] = { good_ent, good_ent };
  CHECK(write_synthetic_archive(bad, DP_PROFILE_ARCHIVE_MAGIC, 1u, 2u, dup_sp, 2u, 0), "write duplicate");
  CHECK(!dp_profile_import(&adv, bad, NULL, err, sizeof err), "reject duplicate entries");

  CHECK(write_synthetic_archive(bad, DP_PROFILE_ARCHIVE_MAGIC, 1u, 1u, &good_ent, 1u, 1), "write trailing byte");
  CHECK(!dp_profile_import(&adv, bad, NULL, err, sizeof err), "reject trailing bytes");

  /* 5. Corrupt settings or achievements payload rejected pre-flight */
  const char *bad_ach = "{\"game\":\"BAD_ID\",\"id\":\"a\",\"timestamp\":1}\n";
  raw_entry_spec bad_ach_pair[2] = {
    { (const uint8_t *)"achievements.jsonl", 18u, (const uint8_t *)bad_ach, strlen(bad_ach), 0u },
    { (const uint8_t *)"saves/sonic-advance.sav", 23u, (const uint8_t *)"NEW_BAD", 7u, 0u }
  };
  CHECK(write_synthetic_archive(bad, DP_PROFILE_ARCHIVE_MAGIC, 1u, 2u, bad_ach_pair, 2u, 0), "write bad ach pair");
  CHECK(!dp_profile_import(&adv, bad, NULL, err, sizeof err), "reject corrupt achievements before saving");
  CHECK(check_sentinel_untouched(adv.settings_path, sent_sav) == 0, "atomic pre-flight keeps saves untouched");

#ifndef _WIN32
  char ext_target[1024], sym_dst[DP_PROFILE_PATH_MAX + 64u];
  snprintf(ext_target, sizeof ext_target, "%s/ext_target.bin", root);
  snprintf(sym_dst, sizeof sym_dst, "%s/symtest.sav", adv.saves_dir);
  CHECK(write_bytes(ext_target, "KEEP_EXT", 8u), "seed ext target");
  CHECK(symlink(ext_target, sym_dst) == 0, "create dst symlink");
  raw_entry_spec sym_ent = { (const uint8_t *)"saves/symtest.sav", 17u, (const uint8_t *)"PWND", 4u, 0u };
  CHECK(write_synthetic_archive(bad, DP_PROFILE_ARCHIVE_MAGIC, 1u, 1u, &sym_ent, 1u, 0), "write sym test arch");
  CHECK(!dp_profile_import(&adv, bad, NULL, err, sizeof err), "refuse symlink overwrite");
  uint8_t *ebuf = NULL;
  size_t elen = 0u;
  CHECK(read_bytes(ext_target, &ebuf, &elen) && elen == 8u && memcmp(ebuf, "KEEP_EXT", 8u) == 0,
        "symlink target untouched");
  free(ebuf);
#endif

  free(valid);
  return 0;
}

static int test_settings_ui(void) {
  const dp_theme_palette *light = dp_theme_palette_for(DP_THEME_MODE_LIGHT);
  const dp_theme_palette *dark = dp_theme_palette_for(DP_THEME_MODE_DARK);

  dp_settings_ui *ui = (dp_settings_ui *)malloc(sizeof *ui);
  CHECK(ui != NULL, "alloc settings_ui");
  dp_settings_ui_init(ui);

  dp_settings_view view = { 0.80f, 0, 1, 2u, 5u, 1 };
  dp_frame f_light, f_dark;
  dp_settings_ui_set_theme(ui, DP_THEME_LIGHT, DP_THEME_MODE_LIGHT);
  dp_settings_ui_render(ui, &view, &f_light);
  CHECK(f_light.width == DP_SETTINGS_UI_WIDTH && f_light.height == DP_SETTINGS_UI_HEIGHT, "light size");
  CHECK(f_light.pixels[0] == light->page, "light background");
  uint32_t light_px0 = f_light.pixels[0];

  dp_settings_ui_set_theme(ui, DP_THEME_DARK, DP_THEME_MODE_DARK);
  dp_settings_ui_render(ui, &view, &f_dark);
  CHECK(f_dark.pixels[0] == dark->page, "dark background");
  CHECK(f_dark.pixels[0] != light_px0, "light vs dark pixels differ");

  CHECK(dp_settings_ui_step_input(ui, DP_UI_ACTIVATE, -1, -1, 0) == DP_SETTINGS_ACT_THEME, "row 0 theme");
  CHECK(dp_settings_ui_step_input(ui, DP_UI_DOWN, -1, -1, 0) == DP_SETTINGS_ACT_NONE, "move row 1");
  CHECK(dp_settings_ui_step_input(ui, DP_UI_LEFT, -1, -1, 0) == DP_SETTINGS_ACT_VOLUME_DOWN, "vol down");
  CHECK(dp_settings_ui_step_input(ui, DP_UI_RIGHT, -1, -1, 0) == DP_SETTINGS_ACT_VOLUME_UP, "vol up");
  CHECK(dp_settings_ui_step_input(ui, DP_UI_DOWN, -1, -1, 0) == DP_SETTINGS_ACT_NONE, "move row 2");
  CHECK(dp_settings_ui_step_input(ui, DP_UI_ACTIVATE, -1, -1, 0) == DP_SETTINGS_ACT_MUTE_TOGGLE, "mute toggle");
  CHECK(dp_settings_ui_step_input(ui, DP_UI_DOWN, -1, -1, 0) == DP_SETTINGS_ACT_NONE, "move row 3");
  CHECK(dp_settings_ui_step_input(ui, DP_UI_ACTIVATE, -1, -1, 0) == DP_SETTINGS_ACT_SCALE_TOGGLE, "scale toggle");
  CHECK(dp_settings_ui_step_input(ui, DP_UI_DOWN, -1, -1, 0) == DP_SETTINGS_ACT_NONE, "move row 4");
  CHECK(dp_settings_ui_step_input(ui, DP_UI_ACTIVATE, -1, -1, 0) == DP_SETTINGS_ACT_CONTROLS, "controls");
  CHECK(dp_settings_ui_step_input(ui, DP_UI_DOWN, -1, -1, 0) == DP_SETTINGS_ACT_NONE, "move row 5");
  CHECK(dp_settings_ui_step_input(ui, DP_UI_ACTIVATE, -1, -1, 0) == DP_SETTINGS_ACT_EXPORT, "export");
  CHECK(dp_settings_ui_step_input(ui, DP_UI_DOWN, -1, -1, 0) == DP_SETTINGS_ACT_NONE, "move row 6");
  CHECK(dp_settings_ui_step_input(ui, DP_UI_ACTIVATE, -1, -1, 0) == DP_SETTINGS_ACT_IMPORT, "import");
  CHECK(dp_settings_ui_step_input(ui, DP_UI_THEME, -1, -1, 0) == DP_SETTINGS_ACT_THEME, "M theme shortcut");
  CHECK(dp_settings_ui_step_input(ui, DP_UI_BACK, -1, -1, 0) == DP_SETTINGS_ACT_BACK, "back shortcut");
  CHECK(dp_settings_ui_step_input(ui, 0u, 560, 22, 1) == DP_SETTINGS_ACT_BACK, "mouse back click");

  free(ui);
  return 0;
}

int main(int argc, char **argv) {
  if (test_path_allowlist() != 0) return 1;
  if (test_settings_ui() != 0) return 1;

  if (argc >= 3 && strcmp(argv[1], "--self-test") == 0) {
    (void)mk_dir(argv[2]);
    if (test_round_trip_and_privacy(argv[2]) != 0) return 1;
    if (test_non_destructive_merge(argv[2]) != 0) return 1;
    if (test_adversarial_validation(argv[2]) != 0) return 1;
  }

  printf("profile archive tests passed\n");
  return 0;
}
