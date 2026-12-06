/*
 * Dreamports light and dark palettes and theme resolution for the native
 * launcher. Derived directly from src/styles/global.css with zero SDL3 headers.
 *
 * SPDX-License-Identifier: MIT
 */

#include "theme.h"

#include <ctype.h>
#include <stddef.h>

#define RGBA_A(r, g, b, a) (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(r))
#define RGBA(r, g, b) RGBA_A((r), (g), (b), 255u)

/* Exact tokens from src/styles/global.css (:root Light). */
static const dp_theme_palette PALETTE_LIGHT = {
  /* page      */ RGBA(255, 255, 255), /* #ffffff */
  /* paper     */ RGBA(255, 255, 255), /* #ffffff */
  /* hover     */ RGBA(238, 247, 255), /* #eef7ff */
  /* line      */ RGBA(205, 227, 248), /* #cde3f8 */
  /* sky       */ RGBA(143, 209, 255), /* #8fd1ff */
  /* blue      */ RGBA(26, 79, 176),   /* #1a4fb0 */
  /* ink       */ RGBA(10, 23, 56),    /* #0a1738 */
  /* dim       */ RGBA(76, 87, 114),
  /* chip      */ RGBA(205, 227, 248), /* #cde3f8 */
  /* on_chip   */ RGBA(10, 23, 56),    /* #0a1738 */
  /* act       */ RGBA(26, 79, 176),   /* #1a4fb0 */
  /* on_act    */ RGBA(255, 255, 255), /* #ffffff */
  /* card      */ RGBA(255, 255, 255), /* #ffffff */
  /* card_dim  */ RGBA(238, 247, 255), /* #eef7ff */
  /* focus     */ RGBA(26, 79, 176),   /* #1a4fb0 */
  /* ok        */ RGBA(15, 118, 66),
  /* warn      */ RGBA(168, 72, 6),
  /* err       */ RGBA(185, 28, 28),
  /* listen_bg */ RGBA(143, 209, 255), /* #8fd1ff */
  /* listen_fg */ RGBA(10, 23, 56),    /* #0a1738 */
  /* faint     */ RGBA_A(10, 23, 56, 117), /* rgba(10, 23, 56, 0.46) */
  /* tint      */ RGBA_A(10, 23, 56, 26),  /* rgba(10, 23, 56, 0.10) */
  /* hollow    */ RGBA(238, 247, 255), /* #eef7ff */
  /* page_glow */ RGBA(221, 239, 255), /* #ddefff */
  /* mk_b1     */ RGBA(124, 203, 255), /* #7ccbff */
  /* mk_b2     */ RGBA(31, 95, 208),   /* #1f5fd0 */
  /* mk_b3     */ RGBA(10, 42, 102),   /* #0a2a66 */
  /* glow_o    */ 0.62f
};

/* Exact tokens from src/styles/global.css (:root[data-theme='dark']). */
static const dp_theme_palette PALETTE_DARK = {
  /* page      */ RGBA(5, 10, 36),     /* #050a24 */
  /* paper     */ RGBA(11, 18, 64),    /* #0b1240 */
  /* hover     */ RGBA(18, 27, 79),    /* #121b4f */
  /* line      */ RGBA(38, 58, 102),   /* #263a66 */
  /* sky       */ RGBA(143, 209, 255), /* #8fd1ff */
  /* blue      */ RGBA(122, 167, 255), /* #7aa7ff */
  /* ink       */ RGBA(238, 244, 255), /* #eef4ff */
  /* dim       */ RGBA(169, 184, 230), /* #a9b8e6 */
  /* chip      */ RGBA(31, 45, 99),    /* #1f2d63 */
  /* on_chip   */ RGBA(238, 244, 255), /* #eef4ff */
  /* act       */ RGBA(191, 230, 255), /* #bfe6ff */
  /* on_act    */ RGBA(10, 23, 56),    /* #0a1738 */
  /* card      */ RGBA(18, 27, 79),    /* #121b4f */
  /* card_dim  */ RGBA(11, 18, 64),    /* #0b1240 */
  /* focus     */ RGBA(122, 167, 255), /* #7aa7ff */
  /* ok        */ RGBA(56, 214, 138),
  /* warn      */ RGBA(255, 168, 96),
  /* err       */ RGBA(255, 126, 126),
  /* listen_bg */ RGBA(26, 79, 176),   /* #1a4fb0 */
  /* listen_fg */ RGBA(238, 244, 255), /* #eef4ff */
  /* faint     */ RGBA_A(169, 184, 230, 153), /* rgba(169, 184, 230, 0.60) */
  /* tint      */ RGBA_A(238, 244, 255, 31),  /* rgba(238, 244, 255, 0.12) */
  /* hollow    */ RGBA_A(127, 180, 255, 13),  /* rgba(127, 180, 255, 0.05) */
  /* page_glow */ RGBA(26, 60, 184),   /* #1a3cb8 */
  /* mk_b1     */ RGBA(181, 226, 255), /* #b5e2ff */
  /* mk_b2     */ RGBA(79, 141, 240),  /* #4f8df0 */
  /* mk_b3     */ RGBA(26, 79, 176),   /* #1a4fb0 */
  /* glow_o    */ 0.34f
};

static int eq_nocase(const char *a, const char *b) {
  if (!a || !b) return 0;
  while (*a && *b) {
    if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    a++;
    b++;
  }
  return *a == '\0' && *b == '\0';
}

dp_theme_pref dp_theme_pref_parse(const char *s, int *out_ok) {
  if (out_ok) *out_ok = 0;
  if (!s || !s[0]) return DP_THEME_SYSTEM;
  if (eq_nocase(s, "system")) {
    if (out_ok) *out_ok = 1;
    return DP_THEME_SYSTEM;
  }
  if (eq_nocase(s, "light")) {
    if (out_ok) *out_ok = 1;
    return DP_THEME_LIGHT;
  }
  if (eq_nocase(s, "dark")) {
    if (out_ok) *out_ok = 1;
    return DP_THEME_DARK;
  }
  return DP_THEME_SYSTEM;
}

const char *dp_theme_pref_id(dp_theme_pref pref) {
  switch (pref) {
    case DP_THEME_LIGHT: return "light";
    case DP_THEME_DARK: return "dark";
    case DP_THEME_SYSTEM:
    default: return "system";
  }
}

const char *dp_theme_pref_label(dp_theme_pref pref) {
  switch (pref) {
    case DP_THEME_LIGHT: return "Light";
    case DP_THEME_DARK: return "Dark";
    case DP_THEME_SYSTEM:
    default: return "System";
  }
}

dp_theme_pref dp_theme_pref_next(dp_theme_pref pref) {
  switch (pref) {
    case DP_THEME_SYSTEM: return DP_THEME_LIGHT;
    case DP_THEME_LIGHT: return DP_THEME_DARK;
    case DP_THEME_DARK:
    default: return DP_THEME_SYSTEM;
  }
}

dp_system_theme dp_system_theme_parse(const char *s, int *out_ok) {
  if (out_ok) *out_ok = 0;
  if (!s || !s[0]) return DP_SYSTEM_THEME_UNKNOWN;
  if (eq_nocase(s, "light")) {
    if (out_ok) *out_ok = 1;
    return DP_SYSTEM_THEME_LIGHT;
  }
  if (eq_nocase(s, "dark")) {
    if (out_ok) *out_ok = 1;
    return DP_SYSTEM_THEME_DARK;
  }
  if (eq_nocase(s, "unknown")) {
    if (out_ok) *out_ok = 1;
    return DP_SYSTEM_THEME_UNKNOWN;
  }
  return DP_SYSTEM_THEME_UNKNOWN;
}

dp_theme_mode dp_theme_resolve(dp_theme_pref pref, dp_system_theme sys_theme) {
  if (pref == DP_THEME_DARK) return DP_THEME_MODE_DARK;
  if (pref == DP_THEME_LIGHT) return DP_THEME_MODE_LIGHT;
  return sys_theme == DP_SYSTEM_THEME_DARK ? DP_THEME_MODE_DARK : DP_THEME_MODE_LIGHT;
}

const dp_theme_palette *dp_theme_palette_for(dp_theme_mode mode) {
  return mode == DP_THEME_MODE_DARK ? &PALETTE_DARK : &PALETTE_LIGHT;
}

void dp_theme_rgba_to_rgb(uint32_t rgba, uint8_t *r, uint8_t *g, uint8_t *b) {
  if (r) *r = (uint8_t)(rgba & 0xFFu);
  if (g) *g = (uint8_t)((rgba >> 8) & 0xFFu);
  if (b) *b = (uint8_t)((rgba >> 16) & 0xFFu);
}
