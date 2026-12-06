/*
 * Standalone unit tests and disc-image hashing helper for launcher/disc_hash.c,
 * launcher/copies.c, and launcher/setup_ui.c.
 *
 * SPDX-License-Identifier: MIT
 */

#include "copies.h"
#include "disc_hash.h"
#include "setup_ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ASSERT_TRUE(cond)                                                     \
  do {                                                                        \
    if (!(cond)) {                                                            \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);         \
      return 1;                                                               \
    }                                                                         \
  } while (0)

static int write_bytes(const char *path, const uint8_t *data, size_t len) {
  FILE *f = fopen(path, "wb");
  if (!f) return 0;
  size_t wrote = len ? fwrite(data, 1, len, f) : 0;
  fclose(f);
  return wrote == len;
}

static int sha1_buf_hex(const uint8_t *data, size_t len, char out_hex[41]) {
  dp_sha1_ctx ctx;
  dp_sha1_init(&ctx);
  if (len) dp_sha1_update(&ctx, data, len);
  dp_sha1_final_hex(&ctx, out_hex);
  return 1;
}

static int test_sha1_vectors(void) {
  char hex[41];
  sha1_buf_hex((const uint8_t *)"", 0, hex);
  ASSERT_TRUE(strcmp(hex, "da39a3ee5e6b4b0d3255bfef95601890afd80709") == 0);

  sha1_buf_hex((const uint8_t *)"abc", 3, hex);
  ASSERT_TRUE(strcmp(hex, "a9993e364706816aba3e25717850c26c9cd0d89d") == 0);

  const char *v3 = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
  dp_sha1_ctx ctx;
  dp_sha1_init(&ctx);
  for (size_t i = 0; v3[i]; i += 7) {
    size_t chunk = strlen(v3 + i);
    if (chunk > 7) chunk = 7;
    dp_sha1_update(&ctx, (const uint8_t *)(v3 + i), chunk);
  }
  dp_sha1_final_hex(&ctx, hex);
  ASSERT_TRUE(strcmp(hex, "84983e441c3bd26ebaae4aa1f95129e5e54670f1") == 0);
  return 0;
}

static int run_self_tests(const char *dir) {
  ASSERT_TRUE(test_sha1_vectors() == 0);

  char p_main[4096], p_addon[4096], p_wrong[4096], p_big[4096], p_empty[4096];
  char p_cue[4096], p_tr1[4096], p_tr2[4096], p_badcue[4096], p_store[4096], p_tmp[4096];
  snprintf(p_main, sizeof p_main, "%s/main.gba", dir);
  snprintf(p_addon, sizeof p_addon, "%s/addon.gba", dir);
  snprintf(p_wrong, sizeof p_wrong, "%s/wrong.gba", dir);
  snprintf(p_big, sizeof p_big, "%s/big.gba", dir);
  snprintf(p_empty, sizeof p_empty, "%s/empty.gba", dir);
  snprintf(p_cue, sizeof p_cue, "%s/disc.cue", dir);
  snprintf(p_tr1, sizeof p_tr1, "%s/track1.bin", dir);
  snprintf(p_tr2, sizeof p_tr2, "%s/track2.bin", dir);
  snprintf(p_badcue, sizeof p_badcue, "%s/bad.cue", dir);
  snprintf(p_store, sizeof p_store, "%s/sub/copies.tsv", dir);
  snprintf(p_tmp, sizeof p_tmp, "%s/sub/copies.tsv.tmp", dir);

  const uint8_t main_bytes[16] = {'M', 'A', 'I', 'N', 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
  const uint8_t addon_bytes[12] = {'S', 'A', '2', '!', 9, 8, 7, 6, 5, 4, 3, 2};
  const uint8_t wrong_bytes[16] = {'N', 'O', 'P', 'E', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  const uint8_t big_bytes[40] = {1};

  ASSERT_TRUE(write_bytes(p_main, main_bytes, sizeof main_bytes));
  ASSERT_TRUE(write_bytes(p_addon, addon_bytes, sizeof addon_bytes));
  ASSERT_TRUE(write_bytes(p_wrong, wrong_bytes, sizeof wrong_bytes));
  ASSERT_TRUE(write_bytes(p_big, big_bytes, sizeof big_bytes));
  ASSERT_TRUE(write_bytes(p_empty, NULL, 0));

  char main_sha1[41], addon_sha1[41];
  sha1_buf_hex(main_bytes, sizeof main_bytes, main_sha1);
  sha1_buf_hex(addon_bytes, sizeof addon_bytes, addon_sha1);

  /* Uppercase SHA-1 in metadata verifies case-insensitive matching. */
  char main_sha1_upper[41];
  memcpy(main_sha1_upper, main_sha1, sizeof main_sha1);
  for (int i = 0; i < 40; i++) {
    if (main_sha1_upper[i] >= 'a' && main_sha1_upper[i] <= 'f') main_sha1_upper[i] -= 32;
  }

  dp_copy_version main_vers[1] = {{"Sonic Advance (USA)", main_sha1_upper, "SONICADVANCE", "ASOE", sizeof main_bytes}};
  dp_copy_version addon_vers[1] = {{"Sonic Advance 2 (USA)", addon_sha1, "SONICADV2", "A2NE", sizeof addon_bytes}};
  dp_copy_slot slots[2] = {
    {"main", "Sonic Advance", DP_COPY_CARTRIDGE, 1, ".gba", 32u, main_vers, 1u},
    {"sa2", "Sonic Advance 2", DP_COPY_CARTRIDGE, 0, ".gba", 32u, addon_vers, 1u},
  };
  dp_extra_desc extras[2] = {
    {"widescreen", "Widescreen", "Wider camera", NULL, 1},
    {"boost-mode", "Boost Mode", "Needs Sonic Advance 2", "sa2", 1},
  };
  dp_module_info info;
  memset(&info, 0, sizeof info);
  info.game_id = "sonic-advance";
  info.title = "Sonic Advance";
  info.console_id = "gba";
  info.console_name = "Game Boy Advance";
  info.copy_count = 2u;
  info.copies = slots;
  info.extra_count = 2u;
  info.extras = extras;

  /* 1. Verify rejections: wrong SHA-1, oversize, empty, folder, missing */
  dp_hash_result hr;
  char ver[256], err[256];
  ASSERT_TRUE(!dp_copies_verify_slot(&slots[0], p_wrong, &hr, ver, sizeof ver, err, sizeof err));
  ASSERT_TRUE(strstr(err, "did not match") != NULL);
  ASSERT_TRUE(!dp_copies_verify_slot(&slots[0], p_big, &hr, ver, sizeof ver, err, sizeof err));
  ASSERT_TRUE(strstr(err, "larger") != NULL);
  ASSERT_TRUE(!dp_copies_verify_slot(&slots[0], p_empty, &hr, ver, sizeof ver, err, sizeof err));
  ASSERT_TRUE(strstr(err, "empty") != NULL);
  ASSERT_TRUE(!dp_copies_verify_slot(&slots[0], dir, &hr, ver, sizeof ver, err, sizeof err));
  ASSERT_TRUE(strstr(err, "folder") != NULL);
  ASSERT_TRUE(dp_copies_verify_slot(&slots[0], p_main, &hr, ver, sizeof ver, err, sizeof err));
  ASSERT_TRUE(strcmp(ver, "Sonic Advance (USA)") == 0);

  /* 2. Multi-track .cue hashing and traversal rejection */
  const uint8_t tr1[8] = {10, 20, 30, 40, 50, 60, 70, 80};
  const uint8_t tr2[8] = {81, 82, 83, 84, 85, 86, 87, 88};
  uint8_t both_tr[16];
  memcpy(both_tr, tr1, 8);
  memcpy(both_tr + 8, tr2, 8);
  char both_sha1[41];
  sha1_buf_hex(both_tr, 16, both_sha1);
  ASSERT_TRUE(write_bytes(p_tr1, tr1, 8));
  ASSERT_TRUE(write_bytes(p_tr2, tr2, 8));
  const char *cue_txt = "FILE \"track1.bin\" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\nFILE \"track2.bin\" BINARY\n  TRACK 02 AUDIO\n    INDEX 01 00:00:00\n";
  ASSERT_TRUE(write_bytes(p_cue, (const uint8_t *)cue_txt, strlen(cue_txt)));
  ASSERT_TRUE(dp_hash_file_image(p_cue, 1, 64u, &hr, err, sizeof err));
  ASSERT_TRUE(strcmp(hr.sha1, both_sha1) == 0);
  ASSERT_TRUE(hr.size_bytes == 16u);
  ASSERT_TRUE(strcmp(hr.format, "cue") == 0);

  const char *bad_cue = "FILE \"../secret.bin\" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n";
  ASSERT_TRUE(write_bytes(p_badcue, (const uint8_t *)bad_cue, strlen(bad_cue)));
  ASSERT_TRUE(!dp_hash_file_image(p_badcue, 1, 0u, &hr, err, sizeof err));
  ASSERT_TRUE(strstr(err, "outside") != NULL);

  /* 3. Seed unrelated game entry in copies store and verify atomic preservation */
  dp_module_info other_info = info;
  other_info.game_id = "other-game";
  dp_copy_slot other_slot = {"main", "Other", DP_COPY_CARTRIDGE, 1, ".gba", 32u, NULL, 0u};
  other_info.copies = &other_slot;
  other_info.copy_count = 1u;
  other_info.extra_count = 0u;
  dp_copies_state other_st;
  dp_copies_init(&other_st, &other_info, p_store);
  const char *other_p = p_wrong;
  char note[256];
  ASSERT_TRUE(dp_copies_add_files(&other_st, &other_p, 1, "main", 1, note, sizeof note) == 1);

  /* 4. Out-of-order auto-match + missing-optional disabled-extras reporting */
  dp_copies_state st;
  dp_copies_init(&st, &info, p_store);
  ASSERT_TRUE(!dp_copies_ready(&st));
  ASSERT_TRUE(dp_copies_extra_available(&st, 0u) == 1);
  ASSERT_TRUE(dp_copies_extra_available(&st, 1u) == 0);
  ASSERT_TRUE(!dp_copies_set_extra(&st, "boost-mode", 1, err, sizeof err));
  ASSERT_TRUE(strstr(err, "Sonic Advance 2") != NULL);
  char disabled[256];
  dp_copies_disabled_extras_summary(&st, NULL, disabled, sizeof disabled);
  ASSERT_TRUE(strcmp(disabled, "Boost Mode") == 0);

  /* Single file belonging to optional slot dropped onto main routes automatically */
  const char *single_addon[1] = {p_addon};
  ASSERT_TRUE(dp_copies_add_files(&st, single_addon, 1, "main", 0, note, sizeof note) == 1);
  ASSERT_TRUE(!st.slots[0].ready && st.slots[1].ready);
  ASSERT_TRUE(strstr(note, "Sonic Advance 2") != NULL);
  ASSERT_TRUE(dp_copies_extra_available(&st, 1u) == 1);
  dp_copies_disabled_extras_summary(&st, NULL, disabled, sizeof disabled);
  ASSERT_TRUE(disabled[0] == '\0');

  /* Remove optional slot -> Boost Mode forced off and disabled summary restored */
  ASSERT_TRUE(dp_copies_remove_slot(&st, "sa2", 0, note, sizeof note));
  ASSERT_TRUE(strstr(note, "Boost Mode") != NULL);
  ASSERT_TRUE(dp_copies_extra_available(&st, 1u) == 0);
  ASSERT_TRUE(st.extra_enabled[1] == 0u);

  /* Batch drop reversed order [sa2, main] -> both matched & persisted atomically */
  const char *batch[2] = {p_addon, p_main};
  ASSERT_TRUE(dp_copies_add_files(&st, batch, 2, NULL, 1, note, sizeof note) == 2);
  ASSERT_TRUE(dp_copies_ready(&st));
  ASSERT_TRUE(strcmp(st.slots[0].path, p_main) == 0);
  ASSERT_TRUE(strcmp(st.slots[1].path, p_addon) == 0);
  FILE *chk_tmp = fopen(p_tmp, "rb");
  ASSERT_TRUE(chk_tmp == NULL);

  /* Reload from store into fresh state -> both ready */
  dp_copies_state reloaded;
  dp_copies_init(&reloaded, &info, p_store);
  ASSERT_TRUE(dp_copies_load_remembered(&reloaded, err, sizeof err));
  ASSERT_TRUE(dp_copies_ready(&reloaded));
  ASSERT_TRUE(reloaded.slots[1].ready && reloaded.slots[1].saved);

  /* Deleting optional file gracefully marks slot missing while main remains ready */
  ASSERT_TRUE(remove(p_addon) == 0);
  dp_copies_state moved_st;
  dp_copies_init(&moved_st, &info, p_store);
  ASSERT_TRUE(dp_copies_load_remembered(&moved_st, err, sizeof err));
  ASSERT_TRUE(dp_copies_ready(&moved_st));
  ASSERT_TRUE(moved_st.slots[0].ready && !moved_st.slots[1].ready && moved_st.slots[1].missing_saved);
  dp_copies_disabled_extras_summary(&moved_st, "sa2", disabled, sizeof disabled);
  ASSERT_TRUE(strcmp(disabled, "Boost Mode") == 0);

  /* Forget clears sonic-advance while leaving other-game intact */
  ASSERT_TRUE(dp_copies_forget_all(&moved_st, err, sizeof err));
  dp_copies_state after_forget;
  dp_copies_init(&after_forget, &info, p_store);
  ASSERT_TRUE(dp_copies_load_remembered(&after_forget, err, sizeof err));
  ASSERT_TRUE(!after_forget.slots[0].ready);

  dp_copies_state other_reload;
  dp_copies_init(&other_reload, &other_info, p_store);
  ASSERT_TRUE(dp_copies_load_remembered(&other_reload, err, sizeof err));
  ASSERT_TRUE(other_reload.slots[0].ready);

  /* 5. Pixel-font setup UI rendering & keyboard navigation check */
  dp_setup_ui *ui = (dp_setup_ui *)malloc(sizeof *ui);
  ASSERT_TRUE(ui != NULL);
  dp_setup_ui_init(ui, &after_forget);
  dp_frame f1, f2;
  dp_setup_ui_render(ui, &after_forget, 0, &f1);
  ASSERT_TRUE(f1.width == DP_SETUP_WIDTH && f1.height == DP_SETUP_HEIGHT);
  uint32_t hash1 = 0;
  for (int i = 0; i < f1.width * f1.height; i++) hash1 = hash1 * 131u + f1.pixels[i];

  int pick = -1;
  ASSERT_TRUE(dp_setup_ui_step_input(ui, &after_forget, DP_UI_PLAY, -1, -1, 0, &pick) == DP_SETUP_ACT_NONE);
  const char *one_main = p_main;
  ASSERT_TRUE(dp_copies_add_files(&after_forget, &one_main, 1, "main", 0, note, sizeof note) == 1);
  dp_setup_ui_render(ui, &after_forget, 0, &f2);
  uint32_t hash2 = 0;
  for (int i = 0; i < f2.width * f2.height; i++) hash2 = hash2 * 131u + f2.pixels[i];
  ASSERT_TRUE(hash1 != hash2);
  ASSERT_TRUE(dp_setup_ui_step_input(ui, &after_forget, DP_UI_PLAY, -1, -1, 0, &pick) == DP_SETUP_ACT_PLAY);
  free(ui);

  printf("copies tests passed\n");
  return 0;
}

int main(int argc, char **argv) {
  if (argc == 3 && strcmp(argv[1], "--hash-disc") == 0) {
    dp_hash_result hr;
    char err[256];
    if (!dp_hash_file_image(argv[2], 1, 0u, &hr, err, sizeof err)) {
      fprintf(stderr, "%s\n", err);
      return 1;
    }
    printf("%s %llu %s\n", hr.sha1, (unsigned long long)hr.size_bytes, hr.format);
    return 0;
  }
  if (argc >= 3 && strcmp(argv[1], "--self-test") == 0) {
    return run_self_tests(argv[2]);
  }
  fprintf(stderr, "Usage: %s --self-test <dir> | --hash-disc <path>\n", argv[0]);
  return 2;
}
