/*
 * Standalone unit tests for Monocraft font rendering, pure-C11 VP8L WebP
 * decoding, web theme tokens, baked system icons, and UI primitives.
 * Zero SDL3 headers; MIT licensed.
 *
 * SPDX-License-Identifier: MIT
 */

#include "font.h"
#include "mark.h"
#include "media.h"
#include "theme.h"
#include "ui_draw.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void fail_msg(const char *msg) {
  fprintf(stderr, "FAIL: %s\n", msg);
  exit(1);
}

#define CHECK(cond, msg) do { if (!(cond)) fail_msg(msg); } while (0)

static uint64_t fnv1a64_rgba(const uint32_t *px, size_t count) {
  uint64_t h = 14695981039346656037ULL;
  for (size_t i = 0u; i < count; i++) {
    uint32_t c = px[i];
    for (int b = 0; b < 4; b++) {
      h ^= (uint64_t)((c >> (b * 8)) & 0xFFu);
      h *= 1099511628211ULL;
    }
  }
  return h;
}

static size_t count_diff(const uint32_t *fb, size_t n, uint32_t bg) {
  size_t c = 0u;
  for (size_t i = 0u; i < n; i++) {
    if (fb[i] != bg) c++;
  }
  return c;
}

static void fill_bg(uint32_t *fb, size_t n, uint32_t bg) {
  for (size_t i = 0u; i < n; i++) fb[i] = bg;
}

static void test_font_styles_and_layout(void) {
  const int W = 320, H = 160;
  size_t n = (size_t)W * (size_t)H;
  uint32_t *fb = (uint32_t *)malloc(n * sizeof(uint32_t));
  CHECK(fb != NULL, "alloc font fb");
  const uint32_t bg = 0xFFFFFFFFu;
  const uint32_t ink = 0xFF38170Au;

  for (int s = 0; s < (int)DP_FONT_STYLE_COUNT; s++) {
    dp_font_style st = (dp_font_style)s;
    int lh = dp_font_line_height(st);
    /* the smallest letters, a key's, are 11 pixels */
    CHECK(lh >= 11 && lh <= 32, "font line height sane");
    int w = dp_font_measure(st, "Sonic · 2× → ← …");
    CHECK(w > 40, "font measure positive");

    fill_bg(fb, n, bg);
    dp_font_draw(fb, W, H, 10, 10, st, ink, "Sonic · 2× → ← …");
    CHECK(count_diff(fb, n, bg) > 30u, "font draws visible glyph pixels");
  }

  /* Verify clipped drawing never overflows max_w horizontally. */
  fill_bg(fb, n, bg);
  dp_font_draw_clipped(fb, W, H, 10, 10, 80, DP_FONT_MD, ink,
                       "Super Long Dreamport Game Title That Must Truncate");
  int max_x = 0;
  for (int y = 0; y < H; y++) {
    for (int x = 0; x < W; x++) {
      if (fb[y * W + x] != bg && x > max_x) max_x = x;
    }
  }
  CHECK(max_x >= 30 && max_x <= 92, "clipped text stays within max_w");

  /* Verify word wrapping across multiple lines + max_lines truncation. */
  fill_bg(fb, n, bg);
  int used_h = dp_font_draw_wrapped(
    fb, W, H, 10, 10, 110, 2, 4, DP_FONT_MD, ink,
    "Enhanced port of the original game with extras\nand clean save support"
  );
  int expected_two = dp_font_line_height(DP_FONT_MD) * 2 + 4;
  CHECK(used_h == expected_two, "wrapped height matches 2 lines");
  CHECK(count_diff(fb, n, bg) > 40u, "wrapped text drew pixels");

  free(fb);
}

static void test_theme_and_ui_primitives(void) {
  const dp_theme_palette *light = dp_theme_palette_for(DP_THEME_MODE_LIGHT);
  const dp_theme_palette *dark = dp_theme_palette_for(DP_THEME_MODE_DARK);

  CHECK(light->hollow == 0xFFFFF7EEu, "light hollow #eef7ff");
  CHECK(light->page_glow == 0xFFFFEFDDu, "light page_glow #ddefff");
  CHECK(light->mk_b1 == 0xFFFFCB7Cu, "light mk_b1 #7ccbff");
  CHECK(dark->page_glow == 0xFFB83C1Au, "dark page_glow #1a3cb8");
  CHECK(dark->mk_b2 == 0xFFF08D4Fu, "dark mk_b2 #4f8df0");
  CHECK(light->glow_o > 0.6f && dark->glow_o < 0.4f, "glow_o tokens match CSS");

  const int W = 400, H = 260;
  size_t n = (size_t)W * (size_t)H;
  uint32_t *fb = (uint32_t *)malloc(n * sizeof(uint32_t));
  CHECK(fb != NULL, "alloc ui fb");

  /* Page radial glow cache build + hit + invalidation on theme change. */
  dp_ui_bg_cache cache;
  memset(&cache, 0, sizeof cache);
  dp_ui_draw_page_bg(fb, W, H, light, DP_THEME_MODE_LIGHT, &cache);
  CHECK(cache.valid == 1, "bg cache valid after first draw");
  CHECK(fb[W / 2] == light->page_glow, "top-center matches page_glow");
  CHECK(fb[(H - 1) * W + (W - 1)] != fb[W / 2], "light radial glow falls off");

  uint64_t h_light = fnv1a64_rgba(fb, n);
  memset(fb, 0, n * sizeof(uint32_t));
  dp_ui_draw_page_bg(fb, W, H, light, DP_THEME_MODE_LIGHT, &cache);
  CHECK(fnv1a64_rgba(fb, n) == h_light, "bg cache hit reproduces exact frame");

  dp_ui_draw_page_bg(fb, W, H, dark, DP_THEME_MODE_DARK, &cache);
  CHECK(fb[W / 2] != light->page_glow, "bg cache updates on theme change");
  dp_ui_bg_cache_free(&cache);

  /* Signature 2px notched box: corners MUST remain untouched! */
  const uint32_t bg = 0xFF102030u;
  const uint32_t fill = 0xFF405060u;
  const uint32_t border = 0xFF708090u;
  fill_bg(fb, n, bg);
  dp_ui_draw_notched_box(fb, W, H, 50, 50, 40, 20, fill, border, 2);
  CHECK(fb[50 * W + 50] == fill, "notched box fill center");
  CHECK(fb[48 * W + 50] == border, "notched box top border");
  CHECK(fb[71 * W + 50] == border, "notched box bottom border");
  CHECK(fb[50 * W + 48] == border, "notched box left border");
  CHECK(fb[50 * W + 91] == border, "notched box right border");
  CHECK(fb[48 * W + 48] == bg, "notched box top-left corner left open");
  CHECK(fb[48 * W + 91] == bg, "notched box top-right corner left open");
  CHECK(fb[71 * W + 48] == bg, "notched box bottom-left corner left open");
  CHECK(fb[71 * W + 91] == bg, "notched box bottom-right corner left open");

  /* Keycap, switch (off vs on differs), and segmented control. */
  fill_bg(fb, n, light->page);
  int kw = dp_ui_draw_keycap(fb, W, H, 20, 20, "Enter", light, 0);
  CHECK(kw >= 24 && count_diff(fb, n, light->page) > 40u, "keycap renders cleanly");

  fill_bg(fb, n, light->page);
  dp_ui_draw_switch(fb, W, H, 20, 20, 0, light);
  uint64_t sw_off = fnv1a64_rgba(fb, n);
  fill_bg(fb, n, light->page);
  dp_ui_draw_switch(fb, W, H, 20, 20, 1, light);
  uint64_t sw_on = fnv1a64_rgba(fb, n);
  CHECK(sw_off != sw_on, "switch on/off visuals differ");

  const char *opts[3] = { "System", "Light", "Dark" };
  fill_bg(fb, n, dark->page);
  dp_ui_draw_seg(fb, W, H, 20, 60, 210, 32, opts, 3, 2, dark);
  CHECK(count_diff(fb, n, dark->page) > 200u, "segmented control renders");

  /* All pixel icons render non-zero pixels. */
  for (int id = 0; id < (int)DP_ICON_COUNT; id++) {
    int iw = 0, ih = 0;
    dp_ui_pixel_icon_size((dp_ui_icon_id)id, &iw, &ih);
    CHECK(iw > 0 && ih > 0, "pixel icon size positive");
    fill_bg(fb, n, bg);
    dp_ui_draw_pixel_icon(fb, W, H, 10, 10, 2, (dp_ui_icon_id)id, 0xFFFFFFFFu);
    CHECK(count_diff(fb, n, bg) > 0u, "pixel icon renders non-zero pixels");
  }

  /* Dreamports star (20x22 from public/images/star.png) and Start a Dreamport plus. */
  fill_bg(fb, n, bg);
  dp_ui_draw_star(fb, W, H, 10, 10, DP_UI_STAR_W, DP_UI_STAR_H, 255);
  CHECK(fb[10 * W + 10] == bg, "star corner stays clear");
  CHECK(fb[10 * W + 19] == 0xFF0A0A0Au, "star outline pixel matches star.png");
  CHECK(fb[17 * W + 19] == 0xFF00B8F5u, "star yellow pixel matches star.png");
  CHECK(fb[18 * W + 11] == 0xFFFFFFFFu, "star white highlight matches star.png");
  CHECK(fb[19 * W + 11] == 0xFF007CB4u, "star shade pixel matches star.png");
  fill_bg(fb, n, bg);
  dp_ui_draw_star(fb, W, H, 10, 10, 82, 90, 140);
  CHECK(count_diff(fb, n, bg) > 1500u, "scaled translucent star draws");

  fill_bg(fb, n, bg);
  dp_ui_draw_start_plus(fb, W, H, 20, 20, 32, 0xFFAA5511u);
  CHECK(fb[20 * W + 20] == bg && fb[51 * W + 51] == bg, "start plus corners stay clear");
  CHECK(fb[36 * W + 36] == 0xFFAA5511u, "start plus center filled");

  /* Input-mode button hints: keyboard keycaps, controller circles/icons, and hidden on touch. */
  CHECK(dp_ui_hint_width(DP_HINT_BACK, DP_UI_INPUT_KEYS) == 34, "Esc key hint width");
  CHECK(dp_ui_hint_width(DP_HINT_ACTIVATE, DP_UI_INPUT_KEYS) == 49, "Enter key hint width");
  CHECK(dp_ui_hint_width(DP_HINT_BACK, DP_UI_INPUT_PAD) == 20, "round B pad hint width");
  CHECK(dp_ui_hint_width(DP_HINT_ACTIVATE, DP_UI_INPUT_PAD) == 20, "round A pad hint width");
  CHECK(dp_ui_hint_width(DP_HINT_SOUND, DP_UI_INPUT_PAD) == 20, "round RS pad hint width");
  CHECK(dp_ui_hint_width(DP_HINT_ABOUT, DP_UI_INPUT_PAD) == 20, "round Y pad hint width");
  CHECK(dp_ui_hint_width(DP_HINT_PROFILE, DP_UI_INPUT_PAD) == 20, "round X pad hint width");
  CHECK(dp_ui_hint_width(DP_HINT_SETTINGS, DP_UI_INPUT_PAD) == 24, "menu icon pad hint width");
  CHECK(dp_ui_hint_width(DP_HINT_SEARCH, DP_UI_INPUT_PAD) == 24, "select icon pad hint width");
  CHECK(dp_ui_hint_width(DP_HINT_GET, DP_UI_INPUT_PAD) == 0, "native-only Get hides hint in pad mode");
  CHECK(dp_ui_hint_width(DP_HINT_BACK, DP_UI_INPUT_TOUCH) == 0, "touch hides button hints");
  CHECK(dp_ui_corner_width_for(DP_HINT_BACK, DP_UI_INPUT_KEYS) == 73, "Back corner width with Esc");
  CHECK(dp_ui_corner_width_for(DP_HINT_BACK, DP_UI_INPUT_PAD) == 59, "Back corner width with round B");
  CHECK(dp_ui_corner_width_for(DP_HINT_BACK, DP_UI_INPUT_TOUCH) == 39, "Back corner width on touch");

  fill_bg(fb, n, light->page);
  CHECK(dp_ui_draw_hint(fb, W, H, 10, 10, 20, DP_HINT_BACK, DP_UI_INPUT_PAD, light, 0) == 20, "draw round B");
  CHECK(fb[10 * W + 10] == light->page, "round pad button corner clipped open");
  CHECK(fb[10 * W + 16] == light->chip, "round pad button top edge filled");
  uint64_t pad_b_hash = fnv1a64_rgba(fb, n);
  fill_bg(fb, n, light->page);
  CHECK(dp_ui_draw_hint(fb, W, H, 10, 10, 22, DP_HINT_BACK, DP_UI_INPUT_KEYS, light, 0) == 34, "draw Esc key");
  CHECK(fnv1a64_rgba(fb, n) != pad_b_hash, "keys and pad hints differ visually");
  fill_bg(fb, n, light->page);
  CHECK(dp_ui_draw_hint(fb, W, H, 10, 10, 22, DP_HINT_SETTINGS, DP_UI_INPUT_PAD, light, 0) == 24, "draw Menu pad hint");
  CHECK(count_diff(fb, n, light->page) > 100u, "Menu pad hint draws box and icon");
  fill_bg(fb, n, light->page);
  CHECK(dp_ui_draw_hint(fb, W, H, 10, 10, 22, DP_HINT_BACK, DP_UI_INPUT_TOUCH, light, 0) == 0, "touch draws no hint");
  CHECK(count_diff(fb, n, light->page) == 0u, "touch hint writes zero pixels");

  /* All 12 baked console system icons render gradient ink at 22px and 96px. */
  static const char *const CONSOLES[12] = {
    "nes", "snes", "gb", "gbc", "gba", "nds",
    "md", "n64", "gamecube", "ps1", "ps2", "psp"
  };
  CHECK(!dp_ui_has_system_icon("atari2600"), "unknown console has no icon");
  CHECK(!dp_ui_draw_system_icon(fb, W, H, 0, 0, 22, "atari2600", light), "unknown draw returns 0");
  for (int i = 0; i < 12; i++) {
    CHECK(dp_ui_has_system_icon(CONSOLES[i]), "known console has baked icon");
    fill_bg(fb, n, dark->page);
    CHECK(dp_ui_draw_system_icon(fb, W, H, 16, 16, 22, CONSOLES[i], dark), "draw 22px system icon");
    CHECK(count_diff(fb, n, dark->page) > 20u, "22px system icon non-empty");
    fill_bg(fb, n, light->page);
    CHECK(dp_ui_draw_system_icon(fb, W, H, 16, 16, 96, CONSOLES[i], light), "draw 96px system icon");
    CHECK(count_diff(fb, n, light->page) > 200u, "96px system icon non-empty");
  }

  /* A system's drawing takes the picked logo colour's blues, as `.sys-icon` does on the site (#2549). */
  {
    dp_theme_palette deep_l = *light;
    dp_theme_palette deep_d = *dark;
    dp_theme_palette lagoon = *light;
    dp_mark_tint_palette(&deep_l, DP_LOGO_COLOUR_DEEP, DP_THEME_MODE_LIGHT);
    dp_mark_tint_palette(&deep_d, DP_LOGO_COLOUR_DEEP, DP_THEME_MODE_DARK);
    dp_mark_tint_palette(&lagoon, DP_LOGO_COLOUR_LAGOON, DP_THEME_MODE_LIGHT);
    CHECK(deep_l.mk_b1 == light->mk_b1 && deep_l.mk_b2 == light->mk_b2 && deep_l.mk_b3 == light->mk_b3,
          "Deep keeps the light theme's blues");
    CHECK(deep_d.mk_b1 == dark->mk_b1 && deep_d.mk_b2 == dark->mk_b2 && deep_d.mk_b3 == dark->mk_b3,
          "Deep keeps the dark theme's blues");
    CHECK(lagoon.mk_b2 != light->mk_b2, "Lagoon has blues of its own");
    uint32_t *deep_fb = (uint32_t *)malloc(n * sizeof(uint32_t));
    CHECK(deep_fb != NULL, "second buffer");
    if (deep_fb) {
      fill_bg(deep_fb, n, light->page);
      CHECK(dp_ui_draw_system_icon(deep_fb, W, H, 16, 16, 96, "gba", &deep_l), "draw Deep system icon");
      fill_bg(fb, n, light->page);
      CHECK(dp_ui_draw_system_icon(fb, W, H, 16, 16, 96, "gba", &lagoon), "draw Lagoon system icon");
      size_t differ = 0u;
      for (size_t i = 0u; i < n; i++) differ += fb[i] != deep_fb[i];
      CHECK(differ > 200u, "Lagoon's system drawing differs from Deep's");
      free(deep_fb);
    }
  }

  free(fb);
}

static void test_webp_rejections_and_preview(const char *media_dir) {
  dp_media_frame f;
  char err[128];

  /* Empty, truncated, lossy VP8, bad version, oversized dimensions must all fail cleanly. */
  CHECK(!dp_media_decode_webp_lossless(NULL, 0u, &f, err, sizeof err), "reject NULL webp");

  const uint8_t not_webp[] = "NOTARIFFWEBP123456789012";
  CHECK(!dp_media_decode_webp_lossless(not_webp, sizeof not_webp - 1u, &f, err, sizeof err), "reject non-RIFF");

  const uint8_t lossy_hdr[24] = {
    'R','I','F','F', 16,0,0,0, 'W','E','B','P',
    'V','P','8',' ', 4,0,0,0, 0x10,0,0,0
  };
  CHECK(!dp_media_decode_webp_lossless(lossy_hdr, sizeof lossy_hdr, &f, err, sizeof err), "reject lossy VP8");

  const uint8_t bad_sig[26] = {
    'R','I','F','F', 18,0,0,0, 'W','E','B','P',
    'V','P','8','L', 6,0,0,0, 0x00, 0,0,0,0, 0
  };
  CHECK(!dp_media_decode_webp_lossless(bad_sig, sizeof bad_sig, &f, err, sizeof err), "reject bad VP8L sig");

  const uint8_t trunc_hdr[25] = {
    'R','I','F','F', 17,0,0,0, 'W','E','B','P',
    'V','P','8','L', 5,0,0,0, 0x2F, 0,0,0,0
  };
  CHECK(!dp_media_decode_webp_lossless(trunc_hdr, sizeof trunc_hdr, &f, err, sizeof err), "reject truncated VP8L");

  const uint8_t bad_ver[28] = {
    'R','I','F','F', 20,0,0,0, 'W','E','B','P',
    'V','P','8','L', 8,0,0,0, 0x2F, 0,0,0,0x20, 0,0,0
  };
  CHECK(!dp_media_decode_webp_lossless(bad_ver, sizeof bad_ver, &f, err, sizeof err), "reject VP8L version != 0");

  static const char *const STILLS[11] = {
    "crash-bandicoot-purple-dreamport-still.webp",
    "ghosts-n-goblins-dreamport-still.webp",
    "sonic-advance-2-dreamport-still.webp",
    "sonic-advance-3-dreamport-still.webp",
    "sonic-advance-dreamport-still.webp",
    "sonic-battle-dreamport-still.webp",
    "sonic-boost-mode-still.webp",
    "sonic-rush-boost-still.webp",
    "sonic-tricks-still.webp",
    "sonic-widescreen-still.webp",
    "the-sims-dreamport-still.webp"
  };

  if (media_dir && media_dir[0]) {
    char path[2048];
    for (int i = 0; i < 11; i++) {
      snprintf(path, sizeof path, "%s/%s", media_dir, STILLS[i]);
      memset(&f, 0, sizeof f);
      CHECK(dp_media_load_image_file(path, &f, err, sizeof err), err);
      CHECK(f.width > 0 && f.height > 0 && f.pixels != NULL, "decoded still valid");
      uint64_t h = fnv1a64_rgba(f.pixels, (size_t)f.width * (size_t)f.height);
      printf("WEBP %s %d %d %016" PRIx64 "\n", STILLS[i], f.width, f.height, h);
      dp_media_frame_free(&f);
    }

    /* dp_media_load_preview prioritizes WebP stills cleanly when pointed at media_dir. */
    dp_media_clip clip;
    CHECK(dp_media_load_preview("sonic-advance", NULL, NULL, media_dir, &clip), "load sonic-advance preview");
    CHECK(clip.frame_count == 1u && clip.frames[0].width > 0, "preview still loaded");
    dp_media_clip_free(&clip);
  }
}

/*
 * The main screen's sizes keep a letter's width to a part of a pixel, so a line is as long as the site's rule
 * makes it (a letter is two thirds of its size wide), and the four sizes every screen began with stay whole.
 */
static void test_font_widths_to_a_part_of_a_pixel(void) {
  CHECK(dp_font_measure(DP_FONT_SM, "0") == 8, "12px keeps its whole letter");
  CHECK(dp_font_measure(DP_FONT_MD, "0") == 9, "14px keeps its whole letter");
  CHECK(dp_font_measure(DP_FONT_MD, "0000000000") == 90, "ten whole letters are ten times one");
  CHECK(dp_font_ch(DP_FONT_13_5) == 9.0, "a 13.5px letter is 9 wide");
  CHECK(dp_font_ch(DP_FONT_12_BOLD) == 8.0, "a bold 12px letter is 8 wide");
  double ch11 = dp_font_ch(DP_FONT_11);
  CHECK(ch11 > 7.3 && ch11 < 7.36, "an 11px letter is 7 and a third wide");
  double ch14 = dp_font_ch(DP_FONT_14);
  CHECK(ch14 > 9.3 && ch14 < 9.36, "a 14px letter is 9 and a third wide");
  /* three letters of 9 and a third come to 28, where three whole letters of 9 come to 27 */
  CHECK(dp_font_measure(DP_FONT_14, "000") == 28, "a line's length adds the parts of a pixel up");
  CHECK(dp_font_measure(DP_FONT_14_BOLD, "000") == 28, "the bold 14px letter is as wide");
  CHECK(dp_font_measure(DP_FONT_11, "Enter") == 37, "Enter on a key is 37 wide");
  CHECK(dp_font_measure(DP_FONT_11_5, "000") == 23, "three 11.5px letters are 23 wide");

  /* an icon drawn to fit: the site's 9 by 9 drawings at 15, each square 1 or 2 pixels, none past the box */
  enum { W = 40, H = 40 };
  static uint32_t fb[W * H];
  const uint32_t bg = 0xFF000000u;
  for (int id = 0; id < (int)DP_ICON_COUNT; id++) {
    int iw = 0, ih = 0;
    dp_ui_pixel_icon_size((dp_ui_icon_id)id, &iw, &ih);
    fill_bg(fb, (size_t)(W * H), bg);
    dp_ui_draw_pixel_icon_fit(fb, W, H, 10, 10, 15, 15, (dp_ui_icon_id)id, 0xFFFFFFFFu);
    size_t in = 0u, out = 0u;
    int max_x = -1, max_y = -1;
    for (int y = 0; y < H; y++) {
      for (int x = 0; x < W; x++) {
        if (fb[y * W + x] == bg) continue;
        if (x >= 10 && x < 25 && y >= 10 && y < 25) in++;
        else out++;
        if (x > max_x) max_x = x;
        if (y > max_y) max_y = y;
      }
    }
    CHECK(in > 0u && out == 0u, "a fitted icon draws inside its box only");
    CHECK(max_x == 24 || max_y == 24, "a fitted icon reaches its box's far edge");

    /* at a whole multiple, fitting is the old drawing */
    static uint32_t a[W * H], b[W * H];
    fill_bg(a, (size_t)(W * H), bg);
    fill_bg(b, (size_t)(W * H), bg);
    dp_ui_draw_pixel_icon(a, W, H, 4, 4, 2, (dp_ui_icon_id)id, 0xFFFFFFFFu);
    dp_ui_draw_pixel_icon_fit(b, W, H, 4, 4, iw * 2, ih * 2, (dp_ui_icon_id)id, 0xFFFFFFFFu);
    CHECK(memcmp(a, b, sizeof a) == 0, "fitting at twice the size is drawing at scale 2");
  }
}

/*
 * A corner button's colour fades to the hover colour and back over 0.15 s, and a switch's knob crosses in four steps
 * over 0.12 s, at once with Calm motion, as the site's .corner and .switch-knob do; drawn without the clock running,
 * or after being out of sight, each shows as it is.
 */
static int channel_gap(uint32_t a, uint32_t b) {
  int sum = 0;
  for (int sh = 0; sh < 24; sh += 8) {
    int d = (int)((a >> sh) & 0xFFu) - (int)((b >> sh) & 0xFFu);
    sum += d < 0 ? -d : d;
  }
  return sum;
}

static void test_corner_and_switch_motion(void) {
  const dp_theme_palette *pal = dp_theme_palette_for(DP_THEME_MODE_LIGHT);
  enum { W = 120, H = 80 };
  static uint32_t fb[W * H];
  const size_t n = (size_t)(W * H);
  /* inside the corner's frame, clear of its key and icon */
  const int spot = 25 * W + 25;
#define CORNER(hov) dp_ui_draw_corner_for(fb, W, H, 20, 20, 60, 38, DP_HINT_SETTINGS, DP_UI_INPUT_KEYS, DP_ICON_SETTINGS, \
                                          pal->ink, (hov), pal->line, pal)
#define SWITCH(x, on) dp_ui_draw_switch(fb, W, H, (x), 10, (on), pal)

  /* before the clock first runs: at rest, as every picture the tests above hash */
  fill_bg(fb, n, pal->page);
  CORNER(0);
  const uint32_t paper = fb[spot];
  fill_bg(fb, n, pal->page);
  CORNER(1);
  const uint32_t lit = fb[spot];
  CHECK(paper == pal->paper && lit == pal->hover, "a corner at rest is paper, and hover colour under the pointer");
  fill_bg(fb, n, pal->page);
  SWITCH(10, 0);
  const uint64_t sw_off = fnv1a64_rgba(fb, n);
  fill_bg(fb, n, pal->page);
  SWITCH(10, 1);
  const uint64_t sw_on = fnv1a64_rgba(fb, n);

  dp_ui_motion_tick(16u, 0);
  fill_bg(fb, n, pal->page);
  CORNER(0);
  CHECK(fb[spot] == paper, "a corner first seen shows as it is");

  /* the pointer comes: the colour moves from paper toward the hover colour each frame, there after 0.15 s */
  int last = 0, mid = 0;
  for (int f = 0; f < 12; f++) {
    dp_ui_motion_tick(16u, 0);
    fill_bg(fb, n, pal->page);
    CORNER(1);
    int gap = channel_gap(fb[spot], paper);
    CHECK(gap >= last, "a corner's colour never turns back while the pointer stays");
    if (fb[spot] != paper && fb[spot] != lit) mid++;
    last = gap;
  }
  CHECK(fb[spot] == lit, "a corner reaches the hover colour");
  CHECK(mid >= 6, "a corner passes through colours between the two");

  /* the pointer leaves halfway back in: it turns back from where it is, and gets home sooner */
  for (int f = 0; f < 3; f++) {
    dp_ui_motion_tick(16u, 0);
    fill_bg(fb, n, pal->page);
    CORNER(0);
  }
  CHECK(fb[spot] != paper && fb[spot] != lit, "a corner fading out is between the two");
  for (int f = 0; f < 3; f++) {
    dp_ui_motion_tick(16u, 0);
    fill_bg(fb, n, pal->page);
    CORNER(1);
  }
  uint32_t back = fb[spot];
  CHECK(back != paper && back != lit, "a corner turned back is between the two");
  for (int f = 0; f < 8; f++) {
    dp_ui_motion_tick(16u, 0);
    fill_bg(fb, n, pal->page);
    CORNER(1);
  }
  CHECK(fb[spot] == lit, "a corner turned back gets there");

  /* a switch turned on: four steps across, then at rest on */
  dp_ui_motion_tick(16u, 0);
  fill_bg(fb, n, pal->page);
  SWITCH(10, 0);
  uint64_t seen[8];
  int kinds = 0;
  for (int f = 0; f < 10; f++) {
    dp_ui_motion_tick(16u, 0);
    fill_bg(fb, n, pal->page);
    SWITCH(10, 1);
    uint64_t h = fnv1a64_rgba(fb, n);
    if (h == sw_on) break;
    CHECK(h != sw_off, "a switch on its way is not the switch off");
    int known = 0;
    for (int k = 0; k < kinds; k++) known |= seen[k] == h;
    if (!known && kinds < 8) seen[kinds++] = h;
  }
  CHECK(fnv1a64_rgba(fb, n) == sw_on, "a switch gets to on within 0.12 s and a frame");
  CHECK(kinds == 4, "a switch's knob crosses in four steps");

  /* out of sight for a while, then drawn in the other state: as it is at once */
  for (int f = 0; f < 4; f++) dp_ui_motion_tick(16u, 0);
  fill_bg(fb, n, pal->page);
  SWITCH(10, 0);
  CHECK(fnv1a64_rgba(fb, n) == sw_off, "a switch back in sight shows as it is");

  /* Calm motion: the knob is over at once, and the corner still fades */
  dp_ui_motion_tick(16u, 1);
  fill_bg(fb, n, pal->page);
  SWITCH(10, 1);
  CHECK(fnv1a64_rgba(fb, n) == sw_on, "with Calm motion a switch turns at once");
  dp_ui_motion_tick(16u, 1);
  fill_bg(fb, n, pal->page);
  CORNER(1);
  for (int f = 0; f < 2; f++) {
    dp_ui_motion_tick(16u, 1);
    fill_bg(fb, n, pal->page);
    CORNER(0);
  }
  CHECK(fb[spot] != paper && fb[spot] != lit, "with Calm motion a corner still fades");
#undef CORNER
#undef SWITCH
}

int main(int argc, char **argv) {
  const char *media_dir = argc > 1 ? argv[1] : NULL;
  test_font_styles_and_layout();
  test_font_widths_to_a_part_of_a_pixel();
  test_theme_and_ui_primitives();
  test_webp_rejections_and_preview(media_dir);
  test_corner_and_switch_motion();
  printf("ui primitives tests passed\n");
  return 0;
}
