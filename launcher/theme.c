/*
 * Dreamports light and dark palettes and theme resolution for the native
 * launcher. Derived directly from src/styles/global.css with zero SDL3 headers.
 *
 * SPDX-License-Identifier: MIT
 */

#include "theme.h"
#include "tokens.h"

#include <ctype.h>
#include <stddef.h>

/* Exact tokens from launcher/tokens.h (master palette for native launcher and site CSS). */
static const dp_theme_palette PALETTE_LIGHT = {
  /* page      */ DP_TOK_RGBA(DP_TOK_LIGHT_PAGE),
  /* paper     */ DP_TOK_RGBA(DP_TOK_LIGHT_PAPER),
  /* hover     */ DP_TOK_RGBA(DP_TOK_LIGHT_HOVER),
  /* line      */ DP_TOK_RGBA(DP_TOK_LIGHT_LINE),
  /* sky       */ DP_TOK_RGBA(DP_TOK_LIGHT_SKY),
  /* blue      */ DP_TOK_RGBA(DP_TOK_LIGHT_BLUE),
  /* ink       */ DP_TOK_RGBA(DP_TOK_LIGHT_INK),
  /* dim       */ DP_TOK_RGBA(DP_TOK_LIGHT_DIM_SOLID),
  /* chip      */ DP_TOK_RGBA(DP_TOK_LIGHT_CHIP),
  /* on_chip   */ DP_TOK_RGBA(DP_TOK_LIGHT_ON_CHIP),
  /* act       */ DP_TOK_RGBA(DP_TOK_LIGHT_ACT),
  /* on_act    */ DP_TOK_RGBA(DP_TOK_LIGHT_ON_ACT),
  /* card      */ DP_TOK_RGBA(DP_TOK_LIGHT_PAPER),
  /* card_dim  */ DP_TOK_RGBA(DP_TOK_LIGHT_HOVER),
  /* focus     */ DP_TOK_RGBA(DP_TOK_LIGHT_BLUE),
  /* ok        */ DP_TOK_RGBA(DP_TOK_LIGHT_OK),
  /* warn      */ DP_TOK_RGBA(DP_TOK_LIGHT_WARN),
  /* err       */ DP_TOK_RGBA(DP_TOK_LIGHT_ERR),
  /* listen_bg */ DP_TOK_RGBA(DP_TOK_LIGHT_LISTEN_BG),
  /* listen_fg */ DP_TOK_RGBA(DP_TOK_LIGHT_LISTEN_FG),
  /* faint     */ DP_TOK_RGBA(DP_TOK_LIGHT_FAINT),
  /* tint      */ DP_TOK_RGBA(DP_TOK_LIGHT_TINT),
  /* hollow    */ DP_TOK_RGBA(DP_TOK_LIGHT_HOLLOW),
  /* page_glow */ DP_TOK_RGBA(DP_TOK_LIGHT_PAGE_GLOW),
  /* mk_b1     */ DP_TOK_RGBA(DP_TOK_MK_DEEP_L_B1),
  /* mk_b2     */ DP_TOK_RGBA(DP_TOK_MK_DEEP_L_B2),
  /* mk_b3     */ DP_TOK_RGBA(DP_TOK_MK_DEEP_L_B3),
  /* glow_o    */ (float)DP_TOK_LIGHT_GLOW_O_PM / 1000.0f
};

static const dp_theme_palette PALETTE_DARK = {
  /* page      */ DP_TOK_RGBA(DP_TOK_DARK_PAGE),
  /* paper     */ DP_TOK_RGBA(DP_TOK_DARK_PAPER),
  /* hover     */ DP_TOK_RGBA(DP_TOK_DARK_HOVER),
  /* line      */ DP_TOK_RGBA(DP_TOK_DARK_LINE),
  /* sky       */ DP_TOK_RGBA(DP_TOK_DARK_SKY),
  /* blue      */ DP_TOK_RGBA(DP_TOK_DARK_BLUE),
  /* ink       */ DP_TOK_RGBA(DP_TOK_DARK_INK),
  /* dim       */ DP_TOK_RGBA(DP_TOK_DARK_DIM),
  /* chip      */ DP_TOK_RGBA(DP_TOK_DARK_CHIP),
  /* on_chip   */ DP_TOK_RGBA(DP_TOK_DARK_ON_CHIP),
  /* act       */ DP_TOK_RGBA(DP_TOK_DARK_ACT),
  /* on_act    */ DP_TOK_RGBA(DP_TOK_DARK_ON_ACT),
  /* card      */ DP_TOK_RGBA(DP_TOK_DARK_HOVER),
  /* card_dim  */ DP_TOK_RGBA(DP_TOK_DARK_PAPER),
  /* focus     */ DP_TOK_RGBA(DP_TOK_DARK_BLUE),
  /* ok        */ DP_TOK_RGBA(DP_TOK_DARK_OK),
  /* warn      */ DP_TOK_RGBA(DP_TOK_DARK_WARN),
  /* err       */ DP_TOK_RGBA(DP_TOK_DARK_ERR),
  /* listen_bg */ DP_TOK_RGBA(DP_TOK_DARK_LISTEN_BG),
  /* listen_fg */ DP_TOK_RGBA(DP_TOK_DARK_LISTEN_FG),
  /* faint     */ DP_TOK_RGBA(DP_TOK_DARK_FAINT),
  /* tint      */ DP_TOK_RGBA(DP_TOK_DARK_TINT),
  /* hollow    */ DP_TOK_RGBA(DP_TOK_DARK_HOLLOW),
  /* page_glow */ DP_TOK_RGBA(DP_TOK_DARK_PAGE_GLOW),
  /* mk_b1     */ DP_TOK_RGBA(DP_TOK_MK_DEEP_D_B1),
  /* mk_b2     */ DP_TOK_RGBA(DP_TOK_MK_DEEP_D_B2),
  /* mk_b3     */ DP_TOK_RGBA(DP_TOK_MK_DEEP_D_B3),
  /* glow_o    */ (float)DP_TOK_DARK_GLOW_O_PM / 1000.0f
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
