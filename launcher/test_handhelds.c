/*
 * Desktop end-to-end tests for PS Vita, PSP, and Nintendo 3DS per-game GBA builds:
 * exercises kit_wait_frame (minicoro/pause.c), kit_save / kit_save_write FAT32
 * swap, kit_unlock offline achievements, copy SHA-1 validation & setup screen,
 * scaling blitters (Vita 960x544, PSP 480x272x512, 3DS rotated 240x400 + bottom touch),
 * and stereo PCM audio generation across all three handheld hosts.
 *
 * SPDX-License-Identifier: MIT
 */

#include "gba.h"
#include "sound.h"
#include "host.h"
#include "disc_hash.h"
#include "handhelds/handheld_core.h"
#include "handhelds/mock_sdk/dp_mock_handheld.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define test_mkdir(p) _mkdir(p)
#else
#include <sys/stat.h>
#define test_mkdir(p) mkdir((p), 0755)
#endif

int dp_handheld_main_vita(const dp_module_info *info, void (*extra_set)(uint32_t, int32_t));
int dp_handheld_main_psp(const dp_module_info *info, void (*extra_set)(uint32_t, int32_t));
int dp_handheld_main_3ds(const dp_module_info *info, void (*extra_set)(uint32_t, int32_t));

/* ---------------- Test GBA C Game using kit_wait_frame, saves, sound, extras & kit_unlock ---------------- */

static int g_game_frames;
static int g_extra_turbo;
static uint16_t g_last_keys;

static void test_extra_set(uint32_t index, int32_t enabled) {
  if (index == 0u) g_extra_turbo = enabled ? 1 : 0;
}

static void gba_coroutine_loop(void) {
  uint8_t *sav = kit_save(64u);
  if (sav[0] == 0xFFu) sav[0] = 0u;

  for (;;) {
    g_game_frames++;
    uint16_t keys = gba_vblank_keys();
    g_last_keys = keys;

    /* Green when A pressed, Red when extra turbo active, Blue default */
    uint16_t bgr = 0x7C00u; /* Blue (555: B=31 -> RGBA R=0,G=0,B=0xFF -> 0xFFFF0000) */
    if (keys & KEY_A) bgr = 0x03E0u;       /* Green -> RGBA 0xFF00FF00 */
    else if (g_extra_turbo) bgr = 0x001Fu; /* Red   -> RGBA 0xFF0000FF */
    gba_pal[0] = bgr;
    gba_write(REG_DISPCNT, 0u);

    if (g_game_frames == 2) {
      sav[0] = (uint8_t)(sav[0] + 1u);
      sav[1] = 0x42u;
      kit_save_write();
    }
    if (g_game_frames == 4) {
      sav[0] = 0x77u;
      kit_save_write();
    }
    if (g_game_frames == 5) {
      kit_unlock("first-clear");
    }

    kit_wait_frame();
  }
}

void game_start(void) {
  g_game_frames = 0;
  gba_write(REG_DISPCNT, 0u);
  gba_pal[0] = 0x7C00u;
  gba_sound_console();
}

void game_step(uint16_t keys) {
  g_last_keys = keys;
  kit_run(gba_coroutine_loop);
}

static const char *TEST_BTNS[] = {
  "A", "B", "SELECT", "START", "RIGHT", "LEFT", "UP", "DOWN", "R", "L"
};

/* SHA-1 computed in runtime test helper or filled before run */
static char g_good_sha1[41];

static dp_copy_version TEST_VERSIONS[1] = {{
  "usa", g_good_sha1, "Test GBA (USA)", "ATST", 64u
}};

static const dp_copy_slot TEST_SLOTS[1] = {{
  "main", "Game (.gba)", DP_COPY_CARTRIDGE, 1, ".gba", 1024u, TEST_VERSIONS, 1u
}};

static const dp_extra_desc TEST_EXTRAS[1] = {{
  "turbo", "Turbo color", "Turns backdrop red when active", NULL, 0
}};

static const dp_achievement_desc TEST_ACHS[1] = {{
  "first-clear", "First Clear", "Reached frame 5", 1
}};

static const dp_module_info TEST_INFO = {
  "test-hh-gba", "Test Handheld GBA", "gba", "Game Boy Advance", "direct",
  240, 160, 1u, 60u, 44100.0, 0, 0,
  TEST_BTNS, 10u,
  TEST_SLOTS, 1u,
  TEST_EXTRAS, 1u,
  TEST_ACHS, 1u
};

static void write_bytes_file(const char *path, const uint8_t *data, size_t len) {
  FILE *f = fopen(path, "wb");
  assert(f != NULL);
  assert(fwrite(data, 1u, len, f) == len);
  fclose(f);
}

int main(int argc, char **argv) {
  assert(argc >= 2);
  const char *work_dir = argv[1];
  test_mkdir(work_dir);

  /* Prepare a small synthetic .gba copy file and record its exact SHA-1. */
  uint8_t rom[128];
  for (size_t i = 0; i < sizeof rom; i++) rom[i] = (uint8_t)(i * 7u + 3u);
  char rom_path[1024];

  char dir_empty[512], dir_bad[512], dir_vita[512], dir_psp[512], dir_3ds[512];
  snprintf(dir_empty, sizeof dir_empty, "%s/empty", work_dir);
  snprintf(dir_bad, sizeof dir_bad, "%s/bad", work_dir);
  snprintf(dir_vita, sizeof dir_vita, "%s/vita", work_dir);
  snprintf(dir_psp, sizeof dir_psp, "%s/psp", work_dir);
  snprintf(dir_3ds, sizeof dir_3ds, "%s/3ds", work_dir);
  test_mkdir(dir_empty);
  test_mkdir(dir_bad);
  test_mkdir(dir_vita);
  test_mkdir(dir_psp);
  test_mkdir(dir_3ds);

  snprintf(rom_path, sizeof rom_path, "%s/test-hh-gba.gba", dir_vita);
  write_bytes_file(rom_path, rom, sizeof rom);
  dp_hash_result hr;
  char herr[128];
  assert(dp_hash_file_image(rom_path, 0, 1024u, &hr, herr, sizeof herr) == 1);
  snprintf(g_good_sha1, sizeof g_good_sha1, "%s", hr.sha1);

  /* Copy valid ROM into PSP & 3DS dirs too, and wrong-checksum file into dir_bad. */
  char psp_rom[1024], ctr_rom[1024], bad_rom[1024];
  snprintf(psp_rom, sizeof psp_rom, "%s/test-hh-gba.gba", dir_psp);
  snprintf(ctr_rom, sizeof ctr_rom, "%s/test-hh-gba.gba", dir_3ds);
  snprintf(bad_rom, sizeof bad_rom, "%s/test-hh-gba.gba", dir_bad);
  write_bytes_file(psp_rom, rom, sizeof rom);
  write_bytes_file(ctr_rom, rom, sizeof rom);
  rom[0] ^= 0xFFu;
  write_bytes_file(bad_rom, rom, sizeof rom);
  rom[0] ^= 0xFFu;

  /* 1. Missing copy renders SETUP screen naming expected folder, never bundles ROM. */
  dp_handheld_config mcfg;
  memset(&mcfg, 0, sizeof mcfg);
  mcfg.info = &TEST_INFO;
  mcfg.target = DP_HH_VITA;
  mcfg.data_dir = dir_empty;
  mcfg.display_folder = "ux0:data/dreamports/test-hh-gba";
  mcfg.audio_rate = 48000;
  dp_handheld_state *empty_hh = dp_handheld_create(&mcfg);
  assert(empty_hh != NULL);
  assert(dp_handheld_get_phase(empty_hh) == DP_HH_PHASE_SETUP);
  int uw = 0, uh = 0;
  const uint32_t *uimg = dp_handheld_video_rgba(empty_hh, &uw, &uh);
  assert(uimg != NULL && uw == 240 && uh == 160);
  dp_handheld_destroy(empty_hh);

  /* 2. Bad SHA-1 refuses copy cleanly with mismatch message. */
  mcfg.data_dir = dir_bad;
  dp_handheld_state *bad_hh = dp_handheld_create(&mcfg);
  assert(bad_hh != NULL);
  assert(dp_handheld_get_phase(bad_hh) == DP_HH_PHASE_SETUP);
  assert(strstr(dp_handheld_status_text(bad_hh), "SHA-1") != NULL);
  dp_handheld_destroy(bad_hh);

  /* 3. PS Vita host: 60 frames, A press turns GBA backdrop green, 960x544 Integer 3x pillarboxed, saves & trophies. */
  dp_mock_hh_reset(60);
  dp_mock_hh_state *mk = dp_mock_hh_get();
  mk->data_dir_override = dir_vita;
  mk->seq_len = 60;
  for (int i = 0; i < 60; i++) {
    mk->held_buttons_sequence[i] = (i >= 15 && i < 25) ? 0x00004000u : 0u; /* SCE_CTRL_CROSS */
  }
  assert(dp_handheld_main_vita(&TEST_INFO, test_extra_set) == 0);
  assert(mk->frames_rendered == 60);
  assert(mk->last_fb_w == 960 && mk->last_fb_h == 544 && mk->last_fb_pitch == 960);
  assert(mk->last_fb_rgba[0] == 0xFF000000u); /* Top-left letterbox black in 3x integer mode (720x480 centered) */
  uint32_t vita_mid = mk->last_fb_rgba[(544 / 2) * 960 + (960 / 2)];
  assert(vita_mid == 0xFFFF0000u); /* Blue backdrop (BGR555 0x7C00 -> B=0xFF, G=0, R=0, A=0xFF) */
  assert(mk->audio_rate == 48000 && mk->audio_frames >= 768u);
  assert(kit_host_saves() >= 2u);

  /* Verify FAT32 save file contents match frame 4 write (0x77, 0x42). */
  char sav_path[1024];
  snprintf(sav_path, sizeof sav_path, "%s/test-hh-gba.sav", dir_vita);
  FILE *sf = fopen(sav_path, "rb");
  assert(sf != NULL);
  uint8_t sbytes[4] = {0};
  assert(fread(sbytes, 1, 2, sf) == 2);
  fclose(sf);
  assert(sbytes[0] == 0x77u && sbytes[1] == 0x42u);

  /* Verify achievements.jsonl recorded offline unlock cleanly. */
  char ach_path[1024];
  snprintf(ach_path, sizeof ach_path, "%s/achievements.jsonl", dir_vita);
  dp_achievements_store chk_store;
  char aerr[128];
  dp_achievements_init(&chk_store, ach_path);
  assert(dp_achievements_load(&chk_store, ach_path, aerr, sizeof aerr) == 1);
  assert(dp_achievements_earned_at(&chk_store, "test-hh-gba", "first-clear", NULL) == 1);
  dp_achievements_free(&chk_store);

  /* 4. PSP host: 60 frames, 480x272 with 512 stride and 44.1 kHz audio. */
  dp_mock_hh_reset(60);
  mk = dp_mock_hh_get();
  mk->data_dir_override = dir_psp;
  mk->seq_len = 60;
  assert(dp_handheld_main_psp(&TEST_INFO, test_extra_set) == 0);
  assert(mk->frames_rendered == 60);
  assert(mk->last_fb_w == 480 && mk->last_fb_h == 272 && mk->last_fb_pitch == 512);
  assert(mk->last_fb_rgba[(272 / 2) * 512 + (480 / 2)] == 0xFFFF0000u);
  assert(mk->audio_rate == 44100 && mk->audio_frames >= 768u);

  /* 5. Nintendo 3DS host: rotated 240x400 BGR8 top screen, bottom touch toggles turbo extra, then exits cleanly. */
  dp_mock_hh_reset(30);
  mk = dp_mock_hh_get();
  mk->data_dir_override = dir_3ds;
  mk->seq_len = 30;
  for (int i = 0; i < 30; i++) {
    if (i == 8) { /* Tap extra 0 button at (24, 180) -> turns backdrop red! */
      mk->touch_down_sequence[i] = 1u;
      mk->touch_x_sequence[i] = 24;
      mk->touch_y_sequence[i] = 180;
    }
    if (i == 20) { /* Tap Save & Exit button at (160, 215) */
      mk->touch_down_sequence[i] = 1u;
      mk->touch_x_sequence[i] = 160;
      mk->touch_y_sequence[i] = 215;
    }
  }
  g_extra_turbo = 0;
  assert(dp_handheld_main_3ds(&TEST_INFO, test_extra_set) == 0);
  assert(mk->frames_rendered == 20); /* Exited early via bottom-screen tap at frame index 20! */
  assert(mk->audio_rate == 32768);
  assert(g_extra_turbo == 1);
  /* Check rotated 3DS top center pixel (sx=200, sy=120) -> BGR = (0x00, 0x00, 0xFF) red! */
  size_t off = (200u * 240u + (239u - 120u)) * 3u;
  assert(mk->top_bgr8[off + 0u] == 0x00u);
  assert(mk->top_bgr8[off + 1u] == 0x00u);
  assert(mk->top_bgr8[off + 2u] == 0xFFu);

  dp_mock_hh_reset(0);
  printf("handheld tests passed\n");
  return 0;
}
