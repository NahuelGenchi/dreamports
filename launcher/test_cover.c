/*
 * SPDX-License-Identifier: MIT
 *
 * The cover the host lays over a running game, and the game's half of each launch transition drawn through it:
 * a hidden window is opened, a game's frame presented under each layer, and what the window shows read back.
 */
#include "host/host.h"
#include "mark.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GW 64
#define GH 48
#define WW 320
#define WH 200

static int failures;
#define CHECK(cond, msg) do { if (!(cond)) { fprintf(stderr, "FAIL: %s (line %d)\n", msg, __LINE__); failures++; } } while (0)

static uint32_t rgb(uint32_t px) { return px & 0x00FFFFFFu; }
static uint32_t pack(uint8_t r, uint8_t g, uint8_t b) { return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16); }
static int near(uint32_t a, uint32_t b) {
  for (int s = 0; s < 24; s += 8) {
    int d = (int)((a >> s) & 0xFFu) - (int)((b >> s) & 0xFFu);
    if (d < -3 || d > 3) return 0;
  }
  return 1;
}

static uint32_t *shot;
static int shot_w, shot_h;
static uint32_t at(int x, int y) { return rgb(shot[(size_t)y * (size_t)shot_w + (size_t)x]); }

/* the window with the game's half of `kind` at `t` over the game */
static int show(dp_host *host, uint32_t *layer, const dp_media_frame *pic, dp_transition_kind kind, dp_fx_phase phase, float t) {
  dp_transition_layer(layer, WW, WH, pic, kind, phase, t);
  dp_frame cover = { layer, WW, WH, WW };
  free(shot);
  shot = NULL;
  return dp_host_set_cover(host, &cover) && dp_host_snapshot(host, &shot, &shot_w, &shot_h) && shot_w == WW && shot_h == WH;
}

int main(void) {
  const uint32_t GREEN = pack(0x20, 0xC0, 0x40), CLEAR = pack(0x10, 0x20, 0x30);
  const uint32_t NIGHT = pack(0x05, 0x0A, 0x24), SKY = pack(0x8F, 0xD1, 0xFF), BLUE = pack(0x1F, 0x5F, 0xD0);
  const uint32_t BEAM = pack(0xBF, 0xE6, 0xFF), RED = pack(0xFF, 0x00, 0x00);

  dp_host_config cfg;
  memset(&cfg, 0, sizeof cfg);
  cfg.title = "cover";
  cfg.screen_width = GW;
  cfg.screen_height = GH;
  cfg.window_scale = 1;
  cfg.sound_rate = 48000.0;
  cfg.headless = 1;
  cfg.headless_win_w = WW;
  cfg.headless_win_h = WH;
  cfg.clear_rgba = CLEAR | 0xFF000000u;
  char err[256];
  err[0] = '\0';
  dp_host *host = dp_host_open(&cfg, err, sizeof err);
  if (!host) {
    fprintf(stderr, "no host: %s\n", err);
    return 1;
  }

  static uint32_t game[GW * GH];
  for (int i = 0; i < GW * GH; i++) game[i] = GREEN | 0xFF000000u;
  dp_frame frame = { game, GW, GH, GW };
  CHECK(dp_host_present(host, &frame), "the game's frame is presented");
  uint32_t *layer = (uint32_t *)malloc((size_t)WW * WH * sizeof(uint32_t));
  CHECK(layer != NULL, "a layer the size of the window");
  if (!layer) return 1;

  /* the game is 64 by 48 in a window of 320 by 200: 266.7 by 200 in the middle, with bars of 26.7 beside it */
  CHECK(show(host, layer, NULL, DP_TRANSITION_FADE, DP_FX_REVEAL, 1.0f), "a clear cover is drawn and the window read");
  CHECK(near(at(160, 100), GREEN) && near(at(30, 5), GREEN) && near(at(289, 195), GREEN), "the game stands in the middle, as large as fits");
  CHECK(near(at(3, 100), CLEAR) && near(at(316, 100), CLEAR) && near(at(24, 100), CLEAR), "with the bars beside it");

  /* every transition starts all night over the game and its bars, and ends clear; quitting runs the other way */
  for (int k = 0; k < 4; k++) {
    if (k == DP_TRANSITION_DIVE) continue;
    CHECK(show(host, layer, NULL, (dp_transition_kind)k, DP_FX_REVEAL, 0.0f) && near(at(160, 30), NIGHT) && near(at(3, 3), NIGHT) && near(at(316, 196), NIGHT),
          "night is over the whole window as the game's half starts");
    CHECK(show(host, layer, NULL, (dp_transition_kind)k, DP_FX_REVEAL, 1.0f) && near(at(160, 30), GREEN) && near(at(3, 3), CLEAR),
          "and off it at the end");
    CHECK(show(host, layer, NULL, (dp_transition_kind)k, DP_FX_HIDE, 0.0f) && near(at(160, 30), GREEN) && near(at(3, 3), CLEAR),
          "quitting starts from the game whole");
    CHECK(show(host, layer, NULL, (dp_transition_kind)k, DP_FX_HIDE, 1.0f) && near(at(160, 30), NIGHT) && near(at(160, 100), NIGHT) && near(at(3, 3), NIGHT),
          "and ends all night");
  }

  /* the fade is half night half way */
  CHECK(show(host, layer, NULL, DP_TRANSITION_FADE, DP_FX_REVEAL, 0.5f), "the fade half way");
  CHECK(near(at(160, 100), pack(0x13, 0x65, 0x32)), "is the game and night in equal parts");

  /* Pixels: its squares come off the game from the near corner, and go back over it from the far one */
  CHECK(show(host, layer, NULL, DP_TRANSITION_PIXELS, DP_FX_REVEAL, 0.5f), "Pixels half way off");
  CHECK(near(at(40, 5), GREEN) && near(at(3, 3), CLEAR) && near(at(280, 195), NIGHT), "the near corner is clear and the far one still night");
  int only = 1;
  for (int i = 0; i < WW * WH; i++) {
    uint32_t c = rgb(shot[i]);
    if (!near(c, GREEN) && !near(c, CLEAR) && !near(c, NIGHT) && !near(c, SKY) && !near(c, BLUE)) only = 0;
  }
  CHECK(only, "and nothing shows but the game, its bars, night, blue and sky");
  CHECK(show(host, layer, NULL, DP_TRANSITION_PIXELS, DP_FX_HIDE, 0.5f), "Pixels half way back");
  CHECK(near(at(280, 195), NIGHT) && near(at(40, 5), GREEN), "the far corner goes to night first");

  /* Power: a dot, then a line of light across the window, then the game opens from it */
  CHECK(show(host, layer, NULL, DP_TRANSITION_POWER, DP_FX_REVEAL, 0.0f), "Power as it starts");
  CHECK(near(at(160, 30), NIGHT) && near(at(40, 100), NIGHT), "is night but for a dot in the middle");
  CHECK(show(host, layer, NULL, DP_TRANSITION_POWER, DP_FX_REVEAL, 0.3f), "Power when the line is whole");
  CHECK(near(at(160, 30), NIGHT) && near(at(160, 170), NIGHT), "night is over and under the line");
  CHECK(!near(at(5, 100), NIGHT) && !near(at(314, 100), NIGHT), "and the line reaches both sides");
  CHECK(show(host, layer, NULL, DP_TRANSITION_POWER, DP_FX_REVEAL, 0.05f) && near(at(160, 100), BEAM), "the beam is light at first");
  CHECK(show(host, layer, NULL, DP_TRANSITION_POWER, DP_FX_REVEAL, 0.45f), "Power opening");
  CHECK(near(at(160, 80), GREEN) && near(at(160, 120), GREEN) && near(at(160, 4), NIGHT) && near(at(160, 195), NIGHT), "the game shows from the middle outwards");
  CHECK(show(host, layer, NULL, DP_TRANSITION_POWER, DP_FX_HIDE, 0.62f), "Power closed to a line");
  CHECK(near(at(160, 30), NIGHT) && !near(at(5, 100), NIGHT), "night over and under a line across the window");

  /* Dive: the picture that flew to the middle fades off the game, and comes back over it with night */
  uint32_t red[8];
  for (int i = 0; i < 8; i++) red[i] = RED | 0xFF000000u;
  dp_media_frame pic = { red, 4, 2 };
  CHECK(show(host, layer, &pic, DP_TRANSITION_DIVE, DP_FX_REVEAL, 0.0f), "Dive as the game shows");
  CHECK(near(at(160, 100), RED) && near(at(2, 21), RED) && near(at(317, 178), RED), "the picture is whole, 320 by 160 in the middle");
  CHECK(near(at(160, 10), GREEN) && near(at(3, 10), CLEAR), "and the game shows beside it");
  CHECK(show(host, layer, &pic, DP_TRANSITION_DIVE, DP_FX_REVEAL, 1.0f) && near(at(160, 100), GREEN), "it has gone at the end");
  CHECK(show(host, layer, &pic, DP_TRANSITION_DIVE, DP_FX_HIDE, 1.0f), "Dive as the game is quit");
  CHECK(near(at(160, 100), RED) && near(at(160, 10), NIGHT) && near(at(3, 190), NIGHT), "the picture is back over night");
  CHECK(show(host, layer, NULL, DP_TRANSITION_DIVE, DP_FX_REVEAL, 0.5f) && near(at(160, 100), pack(0x13, 0x65, 0x32)), "Dive with no picture is the fade");

  /* the cover taken away, the game is presented as ever */
  CHECK(dp_host_set_cover(host, NULL) && dp_host_present_again(host), "the cover is taken away");

  free(shot);
  free(layer);
  dp_host_close(host);
  if (failures) {
    fprintf(stderr, "%d cover checks failed\n", failures);
    return 1;
  }
  printf("test_cover passed\n");
  return 0;
}
