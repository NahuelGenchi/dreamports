/*
 * Interactive pixel-font Settings screen for the Dreamports native launcher
 * (site appearance, motion, menu sounds, transitions, logo pose/colour,
 * sound, scaling, controls, portable archive, profile sync, and Forget my choices).
 * Renders directly to 640x400 RGBA pixels with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#include "settings_ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

enum {
  ROW_MENU_SOUNDS = 0,
  ROW_THEME = 1,
  ROW_MOTION = 2,
  ROW_EARLY = 3,
  ROW_TRANSITION = 4,
  ROW_LOGO_POSE = 5,
  ROW_LOGO_COLOUR = 6,
  ROW_FORGET = 7,
  ROW_VOLUME = 8,
  ROW_MUTE = 9,
  ROW_SCALE = 10,
  ROW_CONTROLS = 11,
  ROW_EXPORT = 12,
  ROW_IMPORT = 13,
  ROW_SYNC_TOGGLE = 14,
  ROW_SERVER = 15,
  ROW_SIGN_IN_BROWSER = 16,
  ROW_SIGN_IN_CODE = 17,
  ROW_SYNC_NOW = 18,
  ROW_SIGN_OUT = 19,
  ROW_TOUCH_OPACITY = 20,
  ROW_COUNT = 21,
  ROW_BACK = 21,
  SETTINGS_FOCUS_COUNT = 22,
  VISIBLE_ROWS = 7
};

/* Standard 5x7 column-encoded bitmap font for printable ASCII (32..126). */
static const uint8_t FONT5X7[95][5] = {
  {0x00,0x00,0x00,0x00,0x00}, {0x00,0x00,0x5F,0x00,0x00}, {0x00,0x07,0x00,0x07,0x00}, {0x14,0x7F,0x14,0x7F,0x14},
  {0x24,0x2A,0x7F,0x2A,0x12}, {0x23,0x13,0x08,0x64,0x62}, {0x36,0x49,0x55,0x22,0x50}, {0x00,0x05,0x03,0x00,0x00},
  {0x00,0x1C,0x22,0x41,0x00}, {0x00,0x41,0x22,0x1C,0x00}, {0x08,0x2A,0x1C,0x2A,0x08}, {0x08,0x08,0x3E,0x08,0x08},
  {0x00,0x50,0x30,0x00,0x00}, {0x08,0x08,0x08,0x08,0x08}, {0x00,0x60,0x60,0x00,0x00}, {0x20,0x10,0x08,0x04,0x02},
  {0x3E,0x51,0x49,0x45,0x3E}, {0x00,0x42,0x7F,0x40,0x00}, {0x42,0x61,0x51,0x49,0x46}, {0x21,0x41,0x45,0x4B,0x31},
  {0x18,0x14,0x12,0x7F,0x10}, {0x27,0x45,0x45,0x45,0x39}, {0x3C,0x4A,0x49,0x49,0x30}, {0x01,0x71,0x09,0x05,0x03},
  {0x36,0x49,0x49,0x49,0x36}, {0x06,0x49,0x49,0x29,0x1E}, {0x00,0x36,0x36,0x00,0x00}, {0x00,0x56,0x36,0x00,0x00},
  {0x00,0x08,0x14,0x22,0x41}, {0x14,0x14,0x14,0x14,0x14}, {0x41,0x22,0x14,0x08,0x00}, {0x02,0x01,0x51,0x09,0x06},
  {0x32,0x49,0x79,0x41,0x3E}, {0x7E,0x11,0x11,0x11,0x7E}, {0x7F,0x49,0x49,0x49,0x36}, {0x3E,0x41,0x41,0x41,0x22},
  {0x7F,0x41,0x41,0x22,0x1C}, {0x7F,0x49,0x49,0x49,0x41}, {0x7F,0x09,0x09,0x01,0x01}, {0x3E,0x41,0x41,0x51,0x32},
  {0x7F,0x08,0x08,0x08,0x7F}, {0x00,0x41,0x7F,0x41,0x00}, {0x20,0x40,0x41,0x3F,0x01}, {0x7F,0x08,0x14,0x22,0x41},
  {0x7F,0x40,0x40,0x40,0x40}, {0x7F,0x02,0x04,0x02,0x7F}, {0x7F,0x04,0x08,0x10,0x7F}, {0x3E,0x41,0x41,0x41,0x3E},
  {0x7F,0x09,0x09,0x09,0x06}, {0x3E,0x41,0x51,0x21,0x5E}, {0x7F,0x09,0x19,0x29,0x46}, {0x46,0x49,0x49,0x49,0x31},
  {0x01,0x01,0x7F,0x01,0x01}, {0x3F,0x40,0x40,0x40,0x3F}, {0x1F,0x20,0x40,0x20,0x1F}, {0x7F,0x20,0x18,0x20,0x7F},
  {0x63,0x14,0x08,0x14,0x63}, {0x03,0x04,0x78,0x04,0x03}, {0x61,0x51,0x49,0x45,0x43}, {0x00,0x00,0x7F,0x41,0x41},
  {0x02,0x04,0x08,0x10,0x20}, {0x41,0x41,0x7F,0x00,0x00}, {0x04,0x02,0x01,0x02,0x04}, {0x40,0x40,0x40,0x40,0x40},
  {0x00,0x01,0x02,0x04,0x00}, {0x20,0x54,0x54,0x54,0x78}, {0x7F,0x48,0x44,0x44,0x38}, {0x38,0x44,0x44,0x44,0x20},
  {0x38,0x44,0x44,0x48,0x7F}, {0x38,0x54,0x54,0x54,0x18}, {0x08,0x7E,0x09,0x01,0x02}, {0x08,0x14,0x54,0x54,0x3C},
  {0x7F,0x08,0x04,0x04,0x78}, {0x00,0x44,0x7D,0x40,0x00}, {0x20,0x40,0x44,0x3D,0x00}, {0x00,0x7F,0x10,0x28,0x44},
  {0x00,0x41,0x7F,0x40,0x00}, {0x7C,0x04,0x18,0x04,0x78}, {0x7C,0x08,0x04,0x04,0x78}, {0x38,0x44,0x44,0x44,0x38},
  {0x7C,0x14,0x14,0x14,0x08}, {0x08,0x14,0x14,0x18,0x7C}, {0x7C,0x08,0x04,0x04,0x08}, {0x48,0x54,0x54,0x54,0x20},
  {0x04,0x3F,0x44,0x40,0x20}, {0x3C,0x40,0x40,0x20,0x7C}, {0x1C,0x20,0x40,0x20,0x1C}, {0x3C,0x40,0x30,0x40,0x3C},
  {0x44,0x28,0x10,0x28,0x44}, {0x0C,0x50,0x50,0x50,0x3C}, {0x44,0x64,0x54,0x4C,0x44}, {0x00,0x08,0x36,0x41,0x00},
  {0x00,0x00,0x7F,0x00,0x00}, {0x00,0x41,0x36,0x08,0x00}, {0x08,0x08,0x2A,0x1C,0x08}
};

static void fill_rect(uint32_t *px, int x, int y, int w, int h, uint32_t col) {
  int x0 = x < 0 ? 0 : x;
  int y0 = y < 0 ? 0 : y;
  int x1 = x + w > DP_SETTINGS_UI_WIDTH ? DP_SETTINGS_UI_WIDTH : x + w;
  int y1 = y + h > DP_SETTINGS_UI_HEIGHT ? DP_SETTINGS_UI_HEIGHT : y + h;
  for (int yy = y0; yy < y1; yy++) {
    uint32_t *row = px + yy * DP_SETTINGS_UI_WIDTH;
    for (int xx = x0; xx < x1; xx++) row[xx] = col;
  }
}

static void stroke_rect(uint32_t *px, int x, int y, int w, int h, int thick, uint32_t col) {
  fill_rect(px, x, y, w, thick, col);
  fill_rect(px, x, y + h - thick, w, thick, col);
  fill_rect(px, x, y, thick, h, col);
  fill_rect(px, x + w - thick, y, thick, h, col);
}

static void draw_text_clipped(uint32_t *px, int x, int y, const char *text, int scale, uint32_t col, int max_chars) {
  if (!text) return;
  int drawn = 0;
  for (const unsigned char *p = (const unsigned char *)text; *p && drawn < max_chars; p++, drawn++) {
    unsigned char ch = *p;
    if (ch < 32 || ch > 126) ch = '?';
    const uint8_t *glyph = FONT5X7[ch - 32];
    int gx = x + drawn * (6 * scale);
    for (int cx = 0; cx < 5; cx++) {
      uint8_t bits = glyph[cx];
      for (int cy = 0; cy < 7; cy++) {
        if (bits & (1u << cy)) fill_rect(px, gx + cx * scale, y + cy * scale, scale, scale, col);
      }
    }
  }
}

static int point_in_box(int x, int y, int bx, int by, int bw, int bh) {
  return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

void dp_settings_ui_init(dp_settings_ui *ui) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->prev_mouse_x = -1;
  ui->prev_mouse_y = -1;
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
}

void dp_settings_ui_set_theme(dp_settings_ui *ui, dp_theme_pref pref, dp_theme_mode mode) {
  if (!ui) return;
  ui->theme_pref = pref;
  ui->theme_mode = mode;
}

void dp_settings_ui_set_note(dp_settings_ui *ui, const char *note, int is_error) {
  if (!ui) return;
  snprintf(ui->note, sizeof ui->note, "%s", note ? note : "");
  ui->note_is_error = is_error ? 1 : 0;
}

static void clamp_scroll(dp_settings_ui *ui) {
  if (ui->focus < ROW_COUNT) {
    if (ui->focus < ui->scroll_top) ui->scroll_top = ui->focus;
    if (ui->focus >= ui->scroll_top + VISIBLE_ROWS) ui->scroll_top = ui->focus - VISIBLE_ROWS + 1;
  }
  int max_top = ROW_COUNT - VISIBLE_ROWS;
  if (ui->scroll_top < 0) ui->scroll_top = 0;
  if (ui->scroll_top > max_top) ui->scroll_top = max_top;
}

static void draw_setting_row(
  uint32_t *px,
  const dp_theme_palette *pal,
  int vis_slot,
  int focused,
  const char *title,
  const char *subtitle,
  const char *chip_text,
  int is_accent
) {
  int ry = 66 + vis_slot * 40;
  fill_rect(px, 20, ry, 600, 34, pal->card);
  stroke_rect(px, 20, ry, 600, 34, focused ? 2 : 1, focused ? pal->focus : pal->line);
  draw_text_clipped(px, 32, ry + 7, title, 1, pal->ink, 48);
  if (subtitle && subtitle[0]) {
    draw_text_clipped(px, 32, ry + 20, subtitle, 1, pal->dim, 68);
  }
  uint32_t bg = is_accent ? pal->act : pal->chip;
  uint32_t fg = is_accent ? pal->on_act : pal->on_chip;
  fill_rect(px, 466, ry + 5, 142, 24, bg);
  stroke_rect(px, 466, ry + 5, 142, 24, 1, focused ? pal->focus : pal->line);
  draw_text_clipped(px, 476, ry + 13, chip_text, 1, fg, 20);
}

static void draw_step_row(
  uint32_t *px,
  const dp_theme_palette *pal,
  int vis_slot,
  int focused,
  const char *title,
  const char *subtitle,
  int pct
) {
  int ry = 66 + vis_slot * 40;
  fill_rect(px, 20, ry, 600, 34, pal->card);
  stroke_rect(px, 20, ry, 600, 34, focused ? 2 : 1, focused ? pal->focus : pal->line);
  draw_text_clipped(px, 32, ry + 7, title, 1, pal->ink, 48);
  draw_text_clipped(px, 32, ry + 20, subtitle, 1, pal->dim, 68);

  fill_rect(px, 466, ry + 5, 32, 24, pal->chip);
  stroke_rect(px, 466, ry + 5, 32, 24, 1, focused ? pal->focus : pal->line);
  draw_text_clipped(px, 479, ry + 13, "-", 1, pal->on_chip, 2);

  char vbuf[24];
  snprintf(vbuf, sizeof vbuf, "%d%%", pct);
  fill_rect(px, 502, ry + 5, 70, 24, pal->card_dim);
  stroke_rect(px, 502, ry + 5, 70, 24, 1, pal->line);
  draw_text_clipped(px, 522, ry + 13, vbuf, 1, pal->ink, 8);

  fill_rect(px, 576, ry + 5, 32, 24, pal->chip);
  stroke_rect(px, 576, ry + 5, 32, 24, 1, focused ? pal->focus : pal->line);
  draw_text_clipped(px, 589, ry + 13, "+", 1, pal->on_chip, 2);
}

static void draw_volume_row(
  uint32_t *px,
  const dp_theme_palette *pal,
  int vis_slot,
  int focused,
  float volume
) {
  float clamped = isfinite(volume) ? volume : 1.0f;
  if (clamped < 0.0f) clamped = 0.0f;
  if (clamped > 2.0f) clamped = 2.0f;
  draw_step_row(
    px, pal, vis_slot, focused,
    "Sound volume", "Use Left/Right or - / + to adjust playback volume",
    (int)(clamped * 100.0f + 0.5f)
  );
}

static void render_flow_card(uint32_t *px, const dp_theme_palette *pal, const dp_settings_view *v) {
  fill_rect(px, 20, 76, 600, 248, pal->card);
  stroke_rect(px, 20, 76, 600, 248, 2, pal->focus);

  if (v->flow_kind == 1) {
    draw_text_clipped(px, 44, 102, "Waiting for browser sign-in", 2, pal->ink, 36);
    draw_text_clipped(px, 44, 136, "Approve this app in your browser, then return here.", 1, pal->dim, 84);
    if (v->server_url && v->server_url[0]) {
      char srv_line[128];
      snprintf(srv_line, sizeof srv_line, "Server: %.96s", v->server_url);
      draw_text_clipped(px, 44, 162, srv_line, 1, pal->dim, 84);
    }
  } else {
    draw_text_clipped(px, 44, 98, "Sign in with device code", 2, pal->ink, 36);
    if (v->flow_url && v->flow_url[0]) {
      char url_line[160];
      snprintf(url_line, sizeof url_line, "Open on your phone or PC: %.110s", v->flow_url);
      draw_text_clipped(px, 44, 128, url_line, 1, pal->dim, 88);
    }
    if (v->flow_code && v->flow_code[0]) {
      fill_rect(px, 160, 152, 320, 56, pal->card_dim);
      stroke_rect(px, 160, 152, 320, 56, 2, pal->line);
      int clen = (int)strlen(v->flow_code);
      int cx = 320 - (clen * 18) / 2;
      if (cx < 176) cx = 176;
      draw_text_clipped(px, cx, 169, v->flow_code, 3, pal->ink, 16);
    }
    draw_text_clipped(px, 44, 224, "Checking automatically until you allow or cancel...", 1, pal->dim, 84);
  }

  fill_rect(px, 250, 268, 140, 30, pal->act);
  stroke_rect(px, 250, 268, 140, 30, 2, pal->focus);
  draw_text_clipped(px, 298, 279, "Cancel", 1, pal->on_act, 10);
}

void dp_settings_ui_render(
  dp_settings_ui *ui,
  const dp_settings_view *view,
  dp_frame *out_frame
) {
  if (!ui) return;
  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
  fill_rect(ui->pixels, 0, 0, DP_SETTINGS_UI_WIDTH, DP_SETTINGS_UI_HEIGHT, pal->page);

  dp_settings_view def_view;
  memset(&def_view, 0, sizeof def_view);
  def_view.volume = 1.0f;
  def_view.touch_opacity = 60;
  const dp_settings_view *v = view ? view : &def_view;
  ui->flow_active = (v->flow_kind != 0) ? 1 : 0;

  /* Live La Plata dolphin logo preview beside Settings heading */
  dp_mark_draw(ui->pixels, DP_SETTINGS_UI_WIDTH, DP_SETTINGS_UI_HEIGHT, 20, 11, 36,
               v->logo_pose, v->logo_colour, ui->theme_mode, 0);
  draw_text_clipped(ui->pixels, 64, 14, "Settings", 2, pal->ink, 24);
  draw_text_clipped(ui->pixels, 64, 34, "What you change here stays in this profile", 1, pal->dim, 68);

  int back_foc = (!ui->flow_active && ui->focus == ROW_BACK);
  fill_rect(ui->pixels, 524, 14, 98, 26, pal->chip);
  stroke_rect(ui->pixels, 524, 14, 98, 26, back_foc ? 2 : 1, back_foc ? pal->focus : pal->line);
  draw_text_clipped(ui->pixels, 558, 23, "Back", 1, pal->on_chip, 8);

  if (v->drag_hover) {
    fill_rect(ui->pixels, 20, 48, 600, 14, pal->hover);
    stroke_rect(ui->pixels, 20, 48, 600, 14, 1, pal->focus);
    draw_text_clipped(ui->pixels, 28, 51, "Drop .dpprofile file to import saves, settings, controls, and trophies", 1, pal->ink, 96);
  }

  if (ui->flow_active) {
    render_flow_card(ui->pixels, pal, v);
  } else {
    clamp_scroll(ui);
    const char *srv_disp = (v->server_url && v->server_url[0]) ? v->server_url : "https://dreamports.net";
    for (int slot = 0; slot < VISIBLE_ROWS; slot++) {
      int row = ui->scroll_top + slot;
      int foc = (ui->focus == row);
      if (row == ROW_MENU_SOUNDS) {
        draw_setting_row(ui->pixels, pal, slot, foc,
                         "Menu sounds", "Subtle chimes while moving through cards and settings",
                         v->menu_sounds ? "On" : "Off", v->menu_sounds ? 1 : 0);
      } else if (row == ROW_THEME) {
        draw_setting_row(ui->pixels, pal, slot, foc,
                         "Appearance", "Light, Dark, or follow the computer theme (System)",
                         dp_theme_pref_label(ui->theme_pref), 0);
      } else if (row == ROW_MOTION) {
        draw_setting_row(ui->pixels, pal, slot, foc,
                         "Motion", "Full glides and animates clips; Calm snaps and pauses clips",
                         dp_motion_label(v->motion), v->motion == DP_MOTION_FULL ? 1 : 0);
      } else if (row == ROW_EARLY) {
        draw_setting_row(ui->pixels, pal, slot, foc,
                         "Early Dreamports", "Show early Dreamports still being finished in the row",
                         v->early_dreamports ? "Show" : "Hide", v->early_dreamports ? 1 : 0);
      } else if (row == ROW_TRANSITION) {
        draw_setting_row(ui->pixels, pal, slot, foc,
                         "Transition", "How a game opens over the menu and returns to it",
                         dp_transition_label(v->transition), 0);
      } else if (row == ROW_LOGO_POSE) {
        draw_setting_row(ui->pixels, pal, slot, foc,
                         "Logo", "Pose for the Dreamports mark (Leap, Jump, or Sleep)",
                         dp_logo_pose_label(v->logo_pose), 0);
      } else if (row == ROW_LOGO_COLOUR) {
        draw_setting_row(ui->pixels, pal, slot, foc,
                         "Logo colour", "Palette for the Dreamports mark (Deep, Soft, or Lagoon)",
                         dp_logo_colour_label(v->logo_colour), 0);
      } else if (row == ROW_FORGET) {
        draw_setting_row(ui->pixels, pal, slot, foc,
                         "Forget my choices", "Reset look, logo, transition, and motion (keeps saves and trophies)",
                         "Forget", 0);
      } else if (row == ROW_VOLUME) {
        draw_volume_row(ui->pixels, pal, slot, foc, v->volume);
      } else if (row == ROW_MUTE) {
        draw_setting_row(ui->pixels, pal, slot, foc,
                         "Mute sound", "Silence audio without changing volume level",
                         v->muted ? "Muted" : "Audible", v->muted ? 1 : 0);
      } else if (row == ROW_SCALE) {
        draw_setting_row(ui->pixels, pal, slot, foc,
                         "Integer pixel scaling", "Keep crisp whole-pixel multiples on display (F11)",
                         v->integer_scale ? "ON" : "OFF", v->integer_scale ? 1 : 0);
      } else if (row == ROW_CONTROLS) {
        draw_setting_row(ui->pixels, pal, slot, foc,
                         "Controls", "Remap keyboard and Xbox controller buttons per console",
                         "Customize", 0);
      } else if (row == ROW_EXPORT) {
        char stats_sub[128];
        snprintf(stats_sub, sizeof stats_sub, "Current profile: %u save%s, %u troph%s (excludes copy paths)",
                 (unsigned)v->save_count, v->save_count == 1u ? "" : "s",
                 (unsigned)v->achievement_count, v->achievement_count == 1u ? "y" : "ies");
        draw_setting_row(ui->pixels, pal, slot, foc,
                         "Export profile", stats_sub, "Export .dpprofile", 1);
      } else if (row == ROW_IMPORT) {
        draw_setting_row(ui->pixels, pal, slot, foc,
                         "Import profile", "Choose or drop a .dpprofile file (backs up displaced saves)",
                         "Import .dpprofile", 0);
      } else if (row == ROW_SYNC_TOGGLE) {
        char sync_sub[160];
        if (v->signed_in && v->player_name && v->player_name[0]) {
          snprintf(sync_sub, sizeof sync_sub, "Signed in as %.40s on %.64s", v->player_name, srv_disp);
        } else {
          snprintf(sync_sub, sizeof sync_sub, "Off by default; keeps everything offline until turned on");
        }
        draw_setting_row(ui->pixels, pal, slot, foc,
                         "Sync achievements", sync_sub,
                         v->sync_enabled ? "ON" : "OFF", v->sync_enabled ? 1 : 0);
      } else if (row == ROW_SERVER) {
        char srv_sub[160];
        snprintf(srv_sub, sizeof srv_sub, "Active origin: %.96s (--server-url to change)", srv_disp);
        draw_setting_row(ui->pixels, pal, slot, foc,
                         "Server address", srv_sub,
                         strcmp(srv_disp, "https://dreamports.net") == 0 ? "dreamports.net" : "Reset default", 0);
      } else if (row == ROW_SIGN_IN_BROWSER) {
        draw_setting_row(ui->pixels, pal, slot, foc,
                         "Sign in (browser)", "Opens your browser and returns safely to 127.0.0.1",
                         v->signed_in ? "Reconnect" : "Open browser", 1);
      } else if (row == ROW_SIGN_IN_CODE) {
        draw_setting_row(ui->pixels, pal, slot, foc,
                         "Sign in with code", "Shows a short 8-character code to enter on another device",
                         "Get code", 0);
      } else if (row == ROW_SYNC_NOW) {
        draw_setting_row(ui->pixels, pal, slot, foc,
                         "Sync now", "Join unlocked achievements from both this device and profile",
                         v->signed_in ? "Sync now" : "Sign in first", v->signed_in ? 1 : 0);
      } else if (row == ROW_SIGN_OUT) {
        draw_setting_row(ui->pixels, pal, slot, foc,
                         "Sign out", "Takes away this app's token while keeping local achievements",
                         v->signed_in ? "Sign out" : "Signed out", 0);
      } else if (row == ROW_TOUCH_OPACITY) {
        int pct = v->touch_opacity;
        if (pct < 20) pct = 60;
        if (pct > 100) pct = 100;
        draw_step_row(
          ui->pixels, pal, slot, foc,
          "Button opacity", "Opacity of on-screen touch controls (20% to 100%)",
          pct
        );
      }
    }

    if (ui->scroll_top > 0) draw_text_clipped(ui->pixels, 608, 54, "^", 1, pal->dim, 2);
    if (ui->scroll_top + VISIBLE_ROWS < ROW_COUNT) draw_text_clipped(ui->pixels, 608, 344, "v", 1, pal->dim, 2);
  }

  if (ui->note[0]) {
    draw_text_clipped(ui->pixels, 20, 356, ui->note, 1, ui->note_is_error ? pal->err : pal->ok, 98);
  }
  draw_text_clipped(
    ui->pixels, 20, 378,
    ui->flow_active
      ? "Enter/A or B/Esc: Cancel sign-in"
      : "Up/Down: Scroll   Left/Right: Change   Enter/A: Select   B/Esc: Back",
    1, pal->dim, 98
  );

  if (out_frame) {
    out_frame->pixels = ui->pixels;
    out_frame->width = DP_SETTINGS_UI_WIDTH;
    out_frame->height = DP_SETTINGS_UI_HEIGHT;
    out_frame->stride_pixels = DP_SETTINGS_UI_WIDTH;
  }
}

static int action_for_row(int row, int delta) {
  switch (row) {
    case ROW_MENU_SOUNDS: return DP_SETTINGS_ACT_MENU_SOUNDS_TOGGLE;
    case ROW_THEME: return DP_SETTINGS_ACT_THEME;
    case ROW_MOTION: return DP_SETTINGS_ACT_MOTION_TOGGLE;
    case ROW_EARLY: return DP_SETTINGS_ACT_EARLY_TOGGLE;
    case ROW_TRANSITION: return delta < 0 ? DP_SETTINGS_ACT_TRANSITION_PREV : DP_SETTINGS_ACT_TRANSITION_NEXT;
    case ROW_LOGO_POSE: return delta < 0 ? DP_SETTINGS_ACT_POSE_PREV : DP_SETTINGS_ACT_POSE_NEXT;
    case ROW_LOGO_COLOUR: return delta < 0 ? DP_SETTINGS_ACT_COLOUR_PREV : DP_SETTINGS_ACT_COLOUR_NEXT;
    case ROW_FORGET: return DP_SETTINGS_ACT_FORGET_CHOICES;
    case ROW_VOLUME: return delta < 0 ? DP_SETTINGS_ACT_VOLUME_DOWN : DP_SETTINGS_ACT_VOLUME_UP;
    case ROW_MUTE: return DP_SETTINGS_ACT_MUTE_TOGGLE;
    case ROW_SCALE: return DP_SETTINGS_ACT_SCALE_TOGGLE;
    case ROW_CONTROLS: return DP_SETTINGS_ACT_CONTROLS;
    case ROW_EXPORT: return DP_SETTINGS_ACT_EXPORT;
    case ROW_IMPORT: return DP_SETTINGS_ACT_IMPORT;
    case ROW_SYNC_TOGGLE: return DP_SETTINGS_ACT_SYNC_TOGGLE;
    case ROW_SERVER: return DP_SETTINGS_ACT_SERVER_RESET;
    case ROW_SIGN_IN_BROWSER: return DP_SETTINGS_ACT_SIGN_IN_BROWSER;
    case ROW_SIGN_IN_CODE: return DP_SETTINGS_ACT_SIGN_IN_CODE;
    case ROW_SYNC_NOW: return DP_SETTINGS_ACT_SYNC_NOW;
    case ROW_SIGN_OUT: return DP_SETTINGS_ACT_SIGN_OUT;
    case ROW_TOUCH_OPACITY: return delta < 0 ? DP_SETTINGS_ACT_TOUCH_OPACITY_DOWN : DP_SETTINGS_ACT_TOUCH_OPACITY_UP;
    case ROW_BACK: return DP_SETTINGS_ACT_BACK;
    default: return DP_SETTINGS_ACT_NONE;
  }
}

static int row_accepts_lr(int row) {
  return row == ROW_MENU_SOUNDS || row == ROW_THEME || row == ROW_MOTION || row == ROW_EARLY ||
         row == ROW_TRANSITION || row == ROW_LOGO_POSE || row == ROW_LOGO_COLOUR ||
         row == ROW_VOLUME || row == ROW_MUTE || row == ROW_SCALE || row == ROW_SYNC_TOGGLE ||
         row == ROW_TOUCH_OPACITY;
}

int dp_settings_ui_step_input(
  dp_settings_ui *ui,
  uint32_t ui_keys,
  int mouse_x,
  int mouse_y,
  int mouse_clicked
) {
  if (!ui) return DP_SETTINGS_ACT_NONE;

  if (ui->flow_active) {
    if ((ui_keys & (DP_UI_BACK | DP_UI_ACTIVATE)) ||
        (mouse_clicked && point_in_box(mouse_x, mouse_y, 250, 268, 140, 30))) {
      return DP_SETTINGS_ACT_FLOW_CANCEL;
    }
    return DP_SETTINGS_ACT_NONE;
  }

  if (ui_keys & DP_UI_BACK) return DP_SETTINGS_ACT_BACK;
  if (ui_keys & DP_UI_THEME) return DP_SETTINGS_ACT_THEME;

  int mouse_moved = (mouse_x != ui->prev_mouse_x || mouse_y != ui->prev_mouse_y);
  ui->prev_mouse_x = mouse_x;
  ui->prev_mouse_y = mouse_y;

  if (mouse_moved || mouse_clicked) {
    if (point_in_box(mouse_x, mouse_y, 524, 14, 98, 26)) {
      ui->focus = ROW_BACK;
      if (mouse_clicked) return DP_SETTINGS_ACT_BACK;
    } else {
      for (int slot = 0; slot < VISIBLE_ROWS; slot++) {
        int row = ui->scroll_top + slot;
        if (row >= ROW_COUNT) break;
        int ry = 66 + slot * 40;
        if (point_in_box(mouse_x, mouse_y, 20, ry, 600, 34)) {
          ui->focus = row;
          if (mouse_clicked) {
            if (row == ROW_VOLUME) {
              if (point_in_box(mouse_x, mouse_y, 466, ry + 5, 32, 24)) return DP_SETTINGS_ACT_VOLUME_DOWN;
              return DP_SETTINGS_ACT_VOLUME_UP;
            }
            if (row == ROW_TOUCH_OPACITY) {
              if (point_in_box(mouse_x, mouse_y, 466, ry + 5, 32, 24)) return DP_SETTINGS_ACT_TOUCH_OPACITY_DOWN;
              return DP_SETTINGS_ACT_TOUCH_OPACITY_UP;
            }
            return action_for_row(row, 1);
          }
          break;
        }
      }
    }
  }

  if (ui_keys & DP_UI_UP) {
    ui->focus = (ui->focus + SETTINGS_FOCUS_COUNT - 1) % SETTINGS_FOCUS_COUNT;
    clamp_scroll(ui);
    return DP_SETTINGS_ACT_NONE;
  }
  if (ui_keys & DP_UI_DOWN) {
    ui->focus = (ui->focus + 1) % SETTINGS_FOCUS_COUNT;
    clamp_scroll(ui);
    return DP_SETTINGS_ACT_NONE;
  }
  if (ui_keys & DP_UI_LEFT) {
    if (row_accepts_lr(ui->focus)) return action_for_row(ui->focus, -1);
    return DP_SETTINGS_ACT_NONE;
  }
  if (ui_keys & DP_UI_RIGHT) {
    if (row_accepts_lr(ui->focus)) return action_for_row(ui->focus, 1);
    return DP_SETTINGS_ACT_NONE;
  }
  if (ui_keys & DP_UI_ACTIVATE) {
    return action_for_row(ui->focus, 1);
  }

  return DP_SETTINGS_ACT_NONE;
}
